// main.cpp - Breakout Game (Simplified Menu Interface) - English Version
#include "raylib.h"
#include "GameManager.h"
#include "SaveData.h"
#include <iostream>
#include <string>
#include <cstring>
#include <cstdlib>
#include <cmath>
#include <vector>

// Star structure
struct Star {
    float x, y;
    float speed;
    float size;
};

// Dynamic stars array
std::vector<Star> stars;

// Initialize star background
void InitStars() {
    stars.clear();
    for (int i = 0; i < 200; i++) {
        Star star;
        star.x = GetRandomValue(0, 800);
        star.y = GetRandomValue(0, 600);
        star.speed = GetRandomValue(20, 100) / 100.0f;
        star.size = GetRandomValue(1, 4);
        stars.push_back(star);
    }
}

// Draw dynamic starfield background
void DrawStarfieldBackground() {
    // Deep space gradient
    for (int i = 0; i < 600; i++) {
        float t = (float)i / 600;
        Color gradColor = {
            (unsigned char)(20 * (1 - t) + 5 * t),
            (unsigned char)(15 * (1 - t) + 5 * t),
            (unsigned char)(30 * (1 - t) + 10 * t),
            255
        };
        DrawLine(0, i, 800, i, gradColor);
    }
    
    // Stars
    for (auto& star : stars) {
        float brightness = 0.4f + sin(GetTime() * star.speed) * 0.3f;
        Color starColor = {255, 255, 255, (unsigned char)(brightness * 200)};
        DrawCircleV({star.x, star.y}, star.size, starColor);
        
        // Star movement
        star.y += star.speed;
        if (star.y > 600) {
            star.y = 0;
            star.x = GetRandomValue(0, 800);
        }
    }
}

// Draw styled button
void DrawStyledButton(Rectangle rect, const char* text, int fontSize, bool isSelected, Color baseColor) {
    // Button background
    unsigned char r = baseColor.r;
    unsigned char g = baseColor.g;
    unsigned char b = baseColor.b;
    
    Color btnColor = isSelected ? 
        (Color){ 
            (unsigned char)(r + 40 > 255 ? 255 : r + 40),
            (unsigned char)(g + 40 > 255 ? 255 : g + 40),
            (unsigned char)(b + 40 > 255 ? 255 : b + 40), 
            255 
        } :
        (Color){r, g, b, 180};
    
    // Rounded rectangle
    DrawRectangleRounded(rect, 0.8f, 10, btnColor);
    
    // Glowing border
    if (isSelected) {
        DrawRectangleRoundedLines(rect, 0.8f, 10, (Color){255, 255, 200, 255});
        
        // Pulsing effect
        float pulse = (sin(GetTime() * 8) + 1) / 2;
        Color pulseColor = Fade(YELLOW, pulse * 0.5f);
        
        // Draw outer border for pulsing effect
        Rectangle outerRect = {
            rect.x - 4.0f, 
            rect.y - 4.0f, 
            rect.width + 8.0f, 
            rect.height + 8.0f
        };
        DrawRectangleRoundedLines(outerRect, 0.8f, 10, pulseColor);
    } else {
        DrawRectangleRoundedLines(rect, 0.8f, 10, (Color){60, 60, 80, 255});
    }
    
    // Button text
    int textWidth = MeasureText(text, fontSize);
    Color textColor = isSelected ? WHITE : (Color){220, 220, 220, 255};
    DrawText(text, rect.x + rect.width/2 - textWidth/2, 
             rect.y + rect.height/2 - fontSize/2, fontSize, textColor);
}

int main() {
    const int screenWidth = 800;
    const int screenHeight = 600;
    
    InitWindow(screenWidth, screenHeight, "Brick Breaker");
    SetTargetFPS(60);
    
    if (!IsWindowReady()) {
        std::cerr << "Error: Failed to initialize game window!" << std::endl;
        return 1;
    }
    
    bool multiplayer = false;
    bool isHost = true;
    std::string remoteAddress = "127.0.0.1";
    
    int selectedMode = 0;
    bool modeSelected = false;
    
    std::cout << "Breakout Game Starting..." << std::endl;
    std::cout << "Press ESC to exit" << std::endl;
    std::cout << "Press C to continue from last save" << std::endl;
    
    InitStars();
    
    // Mode selection loop
    while (!WindowShouldClose() && !modeSelected) {
        BeginDrawing();
        
        // Draw dynamic background
        DrawStarfieldBackground();
        
        // Main title
        const char* title = "BRICK BREAKER";
        int titleSize = 60;
        int titleWidth = MeasureText(title, titleSize);
        
        // Title shadow
        DrawText(title, screenWidth/2 - titleWidth/2 + 2, 80, titleSize, (Color){0, 0, 0, 150});
        
        // Title
        DrawText(title, screenWidth/2 - titleWidth/2, 78, titleSize, (Color){255, 215, 0, 255});
        
        // Continue game prompt (if save exists)
        if (SaveManager::SaveExists()) {
            const char* continueText = "Press C to Continue from last save";
            int continueWidth = MeasureText(continueText, 20);
            DrawText(continueText, screenWidth/2 - continueWidth/2, 160, 20, Fade(GREEN, 0.7f + 0.3f * sin(GetTime() * 3)));
        }
        
        // Button area
        Rectangle singleBtn = {screenWidth/2 - 120, 210, 240, 60};
        Rectangle hostBtn = {screenWidth/2 - 120, 290, 240, 60};
        Rectangle clientBtn = {screenWidth/2 - 120, 370, 240, 60};
        
        // Draw styled buttons
        DrawStyledButton(singleBtn, "SINGLE PLAYER", 28, selectedMode == 0, (Color){50, 100, 200, 255});
        DrawStyledButton(hostBtn, "CREATE HOST", 28, selectedMode == 1, (Color){50, 150, 100, 255});
        DrawStyledButton(clientBtn, "JOIN GAME", 28, selectedMode == 2, (Color){200, 100, 50, 255});
        
        // Bottom operation tips
        const char* tips1 = "UP/DOWN: Select  |  ENTER: Confirm  |  ESC: Quit";
        const char* tips2 = "F5: Save Game  |  F9: Load Game (in-game)";
        int tips1Width = MeasureText(tips1, 18);
        int tips2Width = MeasureText(tips2, 16);
        DrawText(tips1, screenWidth/2 - tips1Width/2, 480, 18, (Color){200, 200, 255, 200});
        DrawText(tips2, screenWidth/2 - tips2Width/2, 510, 16, (Color){180, 180, 200, 180});
        
        // Mouse click detection
        if (CheckCollisionPointRec(GetMousePosition(), singleBtn) && IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
            multiplayer = false;
            modeSelected = true;
        }
        if (CheckCollisionPointRec(GetMousePosition(), hostBtn) && IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
            multiplayer = true;
            isHost = true;
            modeSelected = true;
        }
        if (CheckCollisionPointRec(GetMousePosition(), clientBtn) && IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
            multiplayer = true;
            isHost = false;
            
            char address[32] = "127.0.0.1";
            bool addressInput = true;
            while (addressInput && !WindowShouldClose()) {
                BeginDrawing();
                
                // Input box background
                DrawRectangle(0, 0, screenWidth, screenHeight, (Color){0, 0, 0, 200});
                
                const char* prompt = "Enter Host IP:";
                int promptWidth = MeasureText(prompt, 30);
                DrawText(prompt, screenWidth/2 - promptWidth/2, 200, 30, WHITE);
                
                // Input box
                Rectangle inputBox = {screenWidth/2 - 150, 250, 300, 50};
                DrawRectangleRounded(inputBox, 0.3f, 8, (Color){40, 40, 60, 255});
                DrawRectangleRoundedLines(inputBox, 0.3f, 8, (Color){100, 100, 150, 255});
                
                // Input text
                int textWidth = MeasureText(address, 25);
                DrawText(address, screenWidth/2 - textWidth/2, 262, 25, WHITE);
                
                // Blinking cursor
                if (((int)(GetTime() * 2) % 2) == 0) {
                    int cursorX = screenWidth/2 + textWidth/2 + 2;
                    DrawLine(cursorX, 262, cursorX, 287, WHITE);
                }
                
                const char* instruction = "ENTER: Confirm  |  ESC: Cancel";
                int instrWidth = MeasureText(instruction, 20);
                DrawText(instruction, screenWidth/2 - instrWidth/2, 320, 20, (Color){180, 180, 220, 255});
                
                EndDrawing();
                
                int key = GetCharPressed();
                int len = (int)strlen(address);
                if (key > 0 && len < 31) {
                    address[len] = (char)key;
                    address[len + 1] = '\0';
                }
                if (IsKeyPressed(KEY_BACKSPACE) && len > 0) {
                    address[len - 1] = '\0';
                }
                if (IsKeyPressed(KEY_ENTER)) {
                    addressInput = false;
                    remoteAddress = address;
                }
                if (IsKeyPressed(KEY_ESCAPE)) {
                    addressInput = false;
                    break;
                }
            }
            
            if (!WindowShouldClose()) {
                modeSelected = true;
            }
        }
        
        EndDrawing();
        
        // Keyboard navigation
        if (IsKeyPressed(KEY_UP)) selectedMode = (selectedMode - 1 + 3) % 3;
        if (IsKeyPressed(KEY_DOWN)) selectedMode = (selectedMode + 1) % 3;
        
        // Continue from save (C key)
        if (IsKeyPressed(KEY_C) && SaveManager::SaveExists()) {
            multiplayer = false;
            isHost = true;
            modeSelected = true;
            std::cout << "Continuing from last save..." << std::endl;
        }
        
        if (IsKeyPressed(KEY_ENTER)) {
            if (selectedMode == 0) {
                multiplayer = false;
                modeSelected = true;
            } else if (selectedMode == 1) {
                multiplayer = true;
                isHost = true;
                modeSelected = true;
            } else if (selectedMode == 2) {
                multiplayer = true;
                isHost = false;
                remoteAddress = "127.0.0.1";
                modeSelected = true;
            }
        }
        
        if (IsKeyPressed(KEY_ESCAPE)) {
            break;
        }
    }
    
    if (WindowShouldClose()) {
        CloseWindow();
        return 0;
    }
    
    GameManager* gameManager = nullptr;
    try {
        gameManager = new GameManager(screenWidth, screenHeight, multiplayer, isHost);
        std::cout << "Game initialized successfully!" << std::endl;
        std::cout << "Controls: LEFT/RIGHT arrows, SPACE to launch ball" << std::endl;
        std::cout << "P: Pause, R: Restart, F5: Save, F9: Load, ESC: Quit" << std::endl;
    } catch (const std::exception& e) {
        std::cerr << "Failed to initialize game: " << e.what() << std::endl;
        CloseWindow();
        return 1;
    }
    
    while (!WindowShouldClose()) {
        gameManager->Update();
        gameManager->Draw();
    }
    
    delete gameManager;
    CloseWindow();
    
    std::cout << "Game ended. Thanks for playing!" << std::endl;
    return 0;
}