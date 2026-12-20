#pragma once

#include <cstdint>
#include <string>

namespace lf::net {

enum class NetMode {
    Offline,
    Host,
    Client
};

// Пакет стану гравця для майбутнього підключення ENet / WebSocket-MQTT
struct PlayerStatePacket {
    uint32_t playerId = 0;
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float yaw = 0.0f;
    float pitch = 0.0f;
    uint8_t team = 0;
    uint8_t stance = 0;
    uint8_t hp = 100;
};

struct NetStatus {
    NetMode mode = NetMode::Offline;
    bool connected = false;
    std::string brokerUrl = "wss://broker.emqx.io:8084/mqtt";
    std::string topicPrefix = "lf_front26/";
    std::string roomCode = "LF-01";
    int pingMs = 0;
    int remotePlayers = 0;
};

class NetworkClient {
public:
    void SetOffline();
    void StartHost(const std::string& roomCode);
    void ConnectToRoom(const std::string& roomCode);
    void Update(float dt, const PlayerStatePacket& localState);

    const NetStatus& GetStatus() const { return status_; }
    const char* GetModeLabel() const;

private:
    NetStatus status_{};
    float sendTimer_ = 0.0f;
};

} // namespace lf::net
