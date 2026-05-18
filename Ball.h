#ifndef BALL_H
#define BALL_H

#include "raylib.h"
#include <vector>

class Ball {
public:
    Vector2 position;
    Vector2 speed;
    float radius;
    bool active;
    
    Color color;
    float trailTimer;
    std::vector<Vector2> trailPositions;
    static const int TRAIL_LENGTH = 8;

    Ball(Vector2 pos, Vector2 sp, float r);
    void Move();
    void Draw();
    void UpdateTrail();
    void BounceEdge(int screenWidth, int screenHeight);
    void Reset(Vector2 pos, Vector2 sp);
};

#endif