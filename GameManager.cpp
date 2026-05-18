#include "GameManager.h"
#include "SaveData.h"
#include <cmath>
#include <algorithm>
#include <string>
#include <random>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <thread>
#include <iomanip>

#ifndef DARKRED
#define DARKRED (Color){139, 0, 0, 255}
#endif

// ============================================================================
// 构造与析构
// ============================================================================

GameManager::GameManager(int screenW, int screenH, bool multiplayer, bool isHost) 
    : screenWidth(screenW), screenHeight(screenH),
      multiplayerMode(multiplayer), isHostMode(isHost) {
    
    currentLevelNum = 1;
    currentLevel = new Level(currentLevelNum);
    
    ball = new Ball({static_cast<float>(screenWidth)/2, static_cast<float>(screenHeight)/2}, {3.5f, -3.5f}, 8);
    
    if (multiplayerMode) {
        float paddleWidth = currentLevel->paddleWidth;
        float paddleY = screenHeight - 50;
        
        paddle = new Paddle(screenWidth/2 - paddleWidth/2, paddleY, paddleWidth, 15);
        paddle2 = new Paddle(screenWidth/2 - paddleWidth/2, paddleY - 100, paddleWidth, 15);
        
        if (isHostMode) {
            paddle->playerID = 1;
            paddle->isLocal = true;
            paddle2->playerID = 2;
            paddle2->isLocal = false;
        } else {
            paddle->playerID = 1;
            paddle->isLocal = false;
            paddle2->playerID = 2;
            paddle2->isLocal = true;
        }
        
        InitializeNetwork(isHostMode);
    } else {
        paddle = new Paddle(screenWidth/2 - currentLevel->paddleWidth/2, 
                           screenHeight - 50, 
                           currentLevel->paddleWidth, 15);
        paddle->playerID = 1;
        paddle->isLocal = true;
    }
    
    score = 0;
    lives = 5;
    ballLaunched = false;
    gameState = PLAYING;
    particleTimer = 0;
    screenShake = 0;
    levelCompleteTimer = 0;
    networkUpdateTimer = 0;
    
    uiPulse = 0;
    uiPulseDirection = 1;
    currentEffect = {ScreenEffect::NONE, 0, 0, 0};
    endScreenAlpha = 0;
    endScreenTimer = 0;
    
    InitializeLevel();
    InitStars();
    
    // 优化A：初始化空间网格（单元格大小80像素）
    spatialGrid = new SpatialGrid(screenWidth, screenHeight, 80);
    
    // 优化B：预分配粒子池容量（500个粒子预分配）
    particlePool.reserve(500);
    for (int i = 0; i < 300; i++) {
        freeParticleIndices.push(i);
        Particle emptyParticle = {{0,0},{0,0},0,{0,0,0,0},0};
        particlePool.push_back({emptyParticle, false});
    }
    
    // 初始化异步系统
    InitAsyncParticleSystem();
    // 性能统计初始化
    lastPerfPrint = std::chrono::steady_clock::now();
    // 尝试自动加载存档
    if (TryLoadSaveFile()) {
        std::cout << "Save file loaded automatically" << std::endl;
    }
}

GameManager::~GameManager() {
    // 关闭异步粒子系统
    ShutdownAsyncParticleSystem();
    
    delete ball;
    delete paddle;
    if (paddle2) delete paddle2;
    delete currentLevel;
    delete spatialGrid;  // 优化A：清理网格
    
    if (networkManager) {
        networkManager->Shutdown();
        delete networkManager;
    }
}

// ============================================================================
// 初始化方法
// ============================================================================

void GameManager::InitStars() {
    stars.clear();
    for (int i = 0; i < 150; i++) {
        Star star;
        star.x = GetRandomValue(0, screenWidth);
        star.y = GetRandomValue(0, screenHeight);
        star.speed = GetRandomValue(20, 80) / 100.0f;
        star.size = GetRandomValue(1, 3);
        stars.push_back(star);
    }
}

void GameManager::InitializeLevel() {
    bricks.clear();
    currentLevel->CreateBricks(bricks);
    
    ball->active = true;
    ballLaunched = false;
    
    float paddleY = screenHeight - 50;
    paddle->Reset(screenWidth/2 - currentLevel->paddleWidth/2, paddleY);
    
    if (paddle2) {
        paddle2->Reset(screenWidth/2 - currentLevel->paddleWidth/2, paddleY - 100);
    }
    
    // 清空粒子池（优化B）
    {
        std::lock_guard<std::mutex> lock(particlePoolMutex);
        for (auto& pooled : particlePool) {
            pooled.active = false;
        }
        while (!freeParticleIndices.empty()) freeParticleIndices.pop();
        for (size_t i = 0; i < particlePool.size(); i++) {
            freeParticleIndices.push(i);
        }
    }
    
    scorePopups.clear();
    screenShake = 0;
    levelCompleteTimer = 0;
    endScreenAlpha = 0;
}

void GameManager::InitializeNetwork(bool isHost, const std::string& address) {
    if (!multiplayerMode) return;
    
    networkManager = new NetworkManager();
    networkManager->Initialize(isHost ? NetworkManager::HOST : NetworkManager::CLIENT, address);
}

// ============================================================================
// 异步粒子系统
// ============================================================================

void GameManager::InitAsyncParticleSystem() {
    particleThreadRunning = true;
    particleThread = std::thread([this]() {
        while (particleThreadRunning) {
            std::function<void()> task;
            if (particleTasks.try_pop(task)) {
                task();
            } else {
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
            }
        }
    });
}

void GameManager::ShutdownAsyncParticleSystem() {
    particleThreadRunning = false;
    if (particleThread.joinable()) {
        particleThread.join();
    }
}

// ============================================================================
// 优化B：粒子对象池实现
// ============================================================================

int GameManager::AllocateParticle(const Particle& p) {
    std::lock_guard<std::mutex> lock(particlePoolMutex);
    
    if (!freeParticleIndices.empty()) {
        int index = freeParticleIndices.front();
        freeParticleIndices.pop();
        particlePool[index].particle = p;
        particlePool[index].active = true;
        return index;
    }
    
    // 池子满了，扩展（限制最大1000）
    if (particlePool.size() < 1000) {
        int index = particlePool.size();
        particlePool.push_back({p, true});
        return index;
    }
    
    // 池子达到上限，复用最老的活跃粒子
    for (size_t i = 0; i < particlePool.size(); i++) {
        if (!particlePool[i].active) {
            particlePool[i].particle = p;
            particlePool[i].active = true;
            return i;
        }
    }
    
    return -1;
}

void GameManager::FreeParticle(int index) {
    std::lock_guard<std::mutex> lock(particlePoolMutex);
    if (index >= 0 && index < (int)particlePool.size() && particlePool[index].active) {
        particlePool[index].active = false;
        freeParticleIndices.push(index);
    }
}

void GameManager::UpdateParticlesOptimized() {
    auto start = std::chrono::high_resolution_clock::now();
    float deltaTime = GetFrameTime();
    
    std::lock_guard<std::mutex> lock(particlePoolMutex);
    
    int activeCount = 0;
    for (size_t i = 0; i < particlePool.size(); i++) {
        auto& pooled = particlePool[i];
        if (!pooled.active) continue;
        
        activeCount++;
        Particle& p = pooled.particle;
        p.position.x += p.velocity.x;
        p.position.y += p.velocity.y;
        p.life -= deltaTime;
        p.velocity.y += 0.5f;  // 重力
        
        if (p.life <= 0) {
            pooled.active = false;
            freeParticleIndices.push(i);
        }
    }
    
    perfMetrics.activeParticles = activeCount;
    
    auto end = std::chrono::high_resolution_clock::now();
    perfMetrics.particleTimeMs = std::chrono::duration<double, std::milli>(end - start).count();
}

void GameManager::UpdateParticlesOriginal() {
    float deltaTime = GetFrameTime();
    // 原版实现会在这里，但由于我们使用对象池，这里留空
    // 实际原版代码中 particles 向量已被移除
}

void GameManager::AddParticleEffectOptimized(Vector2 pos, Color color, int count) {
    particleTasks.push([this, pos, color, count]() {
        std::default_random_engine generator(
            std::chrono::system_clock::now().time_since_epoch().count()
        );
        std::uniform_real_distribution<float> speedDist(-5.0f, 5.0f);
        std::uniform_real_distribution<float> lifeDist(0.5f, 1.5f);
        std::uniform_real_distribution<float> sizeDist(2.0f, 6.0f);
        
        for (int i = 0; i < count; i++) {
            Particle particle;
            particle.position = pos;
            particle.velocity = {speedDist(generator), speedDist(generator)};
            particle.life = lifeDist(generator);
            particle.color = color;
            particle.size = sizeDist(generator);
            
            AllocateParticle(particle);
        }
    });
}

void GameManager::AddParticleEffectOriginal(Vector2 pos, Color color, int count) {
    // 同步版，用于需要立即显示的情况（保留兼容性，但现在使用异步版）
    AddParticleEffectOptimized(pos, color, count);
}

// ============================================================================
// 优化A：空间划分优化碰撞检测
// ============================================================================

void GameManager::CheckBallBrickCollisionOptimized() {
    auto start = std::chrono::high_resolution_clock::now();
    
    if (!spatialGrid) return;
    
    // 重建网格（砖块数量变化）
    spatialGrid->Build(bricks);
    
    // 只查询球周围的砖块
    std::vector<Brick*> nearbyBricks = spatialGrid->QueryCircle(ball->position, ball->radius);
    
    for (Brick* brick : nearbyBricks) {
        if (!brick->IsActive()) continue;
        
        if (CheckCollisionCircleRec(ball->position, ball->radius, brick->rect)) {
            bool wasDestroyed = brick->Hit();
            
            if (wasDestroyed) {
                int pointsEarned = 10;
                if (brick->hitPoints > 0 && !brick->indestructible) {
                    pointsEarned = 10 * (brick->hitPoints + 1);
                }
                score += pointsEarned;
                AddScorePopup({ball->position.x, ball->position.y}, pointsEarned);
                AddParticleEffectOptimized({brick->rect.x + brick->rect.width/2, 
                                            brick->rect.y + brick->rect.height/2}, 
                                          brick->color, 12);
            }
            
            // 根据碰撞位置改变球方向
            float hitX = (ball->position.x - (brick->rect.x + brick->rect.width/2)) / (brick->rect.width/2);
            float hitY = (ball->position.y - (brick->rect.y + brick->rect.height/2)) / (brick->rect.height/2);
            
            if (fabs(hitX) > fabs(hitY)) {
                ball->speed.x = -ball->speed.x;
            } else {
                ball->speed.y = -ball->speed.y;
            }
            
            break;
        }
    }
    
    auto end = std::chrono::high_resolution_clock::now();
    perfMetrics.collisionTimeMs = std::chrono::duration<double, std::milli>(end - start).count();
}

void GameManager::CheckBallBrickCollisionOriginal() {
    auto start = std::chrono::high_resolution_clock::now();
    
    for (auto& brick : bricks) {
        if (brick.active && CheckCollisionCircleRec(ball->position, ball->radius, brick.rect)) {
            if (brick.Hit()) {
                int pointsEarned = 10;
                if (brick.hitPoints > 0 && !brick.indestructible) {
                    pointsEarned = 10 * (brick.hitPoints + 1);
                }
                score += pointsEarned;
                AddScorePopup({ball->position.x, ball->position.y}, pointsEarned);
                AddParticleEffectOptimized({brick.rect.x + brick.rect.width/2, 
                                            brick.rect.y + brick.rect.height/2}, 
                                          brick.color, 12);
            }
            
            float hitX = (ball->position.x - (brick.rect.x + brick.rect.width/2)) / (brick.rect.width/2);
            float hitY = (ball->position.y - (brick.rect.y + brick.rect.height/2)) / (brick.rect.height/2);
            
            if (fabs(hitX) > fabs(hitY)) {
                ball->speed.x = -ball->speed.x;
            } else {
                ball->speed.y = -ball->speed.y;
            }
            
            break;
        }
    }
    
    auto end = std::chrono::high_resolution_clock::now();
    perfMetrics.collisionTimeMs = std::chrono::duration<double, std::milli>(end - start).count();
}

// ============================================================================
// 主循环方法
// ============================================================================

void GameManager::Update() {
    HandleInput();
    
    if (gameState == PAUSED) return;
    
    if (gameState == PLAYING) {
        UpdateGame();
    }
    
    if (multiplayerMode && networkManager) {
        UpdateNetwork(GetFrameTime());
        ApplyNetworkPrediction();
    }
    
    // 优化B：使用优化版粒子更新
    if (useOptimizedParticles) {
        UpdateParticlesOptimized();
    } else {
        UpdateParticlesOriginal();
    }
    
    UpdateEffects(GetFrameTime());
    
    // 检查异步加载
    CheckAsyncLoading();
    
    // 更新星星
    for (auto& star : stars) {
        star.y += star.speed;
        if (star.y > screenHeight) {
            star.y = 0;
            star.x = GetRandomValue(0, screenWidth);
        }
    }
    
    // 更新分数弹出
    for (auto& popup : scorePopups) {
        popup.life -= 0.02f;
        popup.position.y -= 1;
    }
    scorePopups.erase(std::remove_if(scorePopups.begin(), scorePopups.end(),
        [](const ScorePopup& p) { return p.life <= 0; }), scorePopups.end());
    
    // 性能统计
    UpdatePerformanceStats();
}

void GameManager::UpdateGame() {
    if (!ballLaunched) {
        if (multiplayerMode && isHostMode) {
            ball->position.x = paddle->rect.x + paddle->rect.width/2;
        } else if (multiplayerMode && !isHostMode) {
            ball->position.x = paddle2->rect.x + paddle2->rect.width/2;
        } else {
            ball->position.x = paddle->rect.x + paddle->rect.width/2;
        }
        ball->position.y = (multiplayerMode && !isHostMode) ? 
                          (paddle2->rect.y + ball->radius + 5) : 
                          (paddle->rect.y - ball->radius);
        return;
    }
    
    ball->Move();
    ball->BounceEdge(screenWidth, screenHeight);
    
    if (!ball->active) {
        lives--;
        if (lives > 0) {
            ResetBall();
            AddParticleEffectOptimized({(float)screenWidth/2, (float)screenHeight/2}, RED, 30);
            TriggerEffect(ScreenEffect::FLASH, 0.5f, 0.2f);
        } else {
            gameState = GAME_OVER;
            endScreenAlpha = 0;
        }
        return;
    }
    
    CheckBallPaddleCollision();
    
    // 优化A：根据开关选择碰撞检测版本
    if (useOptimizedCollision) {
        CheckBallBrickCollisionOptimized();
    } else {
        CheckBallBrickCollisionOriginal();
    }
    
    CheckLevelComplete();
}

void GameManager::UpdateNetwork(float deltaTime) {
    if (!networkManager) return;
    
    networkUpdateTimer += deltaTime;
    if (networkUpdateTimer >= NETWORK_UPDATE_INTERVAL) {
        Paddle* localPaddle = isHostMode ? paddle : paddle2;
        if (localPaddle && localPaddle->isLocal) {
            networkManager->SendPaddlePosition(localPaddle->rect.x, localPaddle->rect.y);
        }
        
        networkManager->SendBallState(
            ball->position.x, ball->position.y,
            ball->speed.x, ball->speed.y,
            ball->radius
        );
        
        networkManager->SendGameState(score, lives, currentLevelNum);
        
        networkUpdateTimer = 0;
    }
    
    networkManager->Update(deltaTime);
}

void GameManager::ApplyNetworkPrediction() {
    if (!networkManager || !networkManager->IsConnected()) return;
    
    if (paddle2) {
        Paddle* remotePaddle = isHostMode ? paddle2 : paddle;
        if (remotePaddle && !remotePaddle->isLocal) {
            float targetX = networkManager->GetRemotePaddleX();
            float currentX = remotePaddle->rect.x;
            float interpolation = 0.2f;
            remotePaddle->rect.x = currentX * (1 - interpolation) + targetX * interpolation;
        }
    }
}

void GameManager::SendStateUpdate() {
    if (!networkManager) return;
    
    networkManager->SendBallState(
        ball->position.x, ball->position.y,
        ball->speed.x, ball->speed.y,
        ball->radius
    );
    
    networkManager->SendGameState(score, lives, currentLevelNum);
}

// ============================================================================
// 碰撞检测
// ============================================================================

void GameManager::CheckBallPaddleCollision() {
    if (CheckCollisionCircleRec(ball->position, ball->radius, paddle->rect)) {
        HandlePaddleCollision(paddle);
    }
    
    if (paddle2 && CheckCollisionCircleRec(ball->position, ball->radius, paddle2->rect)) {
        HandlePaddleCollision(paddle2);
    }
}

void GameManager::HandlePaddleCollision(Paddle* paddle) {
    float hitPos = (ball->position.x - paddle->rect.x) / paddle->rect.width;
    float relativeHitPos = (hitPos - 0.5f) * 1.6f;
    
    float currentSpeed = ball->speed.x * ball->speed.x + ball->speed.y * ball->speed.y;
    if (currentSpeed < 0.01f) {
        currentSpeed = 25.0f;
        ball->speed.x = relativeHitPos * 4.5f;
        ball->speed.y = (paddle == this->paddle) ? -3.5f : 3.5f;
    } else {
        currentSpeed = sqrtf(currentSpeed);
        if (currentSpeed < 0.1f) currentSpeed = 4.5f;
        
        ball->speed.x = relativeHitPos * 4.5f;
        
        float speedYSquared = currentSpeed * currentSpeed - ball->speed.x * ball->speed.x;
        if (speedYSquared < 0) speedYSquared = 0;
        float newSpeedY = sqrtf(speedYSquared);
        if (newSpeedY < 3.5f) newSpeedY = 3.5f;
        ball->speed.y = (paddle == this->paddle) ? -newSpeedY : newSpeedY;
    }
    
    ball->speed.x *= currentLevel->ballSpeedMultiplier;
    ball->speed.y *= currentLevel->ballSpeedMultiplier;
    
    if (ball->speed.x > -MIN_SPEED && ball->speed.x < MIN_SPEED) {
        ball->speed.x = (ball->speed.x >= 0 ? MIN_SPEED : -MIN_SPEED);
    }
    if (ball->speed.y > -MIN_SPEED && ball->speed.y < MIN_SPEED) {
        ball->speed.y = (ball->speed.y >= 0 ? MIN_SPEED : -MIN_SPEED);
    }
    
    currentSpeed = sqrtf(ball->speed.x * ball->speed.x + ball->speed.y * ball->speed.y);
    if (currentSpeed > MAX_SPEED && currentSpeed > 0.01f) {
        ball->speed.x = ball->speed.x / currentSpeed * MAX_SPEED;
        ball->speed.y = ball->speed.y / currentSpeed * MAX_SPEED;
    }
    
    ball->position.y = (paddle == this->paddle) ? 
                      (paddle->rect.y - ball->radius) : 
                      (paddle->rect.y + paddle->rect.height + ball->radius);
    
    AddParticleEffectOptimized({ball->position.x, ball->position.y}, BLUE, 12);
    TriggerEffect(ScreenEffect::SHAKE, 2.0f, 0.1f);
}

void GameManager::CheckLevelComplete() {
    bool allBricksDestroyed = true;
    for (const auto& brick : bricks) {
        if (brick.active && !brick.indestructible) {
            allBricksDestroyed = false;
            break;
        }
    }
    
    if (allBricksDestroyed) {
        // 通关时自动保存进度
        SaveGame();
        
        if (currentLevelNum < 3) {
            gameState = LEVEL_COMPLETE;
            levelCompleteTimer = 3.0f;
            TriggerEffect(ScreenEffect::FLASH, 0.4f, 0.3f);
            endScreenAlpha = 0;
            AsyncLoadNextLevel();
        } else {
            gameState = VICTORY;
            endScreenAlpha = 0;
        }
    }
}

// ============================================================================
// 辅助方法
// ============================================================================

void GameManager::AddScorePopup(Vector2 pos, int points) {
    ScorePopup popup;
    popup.position = pos;
    popup.points = points;
    popup.life = 2.0f;
    scorePopups.push_back(popup);
}

void GameManager::ResetBall() {
    ball->active = true;
    ballLaunched = false;
    
    if (multiplayerMode && isHostMode) {
        ball->position.x = paddle->rect.x + paddle->rect.width/2;
    } else if (multiplayerMode && !isHostMode) {
        ball->position.x = paddle2->rect.x + paddle2->rect.width/2;
    } else {
        ball->position.x = paddle->rect.x + paddle->rect.width/2;
    }
    ball->position.y = (multiplayerMode && !isHostMode) ? 
                      (paddle2->rect.y + ball->radius + 5) : 
                      (paddle->rect.y - ball->radius);
    
    ball->speed = {3.5f, -3.5f};
    ball->trailPositions.clear();
}

void GameManager::ResetGame() {
    delete ball;
    delete paddle;
    if (paddle2) delete paddle2;
    
    ball = new Ball({static_cast<float>(screenWidth)/2, static_cast<float>(screenHeight)/2}, {3.5f, -3.5f}, 8);
    
    if (multiplayerMode) {
        float paddleWidth = currentLevel->paddleWidth;
        float paddleY = screenHeight - 50;
        
        paddle = new Paddle(screenWidth/2 - paddleWidth/2, paddleY, paddleWidth, 15);
        paddle2 = new Paddle(screenWidth/2 - paddleWidth/2, paddleY - 100, paddleWidth, 15);
        
        if (isHostMode) {
            paddle->playerID = 1;
            paddle->isLocal = true;
            paddle2->playerID = 2;
            paddle2->isLocal = false;
        } else {
            paddle->playerID = 1;
            paddle->isLocal = false;
            paddle2->playerID = 2;
            paddle2->isLocal = true;
        }
    } else {
        paddle = new Paddle(screenWidth/2 - currentLevel->paddleWidth/2, screenHeight - 50, currentLevel->paddleWidth, 15);
        paddle->playerID = 1;
        paddle->isLocal = true;
    }
    
    score = 0;
    lives = 5;
    ballLaunched = false;
    gameState = PLAYING;
    particleTimer = 0;
    screenShake = 0;
    levelCompleteTimer = 0;
    endScreenAlpha = 0;
    
    InitializeLevel();
}

void GameManager::NextLevel() {
    currentLevelNum++;
    delete currentLevel;
    currentLevel = new Level(currentLevelNum);
    
    ballLaunched = false;
    gameState = PLAYING;
    
    InitializeLevel();
    levelCompleteTimer = 0;
}

// ============================================================================
// 特效系统
// ============================================================================

void GameManager::TriggerEffect(ScreenEffect::Type type, float intensity, float duration) {
    currentEffect.type = type;
    currentEffect.intensity = intensity;
    currentEffect.duration = duration;
    currentEffect.timer = duration;
    
    if (type == ScreenEffect::SHAKE) {
        screenShake = intensity;
    }
}

void GameManager::UpdateEffects(float deltaTime) {
    uiPulse += uiPulseDirection * 5 * deltaTime;
    if (uiPulse >= 1) {
        uiPulse = 1;
        uiPulseDirection = -1;
    } else if (uiPulse <= 0) {
        uiPulse = 0;
        uiPulseDirection = 1;
    }
    
    if (currentEffect.timer > 0) {
        currentEffect.timer -= deltaTime;
    } else {
        currentEffect.type = ScreenEffect::NONE;
    }
}

// ============================================================================
// 异步方法
// ============================================================================

void GameManager::AsyncLoadNextLevel() {
    if (isLoadingLevel) return;
    
    isLoadingLevel = true;
    
    loadingFuture = levelLoader.LoadAsync(
        "level_" + std::to_string(currentLevelNum + 1),
        [this]() -> Level* {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            Level* newLevel = new Level(currentLevelNum + 1);
            return newLevel;
        }
    );
}

void GameManager::CheckAsyncLoading() {
    if (isLoadingLevel && levelLoader.IsReady(loadingFuture)) {
        try {
            Level* newLevel = loadingFuture.get();
            delete currentLevel;
            currentLevel = newLevel;
            isLoadingLevel = false;
        } catch (const std::exception& e) {
            isLoadingLevel = false;
        }
    }
}

// ============================================================================
// 性能统计
// ============================================================================

void GameManager::UpdatePerformanceStats() {
    auto now = std::chrono::steady_clock::now();
    auto elapsed = std::chrono::duration<double>(now - lastPerfPrint);
    
    if (elapsed.count() >= 2.0) {
        lastPerfPrint = now;
        
        std::cout << "=== Performance Stats ===" << std::endl;
        std::cout << "Collision: " << perfMetrics.collisionTimeMs << "ms" << std::endl;
        std::cout << "Particles: " << perfMetrics.particleTimeMs << "ms" << std::endl;
        std::cout << "Active Particles: " << perfMetrics.activeParticles << std::endl;
        std::cout << "Optimizations: Collision=" << (useOptimizedCollision ? "ON" : "OFF")
                  << " Particles=" << (useOptimizedParticles ? "ON" : "OFF") << std::endl;
        std::cout << "=========================" << std::endl;
    }
}

// ============================================================================
// 输入处理
// ============================================================================

void GameManager::HandleInput() {
    if (IsKeyPressed(KEY_ESCAPE)) {
        CloseWindow();
        return;
    }
    
    if (IsKeyPressed(KEY_F5)) {
        SaveGame();
        std::cout << "Game saved (F5)" << std::endl;
    }
    
    if (IsKeyPressed(KEY_F9)) {
        LoadGame();
        std::cout << "Game loaded (F9)" << std::endl;
    }

    if (IsKeyPressed(KEY_R) && (gameState == GAME_OVER || gameState == VICTORY)) {
        ResetGame();
        return;
    }
    
    if (IsKeyPressed(KEY_R) && gameState != GAME_OVER && gameState != VICTORY) {
        ResetGame();
    }
    
    if (IsKeyPressed(KEY_P) && gameState == PLAYING) {
        gameState = PAUSED;
    } else if (IsKeyPressed(KEY_P) && gameState == PAUSED) {
        gameState = PLAYING;
    }
    
    // 性能测试快捷键
    if (IsKeyPressed(KEY_F1)) {
        useOptimizedCollision = !useOptimizedCollision;
        std::cout << "Collision optimization: " << (useOptimizedCollision ? "ON" : "OFF") << std::endl;
    }
    if (IsKeyPressed(KEY_F2)) {
        useOptimizedParticles = !useOptimizedParticles;
        std::cout << "Particle optimization: " << (useOptimizedParticles ? "ON" : "OFF") << std::endl;
    }
    
    if (gameState == PLAYING && IsKeyPressed(KEY_SPACE) && !ballLaunched) {
        ballLaunched = true;
        AddParticleEffectOptimized({ball->position.x, ball->position.y}, YELLOW, 15);
        TriggerEffect(ScreenEffect::FLASH, 0.3f, 0.1f);
        
        if (multiplayerMode && networkManager) {
            networkManager->SendInput(false, false, true);
        }
    }
    
    if (gameState == LEVEL_COMPLETE && IsKeyPressed(KEY_ENTER)) {
        NextLevel();
    }
    
    if (gameState == PLAYING) {
        paddle->Update();
        if (paddle2 && paddle2->isLocal) {
            if (IsKeyDown(KEY_A)) paddle2->rect.x -= paddle2->speed;
            if (IsKeyDown(KEY_D)) paddle2->rect.x += paddle2->speed;
            
            if (paddle2->rect.x < 0) paddle2->rect.x = 0;
            if (paddle2->rect.x + paddle2->rect.width > screenWidth)
                paddle2->rect.x = screenWidth - paddle2->rect.width;
        }
    }
}

// ============================================================================
// 绘制方法
// ============================================================================

void GameManager::Draw() {
    BeginDrawing();
    
    DrawBackground();
    
    // 屏幕特效
    if (currentEffect.type == ScreenEffect::FLASH && currentEffect.timer > 0) {
        float intensity = currentEffect.intensity * (currentEffect.timer / currentEffect.duration);
        DrawRectangle(0, 0, screenWidth, screenHeight, Fade(WHITE, intensity));
    }
    
    // 屏幕震动
    Vector2 drawOffset = {0, 0};
    if (screenShake > 0) {
        drawOffset.x = (rand() % (int)(screenShake * 2 + 1)) - screenShake;
        drawOffset.y = (rand() % (int)(screenShake * 2 + 1)) - screenShake;
    }
    
    Vector2 originalPos = ball->position;
    if (drawOffset.x != 0 || drawOffset.y != 0) {
        ball->position.x += drawOffset.x;
        ball->position.y += drawOffset.y;
    }
    
    // 绘制砖块
    for (auto& brick : bricks) {
        brick.Draw();
    }
    
    // 绘制球
    ball->Draw();
    
    // 绘制挡板
    paddle->Draw();
    if (paddle2) {
        paddle2->Draw();
    }
    
    // 恢复球的位置
    if (drawOffset.x != 0 || drawOffset.y != 0) {
        ball->position = originalPos;
    }
    
    // 优化B：使用对象池绘制粒子
    {
        std::lock_guard<std::mutex> lock(particlePoolMutex);
        for (const auto& pooled : particlePool) {
            if (!pooled.active) continue;
            const Particle& p = pooled.particle;
            Color partColor = p.color;
            partColor.a = (unsigned char)(255 * p.life);
            DrawCircleV(p.position, p.size, partColor);
        }
    }
    
    DrawUI();
    DrawMenus();
    
    EndDrawing();
}

void GameManager::DrawBackground() {
    Color topColor = {10, 10, 30, 255};
    Color bottomColor = {30, 20, 50, 255};
    for (int i = 0; i < screenHeight; i++) {
        float t = (float)i / screenHeight;
        Color gradColor = {
            (unsigned char)(topColor.r * (1 - t) + bottomColor.r * t),
            (unsigned char)(topColor.g * (1 - t) + bottomColor.g * t),
            (unsigned char)(topColor.b * (1 - t) + bottomColor.b * t),
            255
        };
        DrawLine(0, i, screenWidth, i, gradColor);
    }
    
    for (auto& star : stars) {
        float brightness = 0.3f + sin(GetTime() * star.speed) * 0.3f;
        Color starColor = {255, 255, 255, (unsigned char)(brightness * 200)};
        DrawCircleV({star.x, star.y}, star.size, starColor);
    }
}

void GameManager::DrawUI() {
    // 生命值显示
    {
        int lifePanelX = 20;
        int lifePanelY = 20;
        int lifePanelWidth = 180;
        int lifePanelHeight = 50;
        
        DrawRectangleRounded({(float)lifePanelX, (float)lifePanelY, 
                              (float)lifePanelWidth, (float)lifePanelHeight}, 0.3f, 8, Fade(BLACK, 0.6f));
        DrawRectangleRoundedLines({(float)lifePanelX, (float)lifePanelY, 
                                   (float)lifePanelWidth, (float)lifePanelHeight}, 0.3f, 8, DARKGRAY);
        
        int fontSize = 22;
        int textX = lifePanelX + 15;
        int textY = lifePanelY + 8;
        DrawText("LIVES", textX, textY, fontSize, WHITE);
        
        int iconX = textX + MeasureText("LIVES", fontSize) + 10;
        int iconY = lifePanelY + 32;
        int iconSpacing = 20;
        
        for (int i = 0; i < lives; i++) {
            int xPos = iconX + i * iconSpacing;
            Color heartColor = RED;
            if (lives <= 2) {
                if (uiPulse > 0.5f) {
                    heartColor = {255, 100, 100, 255};
                }
            } else if (lives == 3) {
                heartColor = {255, 165, 0, 255};
            }
            
            DrawCircle(xPos, iconY, 8, heartColor);
            DrawCircle(xPos, iconY, 6, {200, 50, 50, 255});
            DrawCircle(xPos - 3, iconY - 3, 3, Fade(WHITE, 0.5f));
        }
    }
    
    // 分数显示
    {
        std::string scoreStr = TextFormat("%d", score);
        int textWidth = MeasureText(scoreStr.c_str(), 28);
        int scorePanelWidth = std::max(160, textWidth + 60);
        int scorePanelX = screenWidth - scorePanelWidth - 20;
        int scorePanelY = 20;
        
        DrawRectangleRounded({(float)scorePanelX, (float)scorePanelY, 
                              (float)scorePanelWidth, 50.0f}, 0.3f, 8, Fade(BLACK, 0.6f));
        DrawRectangleRoundedLines({(float)scorePanelX, (float)scorePanelY, 
                                   (float)scorePanelWidth, 50.0f}, 0.3f, 8, DARKGRAY);
        
        DrawText("SCORE", scorePanelX + 15, scorePanelY + 8, 20, WHITE);
        
        Color scoreColor = (score > 0 && uiPulse > 0.5f) ? YELLOW : WHITE;
        DrawText(scoreStr.c_str(), scorePanelX + 15, scorePanelY + 28, 28, scoreColor);
    }
    
    // 关卡信息
    {
        int levelPanelX = screenWidth / 2 - 120;
        int levelPanelY = 20;
        int levelPanelWidth = 240;
        int levelPanelHeight = 40;
        
        DrawRectangleRounded({(float)levelPanelX, (float)levelPanelY, 
                              (float)levelPanelWidth, (float)levelPanelHeight}, 0.3f, 8, Fade(BLACK, 0.6f));
        DrawRectangleRoundedLines({(float)levelPanelX, (float)levelPanelY, 
                                   (float)levelPanelWidth, (float)levelPanelHeight}, 0.3f, 8, DARKGRAY);
        
        std::string levelText = TextFormat("LEVEL %d: %s", currentLevelNum, currentLevel->GetLevelName().c_str());
        int levelFontSize = 24;
        int levelTextX = screenWidth / 2 - MeasureText(levelText.c_str(), levelFontSize) / 2;
        int levelTextY = levelPanelY + 8;
        
        Color levelColor = LIGHTGRAY;
        if (currentLevelNum == 3) {
            levelColor = {255, 150, 150, 255};
        } else if (currentLevelNum == 2) {
            levelColor = {150, 255, 150, 255};
        }
        
        DrawText(levelText.c_str(), levelTextX + 1, levelTextY + 1, levelFontSize, Fade(BLACK, 0.5f));
        DrawText(levelText.c_str(), levelTextX, levelTextY, levelFontSize, levelColor);
        
        // 进度条
        int totalBricks = bricks.size();
        int destroyedBricks = 0;
        for (const auto& brick : bricks) {
            if (!brick.active && !brick.indestructible) {
                destroyedBricks++;
            }
        }
        
        if (totalBricks > 0) {
            float progress = (float)destroyedBricks / totalBricks;
            int progressBarWidth = 180;
            int progressBarHeight = 6;
            int progressBarX = screenWidth / 2 - progressBarWidth / 2;
            int progressBarY = levelPanelY + levelPanelHeight + 5;
            
            DrawRectangle(progressBarX, progressBarY, progressBarWidth, progressBarHeight, Fade(BLACK, 0.5f));
            
            Color progressColor = {100, 255, 100, 255};
            if (progress < 0.3f) progressColor = RED;
            else if (progress < 0.7f) progressColor = ORANGE;
            
            int filledWidth = (int)(progressBarWidth * progress);
            DrawRectangle(progressBarX, progressBarY, filledWidth, progressBarHeight, progressColor);
            DrawRectangleLines(progressBarX, progressBarY, progressBarWidth, progressBarHeight, DARKGRAY);
            
            std::string progressText = TextFormat("%.0f%%", progress * 100);
            int progressFontSize = 16;
            int progressTextX = screenWidth / 2 - MeasureText(progressText.c_str(), progressFontSize) / 2;
            int progressTextY = progressBarY + progressBarHeight + 5;
            DrawText(progressText.c_str(), progressTextX, progressTextY, progressFontSize, WHITE);
        }
    }
    
    // 分数弹出
    for (const auto& popup : scorePopups) {
        int fontSize = 18 + (int)((1.0f - popup.life) * 10);
        DrawText(TextFormat("+%d", popup.points), 
                (int)popup.position.x, (int)popup.position.y, 
                fontSize, Fade(YELLOW, popup.life));
    }
    
    // ========== 添加保存提示 ==========
    if (showingLoadPrompt) {
        loadPromptTimer -= GetFrameTime();
        float alpha = std::min(1.0f, loadPromptTimer);
        DrawText("GAME SAVED", screenWidth/2 - 60, screenHeight - 80, 20, Fade(GREEN, alpha));
        if (loadPromptTimer <= 0) {
            showingLoadPrompt = false;
        }
    }
}

void GameManager::DrawNetworkInfo() {
    if (multiplayerMode && networkManager) {
        std::string status = networkManager->IsConnected() ? "CONNECTED" : "DISCONNECTED";
        std::string role = networkManager->GetRole() == NetworkManager::HOST ? "HOST" : "CLIENT";
        std::string info = role + " - " + status;
        DrawText(info.c_str(), 10, screenHeight - 30, 18, networkManager->IsConnected() ? GREEN : RED);
    }
}

void GameManager::DrawMenus() {
    if (gameState == PAUSED) {
        DrawRectangle(0, 0, screenWidth, screenHeight, Fade(BLACK, 0.7f));
        DrawText("PAUSED", screenWidth/2 - MeasureText("PAUSED", 60)/2, 180, 60, YELLOW);
        DrawText("Press P to resume", screenWidth/2 - MeasureText("Press P to resume", 25)/2, 280, 25, WHITE);
        DrawText("Press R to restart", screenWidth/2 - MeasureText("Press R to restart", 25)/2, 320, 25, WHITE);
        DrawText("Press ESC to quit", screenWidth/2 - MeasureText("Press ESC to quit", 25)/2, 360, 25, LIGHTGRAY);
        DrawText("F1: Grid Collision  F2: Particle Pool", 
                 screenWidth/2 - MeasureText("F1: Grid Collision  F2: Particle Pool", 18)/2, 
                 420, 18, Fade(WHITE, 0.5f));
    } 
    else if (gameState == LEVEL_COMPLETE) {
        endScreenAlpha += GetFrameTime() * 2;
        if (endScreenAlpha > 1) endScreenAlpha = 1;
        
        DrawRectangle(0, 0, screenWidth, screenHeight, Fade(BLACK, 0.7f * endScreenAlpha));
        
        float pulse = (sin(GetTime() * 5) + 1) / 2;
        Color completeColor = {100, 255, 100, (unsigned char)(150 + 105 * pulse)};
        
        DrawText("LEVEL COMPLETE!", screenWidth/2 - MeasureText("LEVEL COMPLETE!", 50)/2, 
                 150, 50, completeColor);
        
        DrawText(TextFormat("SCORE: %d", score), 
                 screenWidth/2 - MeasureText(TextFormat("SCORE: %d", score), 35)/2, 
                 240, 35, YELLOW);
        
        DrawText("Press ENTER to continue", 
                 screenWidth/2 - MeasureText("Press ENTER to continue", 25)/2, 
                 420, 25, Fade(WHITE, 0.7f + 0.3f * pulse));
    } 
    else if (gameState == GAME_OVER) {
        endScreenAlpha += GetFrameTime() * 2;
        if (endScreenAlpha > 1) endScreenAlpha = 1;
        
        DrawRectangle(0, 0, screenWidth, screenHeight, Fade(BLACK, 0.85f * endScreenAlpha));
        
        float pulse = (sin(GetTime() * 3) + 1) / 2;
        Color gameOverColor = {255, 80, 80, (unsigned char)(180 + 75 * pulse)};
        
        DrawText("GAME OVER", screenWidth/2 - MeasureText("GAME OVER", 60)/2, 
                 100, 60, gameOverColor);
        
        DrawText(TextFormat("FINAL SCORE: %d", score), 
                 screenWidth/2 - MeasureText(TextFormat("FINAL SCORE: %d", score), 40)/2, 
                 180, 40, WHITE);
        
        int levelsCompleted = currentLevelNum - 1;
        DrawText(TextFormat("LEVELS COMPLETED: %d / 3", levelsCompleted), 
                 screenWidth/2 - MeasureText(TextFormat("LEVELS COMPLETED: %d / 3", levelsCompleted), 25)/2, 
                 240, 25, LIGHTGRAY);
        
        std::string rank;
        Color rankColor;
        if (score >= 1500) {
            rank = "S";
            rankColor = GOLD;
        } else if (score >= 1000) {
            rank = "A";
            rankColor = {100, 255, 100, 255};
        } else if (score >= 600) {
            rank = "B";
            rankColor = {100, 100, 255, 255};
        } else if (score >= 300) {
            rank = "C";
            rankColor = {255, 200, 100, 255};
        } else {
            rank = "D";
            rankColor = {200, 200, 200, 255};
        }
        
        DrawText(TextFormat("RANK: %s", rank.c_str()), 
                 screenWidth/2 - MeasureText(TextFormat("RANK: %s", rank.c_str()), 35)/2, 
                 290, 35, rankColor);
        
        Rectangle restartBtn = {(float)(screenWidth/2 - 120), 360.0f, 100.0f, 40.0f};
        Rectangle quitBtn = {(float)(screenWidth/2 + 20), 360.0f, 100.0f, 40.0f};
        
        bool hoverRestart = CheckCollisionPointRec(GetMousePosition(), restartBtn);
        bool hoverQuit = CheckCollisionPointRec(GetMousePosition(), quitBtn);
        
        DrawRectangleRec(restartBtn, hoverRestart ? DARKGREEN : GREEN);
        DrawRectangleLinesEx(restartBtn, 2, WHITE);
        DrawText("RESTART", (int)restartBtn.x + 15, (int)restartBtn.y + 12, 20, WHITE);
        
        DrawRectangleRec(quitBtn, hoverQuit ? MAROON : RED);
        DrawRectangleLinesEx(quitBtn, 2, WHITE);
        DrawText("QUIT", (int)quitBtn.x + 30, (int)quitBtn.y + 12, 20, WHITE);
        
        DrawText("Press R to restart  |  ESC to quit", 
                 screenWidth/2 - MeasureText("Press R to restart  |  ESC to quit", 20)/2, 
                 470, 20, Fade(WHITE, 0.6f));
        
        if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
            if (hoverRestart) {
                ResetGame();
            } else if (hoverQuit) {
                CloseWindow();
            }
        }
    } 
    else if (gameState == VICTORY) {
        endScreenAlpha += GetFrameTime() * 2;
        if (endScreenAlpha > 1) endScreenAlpha = 1;
        
        DrawRectangle(0, 0, screenWidth, screenHeight, Fade(BLACK, 0.85f * endScreenAlpha));
        
        float pulse = (sin(GetTime() * 4) + 1) / 2;
        Color victoryColor = {255, 215, 0, (unsigned char)(200 + 55 * pulse)};
        
        DrawText("VICTORY!", screenWidth/2 - MeasureText("VICTORY!", 70)/2, 
                 100, 70, victoryColor);
        
        DrawText("CONGRATULATIONS!", screenWidth/2 - MeasureText("CONGRATULATIONS!", 40)/2, 
                 180, 40, GOLD);
        
        DrawText(TextFormat("FINAL SCORE: %d", score), 
                 screenWidth/2 - MeasureText(TextFormat("FINAL SCORE: %d", score), 40)/2, 
                 240, 40, WHITE);
        
        if (lives == 5) {
            DrawText("PERFECT GAME!", screenWidth/2 - MeasureText("PERFECT GAME!", 35)/2, 
                     300, 35, {255, 100, 255, 255});
        }
        
        Rectangle replayBtn = {(float)(screenWidth/2 - 130), 360.0f, 110.0f, 45.0f};
        Rectangle quitBtnVictory = {(float)(screenWidth/2 + 20), 360.0f, 110.0f, 45.0f};
        
        bool hoverReplay = CheckCollisionPointRec(GetMousePosition(), replayBtn);
        bool hoverQuitVictory = CheckCollisionPointRec(GetMousePosition(), quitBtnVictory);
        
        DrawRectangleRec(replayBtn, hoverReplay ? DARKGREEN : GREEN);
        DrawRectangleLinesEx(replayBtn, 2, WHITE);
        DrawText("PLAY AGAIN", (int)replayBtn.x + 15, (int)replayBtn.y + 12, 20, WHITE);
        
        DrawRectangleRec(quitBtnVictory, hoverQuitVictory ? MAROON : RED);
        DrawRectangleLinesEx(quitBtnVictory, 2, WHITE);
        DrawText("QUIT", (int)quitBtnVictory.x + 35, (int)quitBtnVictory.y + 12, 20, WHITE);
        
        DrawText("Press R to play again  |  ESC to quit", 
                 screenWidth/2 - MeasureText("Press R to play again  |  ESC to quit", 20)/2, 
                 500, 20, Fade(WHITE, 0.6f));
        
        if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
            if (hoverReplay) {
                ResetGame();
            } else if (hoverQuitVictory) {
                CloseWindow();
            }
        }
    }
}

// ============================================================================
// 存档/读档方法
// ============================================================================

void GameManager::SaveGame() {
    SaveData data;
    data.currentLevel = currentLevelNum;
    data.score = score;
    data.lives = lives;
    data.ballLaunched = ballLaunched;
    
    if (SaveManager::Save(data)) {
        std::cout << "Game saved: Level " << currentLevelNum 
                  << ", Score " << score << std::endl;
        showingLoadPrompt = true;
        loadPromptTimer = 2.0f;
    } else {
        std::cerr << "Failed to save game: " << SaveManager::GetLastError() << std::endl;
    }
}

void GameManager::LoadGame() {
    SaveData data;
    if (!SaveManager::Load(data)) {
        std::cerr << "Failed to load save: " << SaveManager::GetLastError() << std::endl;
        return;
    }
    
    // 恢复游戏状态
    currentLevelNum = data.currentLevel;
    score = data.score;
    lives = data.lives;
    ballLaunched = data.ballLaunched;
    
    // 重新加载关卡
    delete currentLevel;
    currentLevel = new Level(currentLevelNum);
    InitializeLevel();
    
    gameState = PLAYING;
    
    std::cout << "Game loaded: Level " << currentLevelNum 
              << ", Score " << score << ", Lives " << lives << std::endl;
    
    showingLoadPrompt = true;
    loadPromptTimer = 2.0f;
}

bool GameManager::TryLoadSaveFile() {
    if (!SaveManager::SaveExists()) {
        return false;
    }
    
    SaveData data;
    if (SaveManager::Load(data)) {
        currentLevelNum = data.currentLevel;
        score = data.score;
        lives = data.lives;
        ballLaunched = data.ballLaunched;
        
        delete currentLevel;
        currentLevel = new Level(currentLevelNum);
        InitializeLevel();
        
        std::cout << "Auto-loaded save: Level " << currentLevelNum << std::endl;
        return true;
    }
    
    return false;
}

bool GameManager::ShouldClose() const {
    return WindowShouldClose();
}