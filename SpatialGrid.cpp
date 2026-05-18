#include "SpatialGrid.h"
#include <cmath>
#include <algorithm>

SpatialGrid::SpatialGrid(float width, float height, int cellSz)
    : screenWidth(width), screenHeight(height), cellSize(cellSz) {
    
    // 计算网格行列数
    cols = (int)ceil(width / cellSize) + 1;
    rows = (int)ceil(height / cellSize) + 1;
    
    // 初始化网格
    grid.resize(rows * cols);
}

SpatialGrid::~SpatialGrid() {
    Clear();
}

void SpatialGrid::Clear() {
    // 清空每个网格的砖块列表
    for (auto& cell : grid) {
        cell.clear();
    }
}

void SpatialGrid::Build(const std::vector<Brick>& bricks) {
    Clear();
    
    int minCol, minRow, maxCol, maxRow;
    
    for (auto& brick : bricks) {
        if (!brick.IsActive()) continue;
        
        // 获取砖块覆盖的网格范围
        GetCellRange(brick.rect, minCol, minRow, maxCol, maxRow);
        
        // 将砖块添加到所有覆盖的网格中
        for (int row = minRow; row <= maxRow; row++) {
            for (int col = minCol; col <= maxCol; col++) {
                if (IsValidCell(col, row)) {
                    grid[GetIndex(col, row)].push_back(const_cast<Brick*>(&brick));
                }
            }
        }
    }
}

void SpatialGrid::GetCellRange(const Rectangle& rect, int& minCol, int& minRow, int& maxCol, int& maxRow) {
    minCol = (int)(rect.x / cellSize);
    minRow = (int)(rect.y / cellSize);
    maxCol = (int)((rect.x + rect.width) / cellSize);
    maxRow = (int)((rect.y + rect.height) / cellSize);
}

void SpatialGrid::GetCellRangeCircle(const Vector2& center, float radius, 
                                      int& minCol, int& minRow, int& maxCol, int& maxRow) {
    minCol = (int)((center.x - radius) / cellSize);
    minRow = (int)((center.y - radius) / cellSize);
    maxCol = (int)((center.x + radius) / cellSize);
    maxRow = (int)((center.y + radius) / cellSize);
}

std::vector<Brick*> SpatialGrid::QueryCircle(const Vector2& center, float radius) {
    std::vector<Brick*> result;
    std::unordered_set<Brick*> added;  // 防止同一个砖块被添加多次
    
    int minCol, minRow, maxCol, maxRow;
    GetCellRangeCircle(center, radius, minCol, minRow, maxCol, maxRow);
    
    // 限制范围
    minCol = std::max(0, minCol);
    minRow = std::max(0, minRow);
    maxCol = std::min(cols - 1, maxCol);
    maxRow = std::min(rows - 1, maxRow);
    
    // 遍历周围网格
    for (int row = minRow; row <= maxRow; row++) {
        for (int col = minCol; col <= maxCol; col++) {
            for (Brick* brick : grid[GetIndex(col, row)]) {
                if (added.find(brick) == added.end()) {
                    added.insert(brick);
                    result.push_back(brick);
                }
            }
        }
    }
    
    return result;
}

void SpatialGrid::DebugDraw() {
    // 绘制网格线（调试用）
    for (int col = 0; col <= cols; col++) {
        float x = col * cellSize;
        DrawLineV({x, 0}, {x, screenHeight}, Fade(RED, 0.3f));
    }
    for (int row = 0; row <= rows; row++) {
        float y = row * cellSize;
        DrawLineV({0, y}, {screenWidth, y}, Fade(RED, 0.3f));
    }
    
    // 在每个格子中心显示砖块数量
    for (int row = 0; row < rows; row++) {
        for (int col = 0; col < cols; col++) {
            int count = grid[GetIndex(col, row)].size();
            if (count > 0) {
                Vector2 center = {col * cellSize + cellSize/2, row * cellSize + cellSize/2};
                DrawText(TextFormat("%d", count), center.x - 8, center.y - 6, 14, Fade(YELLOW, 0.5f));
            }
        }
    }
}