#ifndef SAVE_DATA_H
#define SAVE_DATA_H

#include <nlohmann/json.hpp>
#include <string>

using json = nlohmann::json;

struct SaveData {
    int version = 1;
    int currentLevel = 1;
    int score = 0;
    int lives = 5;
    bool ballLaunched = false;
    
    // 转换为JSON
    json toJson() const {
        json j;
        j["version"] = version;
        j["currentLevel"] = currentLevel;
        j["score"] = score;
        j["lives"] = lives;
        j["ballLaunched"] = ballLaunched;
        return j;
    }
    
    // 从JSON解析
    bool fromJson(const json& j) {
        try {
            version = j.value("version", 0);
            if (version != 1) {
                return false;  // 版本不兼容
            }
            currentLevel = j.value("currentLevel", 1);
            score = j.value("score", 0);
            lives = j.value("lives", 5);
            ballLaunched = j.value("ballLaunched", false);
            return true;
        } catch (...) {
            return false;
        }
    }
};

class SaveManager {
public:
    static const std::string SAVE_FILE_PATH;
    
    // 保存游戏
    static bool Save(const SaveData& data);
    
    // 加载游戏
    static bool Load(SaveData& data);
    
    // 检查存档是否存在
    static bool SaveExists();
    
    // 删除存档
    static bool DeleteSave();
    
    // 获取错误信息
    static std::string GetLastError() { return lastError; }
    
private:
    static std::string lastError;
};

#endif