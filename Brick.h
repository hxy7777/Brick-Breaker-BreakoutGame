#ifndef BRICK_H
#define BRICK_H

#include "raylib.h"

class Brick {
public:
    Rectangle rect;
    bool active;
    Color color;
    int hitPoints;
    bool indestructible;
    float shakeOffset;
    
    Brick(float x, float y, float w, float h);
    void Draw();
    bool Hit();
    bool IsActive() const;
    void Reset();
    void SetHitPoints(int hp);
    void SetIndestructible(bool ind);
    void UpdateShake();
};

#endif