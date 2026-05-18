#include "Ball.h"
#include <cmath>

Ball::Ball(Vector2 pos, Vector2 sp, float r) {
    position = pos;
    speed = sp;
    radius = r;
    active = true;
    color = {255, 100, 100, 255};
    trailTimer = 0;
}

void Ball::Move() {
    UpdateTrail();
    position.x += speed.x;
    position.y += speed.y;
}

void Ball::UpdateTrail() {
    trailPositions.insert(trailPositions.begin(), position);
    if (trailPositions.size() > TRAIL_LENGTH) {
        trailPositions.pop_back();
    }
}

void Ball::Draw() {
    for (size_t i = 0; i < trailPositions.size(); i++) {
        float alpha = 0.2f * (1.0f - (float)i / trailPositions.size());
        float size = radius * (0.6f + 0.4f * (float)i / trailPositions.size());
        Color trailColor = {255, 100, 100, (unsigned char)(80 * alpha)};
        DrawCircleV(trailPositions[i], size, trailColor);
    }
    
    for (int i = 3; i > 0; i--) {
        float alpha = 0.15f / i;
        Color glowColor = {255, 120, 120, (unsigned char)(100 * alpha)};
        DrawCircleV(position, radius + i * 2.5f, glowColor);
    }
    
    DrawCircleV(position, radius, color);
    
    Vector2 highlightPos = {position.x - radius * 0.25f, position.y - radius * 0.25f};
    DrawCircleV(highlightPos, radius * 0.3f, Fade(WHITE, 0.6f));
    
    DrawCircleLinesV(position, radius + 1, Fade(WHITE, 0.3f));
}

void Ball::BounceEdge(int screenWidth, int screenHeight) {
    if (position.x - radius <= 0) {
        speed.x = -speed.x;
        position.x = radius;
    } else if (position.x + radius >= screenWidth) {
        speed.x = -speed.x;
        position.x = screenWidth - radius;
    }
    
    if (position.y - radius <= 0) {
        speed.y = -speed.y;
        position.y = radius;
    }
    else if (position.y + radius >= screenHeight) {
        active = false;
    }
}

void Ball::Reset(Vector2 pos, Vector2 sp) {
    position = pos;
    speed = sp;
    active = true;
    trailPositions.clear();
}