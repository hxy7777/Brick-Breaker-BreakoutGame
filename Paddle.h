#ifndef PADDLE_H
#define PADDLE_H

#include "raylib.h"

class Paddle {
public:
    Rectangle rect;
    float speed;
    Color color;
    float glowIntensity;
    
    // 新增网络相关属性
    int playerID = 1;      // 1: 玩家1, 2: 玩家2
    bool isLocal = true;   // 是否是本地控制
    
    Paddle(float x, float y, float w, float h);
    void Draw();
    void MoveLeft();
    void MoveRight();
    void Update();
    void Reset(float x, float y);
    float GetX() const { return rect.x; }
    float GetWidth() const { return rect.width; }
};
#endif