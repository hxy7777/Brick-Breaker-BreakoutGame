#include "Paddle.h"
#include <cmath>

Paddle::Paddle(float x, float y, float w, float h) {
    rect = { x, y, w, h };
    speed = 8.0f;
    color = {64, 128, 255, 255};
    glowIntensity = 0.5f;
    playerID = 1;
    isLocal = true;
}

void Paddle::Draw() {
    Color drawColor = color;
    if (playerID == 2) {
        drawColor = {255, 128, 64, 255};
    }
    
    if (!isLocal) {
        drawColor.a = 180;
    }
    
    // 动态发光效果
    float pulse = (sin(GetTime() * 8) + 1) / 2;
    glowIntensity = 0.3f + pulse * 0.3f;
    
    // 绘制外发光
    for (int i = 3; i > 0; i--) {
        float alpha = glowIntensity * (0.3f / i);
        Color glowColor = drawColor;
        glowColor.a = (unsigned char)(100 * alpha);
        Rectangle glowRect = {rect.x - i, rect.y - i, rect.width + i * 2, rect.height + i * 2};
        DrawRectangleRec(glowRect, glowColor);
    }
    
    // 阴影
    Rectangle shadowRect = {rect.x + 3, rect.y + 3, rect.width, rect.height};
    DrawRectangleRec(shadowRect, Fade(BLACK, 0.3f));
    
    // 渐变主体
    Color lightColor = {
        (unsigned char)std::min(255, drawColor.r + 60),
        (unsigned char)std::min(255, drawColor.g + 60),
        (unsigned char)std::min(255, drawColor.b + 60),
        drawColor.a
    };
    DrawRectangleGradientH(rect.x, rect.y, rect.width, rect.height, lightColor, drawColor);
    
    // 顶部高光
    DrawRectangle(rect.x + 2, rect.y + 2, rect.width - 4, 3, Fade(WHITE, 0.5f));
    
    // 底部阴影
    DrawRectangle(rect.x + 2, rect.y + rect.height - 4, rect.width - 4, 2, Fade(BLACK, 0.3f));
    
    // 边框
    DrawRectangleLinesEx(rect, 2, Fade(WHITE, 0.4f));
    
    // 装饰条纹
    DrawRectangle(rect.x + 5, rect.y + 5, rect.width - 10, 2, Fade(WHITE, 0.3f));
    DrawRectangle(rect.x + 5, rect.y + rect.height - 7, rect.width - 10, 2, Fade(WHITE, 0.2f));
    
    // 中心装饰线
    DrawLine(rect.x + rect.width/2, rect.y + 3, rect.x + rect.width/2, rect.y + rect.height - 3, Fade(WHITE, 0.4f));
    
    // 玩家ID标签
    if (playerID == 2) {
        DrawText("P2", rect.x + rect.width/2 - 12, rect.y - 22, 20, YELLOW);
        DrawText("P2", rect.x + rect.width/2 - 11, rect.y - 23, 20, Fade(BLACK, 0.5f));
    }
}

void Paddle::MoveLeft() {
    rect.x -= speed;
    if (rect.x < 0) rect.x = 0;
}

void Paddle::MoveRight() {
    rect.x += speed;
    if (rect.x + rect.width > GetScreenWidth())
        rect.x = GetScreenWidth() - rect.width;
}

void Paddle::Update() {
    if (isLocal) {
        if (IsKeyDown(KEY_LEFT)) MoveLeft();
        if (IsKeyDown(KEY_RIGHT)) MoveRight();
    }
}

void Paddle::Reset(float x, float y) {
    rect.x = x;
    rect.y = y;
}