#ifndef LEVEL_H
#define LEVEL_H

#include "raylib.h"
#include "Brick.h"
#include <vector>
#include <string>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

class Level {
public:
    int levelNumber;
    int rows;
    int cols;
    float brickWidth;
    float brickHeight;
    float startX;
    float startY;
    float spacing;
    float ballSpeedMultiplier;
    int paddleWidth;
    Color backgroundColor;
    std::string levelName;
    
    Level(int num);
    ~Level() = default;
    
    void CreateBricks(std::vector<Brick>& bricks);
    int GetRequiredScore() const;
    std::string GetLevelName() const;
    
    // 新增：从JSON文件加载
    bool LoadFromFile(int levelNum);
    
    // 新增：获取错误信息
    std::string GetLastError() const { return lastError; }
    
private:
    std::string lastError;
    
    // 辅助方法：将字符串颜色转换为Color
    Color StringToColor(const std::string& colorName);
    
    void CreateLevelFromConfig(std::vector<Brick>& bricks);
};

#endif