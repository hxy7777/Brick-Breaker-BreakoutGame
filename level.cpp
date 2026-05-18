#include "Level.h"
#include <fstream>
#include <iostream>
#include <sstream>

Level::Level(int num) : levelNumber(num) {
    if (!LoadFromFile(num)) {
        // 加载失败时使用默认值（fallback）
        std::cerr << "Warning: Failed to load level " << num 
                  << ", using defaults. Error: " << lastError << std::endl;
        
        rows = 4;
        cols = 8;
        brickWidth = 75;
        brickHeight = 25;
        startX = 50;
        startY = 100;
        spacing = 8;
        paddleWidth = 100;
        ballSpeedMultiplier = 1.0f;
        levelName = "DEFAULT";
    }
}

bool Level::LoadFromFile(int levelNum) {
    std::string filename = "levels/level" + std::to_string(levelNum) + ".json";
    
    std::ifstream file(filename);
    if (!file.is_open()) {
        lastError = "Cannot open file: " + filename;
        return false;
    }
    
    std::stringstream buffer;
    buffer << file.rdbuf();
    std::string content = buffer.str();
    file.close();
    
    try {
        json j = json::parse(content);
        
        // 检查版本
        int version = j.value("version", 0);
        if (version != 1) {
            lastError = "Unsupported version: " + std::to_string(version);
            return false;
        }
        
        // 读取所有配置
        levelName = j.value("name", "UNKNOWN");
        rows = j.value("rows", 4);
        cols = j.value("cols", 8);
        brickWidth = j.value("brick_width", 75.0f);
        brickHeight = j.value("brick_height", 25.0f);
        startX = j.value("start_x", 50.0f);
        startY = j.value("start_y", 100.0f);
        spacing = j.value("spacing", 8.0f);
        paddleWidth = j.value("paddle_width", 100);
        ballSpeedMultiplier = j.value("ball_speed_multiplier", 1.0f);
        
        return true;
        
    } catch (const json::parse_error& e) {
        lastError = std::string("JSON parse error: ") + e.what();
        return false;
    } catch (const std::exception& e) {
        lastError = std::string("Unknown error: ") + e.what();
        return false;
    }
}

Color Level::StringToColor(const std::string& colorName) {
    if (colorName == "RED") return RED;
    if (colorName == "ORANGE") return ORANGE;
    if (colorName == "YELLOW") return YELLOW;
    if (colorName == "GREEN") return GREEN;
    if (colorName == "BLUE") return BLUE;
    if (colorName == "DARKGRAY") return DARKGRAY;
    return WHITE;
}

void Level::CreateBricks(std::vector<Brick>& bricks) {
    CreateLevelFromConfig(bricks);
}

void Level::CreateLevelFromConfig(std::vector<Brick>& bricks) {
    bricks.clear();
    
    // 根据难度设置不同的颜色模式
    Color colors[] = {RED, ORANGE, YELLOW, GREEN, BLUE};
    
    for (int row = 0; row < rows; row++) {
        for (int col = 0; col < cols; col++) {
            float x = startX + col * (brickWidth + spacing);
            float y = startY + row * (brickHeight + spacing);
            Brick brick(x, y, brickWidth, brickHeight);
            
            // 根据关卡号设置砖块属性
            if (levelNumber == 1) {
                // 关卡1：简单，普通砖块
                brick.color = colors[row % 5];
                
            } else if (levelNumber == 2) {
                // 关卡2：中等，有一些加强砖块
                brick.color = colors[row % 5];
                
                if (row == 0 && (col == 2 || col == 6)) {
                    brick.SetHitPoints(2);
                } else if (row == 1 && (col == 0 || col == cols - 1)) {
                    brick.SetIndestructible(true);
                    brick.color = DARKGRAY;
                } else if (row == rows - 1 && (col % 3 == 0)) {
                    brick.SetHitPoints(2);
                }
                
            } else if (levelNumber == 3) {
                // 关卡3：困难，复杂的砖块布局
                brick.color = colors[row % 5];
                
                if (row == 0) {
                    if (col == 4 || col == 5) {
                        brick.SetIndestructible(true);
                        brick.color = DARKGRAY;
                    }
                } else if (row == 1) {
                    if (col >= 3 && col <= 6) {
                        brick.SetIndestructible(true);
                        brick.color = DARKGRAY;
                    }
                } else if (row == 2) {
                    if (col == 2 || col == 7) {
                        brick.SetHitPoints(3);
                    }
                } else if (row == rows - 1) {
                    brick.SetHitPoints(2);
                }
                
                if (!brick.indestructible && brick.hitPoints == 1 && 
                    (col * row) % 7 == 0 && row > 2 && row < rows - 1) {
                    brick.SetHitPoints(3);
                }
            }
            
            bricks.push_back(brick);
        }
    }
}

int Level::GetRequiredScore() const {
    int totalBricks = rows * cols;
    return totalBricks * 15;
}

std::string Level::GetLevelName() const {
    return levelName;
}