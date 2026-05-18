#include "Brick.h"
#include <cmath>

Brick::Brick(float x, float y, float w, float h) {
    rect = { x, y, w, h };
    active = true;
    color = GREEN;
    hitPoints = 1;
    indestructible = false;
    shakeOffset = 0;
}

void Brick::UpdateShake() {
    if (shakeOffset > 0) {
        shakeOffset -= 0.5f;
    }
}

void Brick::Draw() {
    if (active) {
        Color drawColor = color;
        if (indestructible) {
            drawColor = {80, 80, 100, 255};
        } else if (hitPoints == 3) {
            drawColor = {255, 80, 80, 255};
        } else if (hitPoints == 2) {
            drawColor = {255, 160, 80, 255};
        }
        
        float xOffset = (shakeOffset > 0) ? (sin(GetTime() * 50) * 2) : 0;
        Rectangle drawRect = {rect.x + xOffset, rect.y, rect.width, rect.height};
        
        Color darkColor = {(unsigned char)(drawColor.r / 2), 
                           (unsigned char)(drawColor.g / 2), 
                           (unsigned char)(drawColor.b / 2), 255};
        
        DrawRectangle(drawRect.x, drawRect.y, drawRect.width, 3, Fade(WHITE, 0.8f));
        DrawRectangle(drawRect.x, drawRect.y, 3, drawRect.height, Fade(WHITE, 0.6f));
        DrawRectangle(drawRect.x, drawRect.y + drawRect.height - 2, drawRect.width, 2, Fade(BLACK, 0.3f));
        DrawRectangle(drawRect.x + drawRect.width - 2, drawRect.y, 2, drawRect.height, Fade(BLACK, 0.3f));
        
        DrawRectangleRec(drawRect, drawColor);
        
        if (indestructible) {
            DrawRectangleLinesEx(drawRect, 2, Fade(LIGHTGRAY, 0.8f));
        } else {
            DrawRectangleLinesEx(drawRect, 1, Fade(DARKGREEN, 0.5f));
        }
        
        if (hitPoints > 1 && !indestructible) {
            for (int i = 0; i < hitPoints; i++) {
                DrawCircle(rect.x + rect.width - 10 - i * 7, rect.y + 8, 3, YELLOW);
                DrawCircle(rect.x + rect.width - 10 - i * 7, rect.y + 8, 2, ORANGE);
            }
        }
        
        for (int i = 0; i < 3; i++) {
            DrawCircle(rect.x + rect.width / 4 + i * rect.width / 4, rect.y + rect.height / 2, 1, Fade(WHITE, 0.3f));
        }
        
        UpdateShake();
    }
}

bool Brick::Hit() {
    if (indestructible) {
        shakeOffset = 3;
        return false;
    }
    
    shakeOffset = 5;
    hitPoints--;
    if (hitPoints <= 0) {
        active = false;
        return true;
    }
    return false;
}

bool Brick::IsActive() const {
    return active;
}

void Brick::Reset() {
    active = true;
    hitPoints = 1;
    indestructible = false;
    shakeOffset = 0;
}

void Brick::SetHitPoints(int hp) {
    hitPoints = hp;
}

void Brick::SetIndestructible(bool ind) {
    indestructible = ind;
}