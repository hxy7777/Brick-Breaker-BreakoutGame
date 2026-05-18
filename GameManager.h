#ifndef GAME_MANAGER_H
#define GAME_MANAGER_H

#include "raylib.h"
#include "Ball.h"
#include "Paddle.h"
#include "Brick.h"
#include "Level.h"
#include "NetworkManager.h"
#include "ThreadSafeQueue.h"
#include "AsyncLoader.h"
#include "SpatialGrid.h"
#include <vector>
#include <string>
#include <future>
#include <atomic>
#include <mutex>
#include <queue>
#include <chrono>

#ifndef GAME_PI
#define GAME_PI 3.14159265358979323846f
#endif

struct Particle {
    Vector2 position;
    Vector2 velocity;
    float life;
    Color color;
    float size;
};

struct ScorePopup {
    Vector2 position;
    int points;
    float life;
};

struct ScreenEffect {
    enum Type { FLASH, SHAKE, NONE };
    Type type;
    float intensity;
    float duration;
    float timer;
};

struct PooledParticle {
    Particle particle;
    bool active;
};

class GameManager {
public:
    enum GameState { PLAYING, GAME_OVER, VICTORY, LEVEL_COMPLETE, PAUSED };
    
    GameManager(int screenW, int screenH, bool multiplayer = false, bool isHost = true);
    ~GameManager();
    
    void Update();
    void Draw();
    void ResetGame();
    void NextLevel();

    void SaveGame();           // 存档
    void LoadGame();           // 读档
    bool TryLoadSaveFile();    // 尝试加载存档
    
    bool ShouldClose() const;
    
    // 性能测试开关
    bool useOptimizedCollision = true;   // F1 切换
    bool useOptimizedParticles = true;   // F2 切换
    
private:
    int screenWidth;
    int screenHeight;
    GameState gameState;
    
    Ball* ball;
    Paddle* paddle;
    Paddle* paddle2 = nullptr;
    std::vector<Brick> bricks;
    
    std::vector<PooledParticle> particlePool;
    std::queue<int> freeParticleIndices;
    mutable std::mutex particlePoolMutex;
    
    Level* currentLevel;
    int currentLevelNum;
    int score;
    int lives;
    bool ballLaunched;
    
    float particleTimer;
    float screenShake;
    float levelCompleteTimer;
    
    const float MIN_SPEED = 2.5f;
    const float MAX_SPEED = 9.0f;
    
    std::vector<ScorePopup> scorePopups;
    
    ScreenEffect currentEffect;
    
    float uiPulse;
    float uiPulseDirection;
    
    struct Star {
        float x, y;
        float speed;
        float size;
    };
    std::vector<Star> stars;
    
    float endScreenAlpha;
    float endScreenTimer;
    
    NetworkManager* networkManager = nullptr;
    bool multiplayerMode = false;
    bool isHostMode = true;
    float networkUpdateTimer = 0;
    const float NETWORK_UPDATE_INTERVAL = 0.016f;
  
    SpatialGrid* spatialGrid = nullptr;
    
    // 异步资源加载
    AsyncResourceLoader<Level*> levelLoader;
    std::future<Level*> loadingFuture;
    std::atomic<bool> isLoadingLevel{false};
    
    // 异步粒子系统
    std::thread particleThread;
    std::atomic<bool> particleThreadRunning{false};
    ThreadSafeQueue<std::function<void()>> particleTasks;
    
    // 性能统计
    struct PerformanceMetrics {
        double collisionTimeMs = 0;
        double particleTimeMs = 0;
        int activeParticles = 0;
    } perfMetrics;
    std::chrono::steady_clock::time_point lastPerfPrint;
    
    void HandleInput();
    void UpdateGame();
    void DrawUI();
    void DrawMenus();
    void DrawNetworkInfo();
  
    int AllocateParticle(const Particle& p);
    void FreeParticle(int index);
    void UpdateParticlesOptimized();
    void AddParticleEffectOptimized(Vector2 pos, Color color, int count);

    void UpdateParticlesOriginal();
    void AddParticleEffectOriginal(Vector2 pos, Color color, int count);
    
    void AddScorePopup(Vector2 pos, int points);
    
    void CheckBallBrickCollisionOptimized();
    void CheckBallBrickCollisionOriginal();
    
    void CheckBallPaddleCollision();
    void CheckLevelComplete();
    void CheckGameOver();
    
    void ResetBall();
    void InitializeLevel();
    void HandlePaddleCollision(Paddle* paddle);
    
    void InitializeNetwork(bool isHost, const std::string& address = "127.0.0.1");
    void UpdateNetwork(float deltaTime);
    void ApplyNetworkPrediction();
    void SendStateUpdate();
    
    void TriggerEffect(ScreenEffect::Type type, float intensity, float duration);
    void UpdateEffects(float deltaTime);
    void DrawBackground();
    void InitStars();
    
    // 异步方法
    void AsyncLoadNextLevel();
    void CheckAsyncLoading();
    void InitAsyncParticleSystem();
    void ShutdownAsyncParticleSystem();
    
    // 性能统计
    void UpdatePerformanceStats();
    void PrintPerformanceStats();

    bool showingLoadPrompt = false;
    float loadPromptTimer = 0;
};

#endif