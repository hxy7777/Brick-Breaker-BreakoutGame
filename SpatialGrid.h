#ifndef SPATIAL_GRID_H
#define SPATIAL_GRID_H

#include "raylib.h"
#include "Brick.h"
#include <vector>
#include <unordered_set>

/**
 * 空间网格划分系统
 * 将屏幕划分为网格，只查询球周围的网格，大幅减少碰撞检测次数
 */
class SpatialGrid {
public:
    SpatialGrid(float screenWidth, float screenHeight, int cellSize = 80);
    ~SpatialGrid();
    
    // 清空网格（每帧开始时调用）
    void Clear();
    
    // 将所有砖块插入网格
    void Build(const std::vector<Brick>& bricks);
    
    // 查询圆形区域内的砖块（返回去重后的砖块指针列表）
    std::vector<Brick*> QueryCircle(const Vector2& center, float radius);
    
    // 调试绘制网格线
    void DebugDraw();
    
private:
    int cellSize;           // 网格单元大小（像素）
    int cols;               // 列数
    int rows;               // 行数
    float screenWidth;
    float screenHeight;
    
    // 网格：每个格子存储砖块指针
    // 使用 vector 而非 unordered_set 提升缓存友好性
    std::vector<std::vector<Brick*>> grid;
    
    // 获取砖块所在的网格坐标
    void GetCellRange(const Rectangle& rect, int& minCol, int& minRow, int& maxCol, int& maxRow);
    void GetCellRangeCircle(const Vector2& center, float radius, int& minCol, int& minRow, int& maxCol, int& maxRow);
    
    // 将网格坐标转换为索引
    int GetIndex(int col, int row) const { return row * cols + col; }
    
    // 边界检查
    bool IsValidCell(int col, int row) const {
        return col >= 0 && col < cols && row >= 0 && row < rows;
    }
};

#endif