#include "SaveData.h"
#include <fstream>
#include <iostream>
#include <sstream>

const std::string SaveManager::SAVE_FILE_PATH = "save.json";
std::string SaveManager::lastError = "";

bool SaveManager::Save(const SaveData& data) {
    try {
        json j = data.toJson();
        std::ofstream file(SAVE_FILE_PATH);
        if (!file.is_open()) {
            lastError = "Cannot open save file for writing";
            return false;
        }
        
        file << j.dump(4);  // 格式化输出，缩进4空格
        file.close();
        
        std::cout << "Game saved successfully!" << std::endl;
        return true;
        
    } catch (const std::exception& e) {
        lastError = std::string("Save error: ") + e.what();
        std::cerr << lastError << std::endl;
        return false;
    }
}

bool SaveManager::Load(SaveData& data) {
    if (!SaveExists()) {
        lastError = "No save file exists";
        return false;
    }
    
    try {
        std::ifstream file(SAVE_FILE_PATH);
        if (!file.is_open()) {
            lastError = "Cannot open save file for reading";
            return false;
        }
        
        std::stringstream buffer;
        buffer << file.rdbuf();
        std::string content = buffer.str();
        file.close();
        
        json j = json::parse(content);
        
        if (!data.fromJson(j)) {
            lastError = "Failed to parse save data (version mismatch?)";
            return false;
        }
        
        std::cout << "Game loaded successfully! Level " << data.currentLevel 
                  << ", Score " << data.score << std::endl;
        return true;
        
    } catch (const json::parse_error& e) {
        lastError = std::string("JSON parse error: ") + e.what();
        std::cerr << lastError << std::endl;
        return false;
    } catch (const std::exception& e) {
        lastError = std::string("Load error: ") + e.what();
        std::cerr << lastError << std::endl;
        return false;
    }
}

bool SaveManager::SaveExists() {
    std::ifstream file(SAVE_FILE_PATH);
    return file.good();
}

bool SaveManager::DeleteSave() {
    if (std::remove(SAVE_FILE_PATH.c_str()) != 0) {
        lastError = "Cannot delete save file";
        return false;
    }
    return true;
}