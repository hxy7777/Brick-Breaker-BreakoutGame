#include "NetworkManager.h"
#include <iostream>
#include <chrono>
#include <algorithm>

NetworkManager::NetworkManager() {
    networkRole = HOST;
    connected = false;
    running = false;
}

NetworkManager::~NetworkManager() {
    Shutdown();
}

bool NetworkManager::Initialize(Role role, const std::string& hostAddress, int port) {
    networkRole = role;
    
    if (enet_initialize() != 0) {
        std::cerr << "ENet initialization failed!" << std::endl;
        return false;
    }
    
    ENetAddress address;
    address.host = ENET_HOST_ANY;
    address.port = port;
    
    if (role == HOST) {
        client = enet_host_create(&address, 32, 2, 0, 0);
        if (!client) {
            std::cerr << "Failed to create host!" << std::endl;
            enet_deinitialize();
            return false;
        }
        std::cout << "Host created successfully. Listening on port: " << port << std::endl;
        connected = true;  // Host立即标记为已连接
    } else {
        client = enet_host_create(nullptr, 1, 2, 0, 0);
        if (!client) {
            std::cerr << "Failed to create client!" << std::endl;
            enet_deinitialize();
            return false;
        }
        
        enet_address_set_host(&address, hostAddress.c_str());
        address.port = port;
        
        peer = enet_host_connect(client, &address, 2, 0);
        if (!peer) {
            std::cerr << "Failed to create connection!" << std::endl;
            enet_host_destroy(client);
            enet_deinitialize();
            return false;
        }
        
        std::cout << "Attempting to connect to host: " << hostAddress << ":" << port << std::endl;
    }
    
    running = true;
    networkThread = std::thread(&NetworkManager::NetworkThreadFunc, this);
    return true;
}

void NetworkManager::Shutdown() {
    running = false;
    
    if (networkThread.joinable()) {
        networkThread.join();
    }
    
    if (client) {
        enet_host_destroy(client);
        client = nullptr;
    }
    
    enet_deinitialize();
    std::cout << "Network manager shutdown" << std::endl;
}

void NetworkManager::Update(float deltaTime) {
    CleanOldHistory();
    
    // 处理消息队列 - 使用线程安全的try_pop
    NetworkMessage msg;
    while (messageQueue.try_pop(msg)) {
        ProcessNetworkMessage(msg);
    }
}

void NetworkManager::NetworkThreadFunc() {
    while (running) {
        ENetEvent event;
        int result = enet_host_service(client, &event, 10);
        
        if (result > 0) {
            switch (event.type) {
                case ENET_EVENT_TYPE_CONNECT: {
                    connected = true;
                    std::cout << "Network connection established!" << std::endl;
                    
                    NetworkMessage connectMsg;
                    connectMsg.type = MSG_CONNECT;
                    connectMsg.timestamp = static_cast<uint32_t>(GetCurrentTime());
                    SendMessage(connectMsg);
                    break;
                }
                    
                case ENET_EVENT_TYPE_RECEIVE: {
                    if (event.packet->dataLength >= sizeof(NetworkMessage)) {
                        NetworkMessage msg;
                        memcpy(&msg, event.packet->data, sizeof(NetworkMessage));
                        messageQueue.push(msg);  // 线程安全地推入队列
                    }
                    enet_packet_destroy(event.packet);
                    break;
                }
                    
                case ENET_EVENT_TYPE_DISCONNECT: {
                    connected = false;
                    std::cout << "Connection disconnected!" << std::endl;
                    break;
                }
            }
        }
    }
}

void NetworkManager::ProcessNetworkMessage(const NetworkMessage& msg) {
    switch (msg.type) {
        case MSG_PADDLE_POSITION: {
            std::lock_guard<std::mutex> lock(paddleMutex);
            remotePaddleX = msg.data.paddle.x;
            remotePaddleY = msg.data.paddle.y;
            break;
        }
            
        case MSG_BALL_STATE: {
            std::lock_guard<std::mutex> lock(ballMutex);
            InterpolatedData data;
            data.x = msg.data.ball.x;
            data.y = msg.data.ball.y;
            data.vx = msg.data.ball.vx;
            data.vy = msg.data.ball.vy;
            data.timestamp = msg.timestamp;
            
            ballHistory.push_back(data);
            
            if (ballHistory.size() > HISTORY_SIZE) {
                ballHistory.erase(ballHistory.begin());
            }
            break;
        }
            
        case MSG_GAME_STATE:
        case MSG_INPUT:
            // 可以添加更多处理逻辑
            break;
        
        default:
            break;
    }
}

void NetworkManager::SendPaddlePosition(float x, float y) {
    if (!connected) return;
    
    NetworkMessage msg;
    msg.type = MSG_PADDLE_POSITION;
    msg.timestamp = static_cast<uint32_t>(GetCurrentTime());
    msg.data.paddle.x = x;
    msg.data.paddle.y = y;
    msg.data.paddle.vx = 0;
    msg.data.paddle.vy = 0;
    
    SendMessage(msg);
}

void NetworkManager::SendBallState(float x, float y, float vx, float vy, float radius) {
    if (!connected) return;
    
    NetworkMessage msg;
    msg.type = MSG_BALL_STATE;
    msg.timestamp = static_cast<uint32_t>(GetCurrentTime());
    msg.data.ball.x = x;
    msg.data.ball.y = y;
    msg.data.ball.vx = vx;
    msg.data.ball.vy = vy;
    msg.data.ball.radius = radius;
    
    SendMessage(msg);
}

void NetworkManager::SendGameState(int score, int lives, int level) {
    if (!connected) return;
    
    NetworkMessage msg;
    msg.type = MSG_GAME_STATE;
    msg.timestamp = static_cast<uint32_t>(GetCurrentTime());
    msg.data.game.score = static_cast<uint32_t>(score);
    msg.data.game.lives = static_cast<uint8_t>(lives);
    msg.data.game.level = static_cast<uint8_t>(level);
    
    SendMessage(msg);
}

void NetworkManager::SendInput(bool left, bool right, bool space) {
    if (!connected) return;
    
    NetworkMessage msg;
    msg.type = MSG_INPUT;
    msg.timestamp = static_cast<uint32_t>(GetCurrentTime());
    msg.data.input.left = left;
    msg.data.input.right = right;
    msg.data.input.space = space;
    
    SendMessage(msg);
}

void NetworkManager::SendMessage(const NetworkMessage& msg) {
    if (!connected && networkRole == CLIENT) return;
    
    ENetPacket* packet = enet_packet_create(&msg, sizeof(NetworkMessage), ENET_PACKET_FLAG_RELIABLE);
    
   if (networkRole == HOST && client) {
    for (int i = 0; i < client->peerCount; i++) {
        if (client->peers[i].state == ENET_PEER_STATE_CONNECTED) {
            enet_peer_send(&client->peers[i], 0, packet);
        }
    }
} else if (peer && peer->state == ENET_PEER_STATE_CONNECTED) {
    enet_peer_send(peer, 0, packet);
} else {
    enet_packet_destroy(packet); 
    return;
}
    
    enet_host_flush(client);
}

float NetworkManager::GetRemotePaddleX() const {
    std::lock_guard<std::mutex> lock(paddleMutex);
    return remotePaddleX;
}

float NetworkManager::GetRemotePaddleY() const {
    std::lock_guard<std::mutex> lock(paddleMutex);
    return remotePaddleY;
}

float NetworkManager::GetPredictedBallX(float interpolationFactor) const {
    std::lock_guard<std::mutex> lock(ballMutex);
    if (ballHistory.empty()) return 0;
    
    const InterpolatedData& latest = ballHistory.back();
    uint32_t currentTime = static_cast<uint32_t>(GetCurrentTime());
    uint32_t timeDiff = currentTime - latest.timestamp;
    
    float predictedX = latest.x + latest.vx * (timeDiff * interpolationFactor / 1000.0f);
    return predictedX;
}

float NetworkManager::GetPredictedBallY(float interpolationFactor) const {
    std::lock_guard<std::mutex> lock(ballMutex);
    if (ballHistory.empty()) return 0;
    
    const InterpolatedData& latest = ballHistory.back();
    uint32_t currentTime = static_cast<uint32_t>(GetCurrentTime());
    uint32_t timeDiff = currentTime - latest.timestamp;
    
    float predictedY = latest.y + latest.vy * (timeDiff * interpolationFactor / 1000.0f);
    return predictedY;
}

void NetworkManager::AddToHistory(const InterpolatedData& data) {
    std::lock_guard<std::mutex> lock(ballMutex);
    ballHistory.push_back(data);
    if (ballHistory.size() > HISTORY_SIZE) {
        ballHistory.erase(ballHistory.begin());
    }
}

void NetworkManager::CleanOldHistory() {
    uint32_t currentTime = static_cast<uint32_t>(GetCurrentTime());
    
    std::lock_guard<std::mutex> lock(ballMutex);
    auto it = std::remove_if(ballHistory.begin(), ballHistory.end(),
        [currentTime](const InterpolatedData& data) {
            return (currentTime - data.timestamp) > 500;
        });
    
    if (it != ballHistory.end()) {
        ballHistory.erase(it, ballHistory.end());
    }
}

double NetworkManager::GetCurrentTime() const {
    auto now = std::chrono::steady_clock::now();
    return std::chrono::duration<double, std::milli>(now.time_since_epoch()).count();
}