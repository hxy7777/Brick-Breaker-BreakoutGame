#ifndef NETWORK_MANAGER_H
#define NETWORK_MANAGER_H

#include <ctime>
#include <cstring>
#include <cstdlib>
#include <enet/enet.h>
#include <string>
#include <thread>
#include <mutex>
#include <atomic>
#include <vector>
#include "ThreadSafeQueue.h"

enum NetworkMessageType {
    MSG_CONNECT = 0,
    MSG_DISCONNECT,
    MSG_PADDLE_POSITION,
    MSG_BALL_STATE,
    MSG_GAME_STATE,
    MSG_INPUT
};

#pragma pack(push, 1)
struct NetworkMessage {
    uint8_t type;
    uint32_t timestamp;
    union {
        struct {
            float x, y;
            float vx, vy;
        } paddle;
        
        struct {
            float x, y;
            float vx, vy;
            float radius;
        } ball;
        
        struct {
            uint32_t score;
            uint8_t lives;
            uint8_t level;
        } game;
        
        struct {
            bool left;
            bool right;
            bool space;
        } input;
    } data;
};
#pragma pack(pop)

struct InterpolatedData {
    float x, y, vx, vy;
    uint32_t timestamp;
};

class NetworkManager {
public:
    enum Role { HOST, CLIENT };
    
    NetworkManager();
    ~NetworkManager();
    
    bool Initialize(Role role, const std::string& hostAddress = "127.0.0.1", int port = 12345);
    void Shutdown();
    void Update(float deltaTime);
    
    // 发送数据
    void SendPaddlePosition(float x, float y);
    void SendBallState(float x, float y, float vx, float vy, float radius);
    void SendGameState(int score, int lives, int level);
    void SendInput(bool left, bool right, bool space);
    
    // 线程安全的获取数据（使用互斥锁）
    float GetRemotePaddleX() const;
    float GetRemotePaddleY() const;
    
    // 预测位置（使用互斥锁保护的history）
    float GetPredictedBallX(float interpolationFactor = 0.2f) const;
    float GetPredictedBallY(float interpolationFactor = 0.2f) const;
    
    bool IsConnected() const { return connected.load(); }
    Role GetRole() const { return networkRole; }
    
private:
    ENetHost* client = nullptr;
    ENetPeer* peer = nullptr;
    
    // 使用线程安全队列
    ThreadSafeQueue<NetworkMessage> messageQueue;
    
    // 受互斥锁保护的数据
    mutable std::mutex paddleMutex;
    mutable std::mutex ballMutex;
    
    float remotePaddleX = 0;
    float remotePaddleY = 0;
    std::vector<InterpolatedData> ballHistory;
    
    std::atomic<bool> connected{false};
    std::atomic<bool> running{false};
    Role networkRole = HOST;
    
    std::thread networkThread;
    
    void NetworkThreadFunc();
    void ProcessNetworkMessage(const NetworkMessage& msg);
    void SendMessage(const NetworkMessage& msg);
    void AddToHistory(const InterpolatedData& data);
    void CleanOldHistory();
    double GetCurrentTime() const;
    
    static const int HISTORY_SIZE = 10;
};

#endif // NETWORK_MANAGER_H