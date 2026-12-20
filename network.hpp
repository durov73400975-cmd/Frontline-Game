#pragma once

#include <cstdint>
#include <string>

namespace lf::net {

enum class NetMode {
    Offline,
    Host,
    Client
};

// Пакети синхронізації руйнувань, техніки та дронів для ENet / WebSocket-MQTT
struct DamageSyncPacket {
    uint32_t boxIndex = 0;
    float hp = 0.0f;
};

struct CraterSyncPacket {
    float x = 0.0f, y = 0.0f, z = 0.0f, radius = 3.0f;
};

struct VehicleSyncPacket {
    uint8_t vehicleIndex = 0;
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float yaw = 0.0f;
    float bodyPitch = 0.0f;
    float bodyRoll = 0.0f;
    float speed = 0.0f;
    float steerAngle = 0.0f;
    float hp = 100.0f;
    uint8_t seatMask = 0;      // bitmask зайнятих місць
    uint8_t flags = 0;         // bit0=lights, bit1=brake, bit2=sigL, bit3=sigR, bit4=destroyed
};

struct DroneSyncPacket {
    uint32_t ownerId = 0;
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float yaw = 0.0f;
    float pitch = 0.0f;
    float roll = 0.0f;
    uint8_t battery = 100;
    uint8_t rssi = 100;
    uint8_t camMode = 0;
    uint8_t active = 0;
};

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
