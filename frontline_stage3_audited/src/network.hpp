#pragma once

#include <cstdint>
#include <deque>
#include <string>
#include <unordered_map>
#include <vector>

namespace lf::net {

enum class NetMode {
    Offline,
    Host,
    Client
};

// Пакети синхронізації руйнувань, техніки, ботів та дронів для ENet / WebSocket-MQTT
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

struct BotSyncPacket {
    uint32_t seq = 0;
    uint16_t botId = 0;
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float vx = 0.0f;
    float vz = 0.0f;
    float yaw = 0.0f;
    uint8_t team = 0;
    uint8_t state = 0;
    uint8_t hp = 100;
    uint8_t alive = 1;
    uint8_t gearPreset = 0;
    uint8_t animState = 0;
    uint8_t animPhase = 0;
    uint8_t weaponCat = 0;
};

struct PlayerStatePacket {
    uint32_t seq = 0;
    uint32_t playerId = 0;
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float vx = 0.0f;
    float vz = 0.0f;
    float yaw = 0.0f;
    float pitch = 0.0f;
    uint8_t team = 0;
    uint8_t stance = 0;
    uint8_t hp = 100;
    uint8_t gearPreset = 0;    // 0..5 loadout kit visible to other players
    uint8_t animState = 0;     // lf::character::AnimState
    uint8_t animPhase = 0;     // 0..255 quantized locomotion phase
    uint8_t weaponCat = 0;     // 0=AR..6=Heavy
    uint8_t flags = 0;         // bit0=aiming, bit1=sprinting, bit2=reloading, bit3=interacting, bit4=inVehicle, bit5=dead
};

struct RemoteSnapshot {
    double timestamp = 0.0;
    PlayerStatePacket state{};
};

struct NetStatus {
    NetMode mode = NetMode::Offline;
    bool connected = false;
    bool lowLatencyMode = true;
    std::string brokerUrl = "wss://broker.emqx.io:8084/mqtt";
    std::string topicPrefix = "lf_front26/";
    std::string roomCode = "LF-01";
    int tickRateHz = 60;
    int pingMs = 0;
    int jitterMs = 0;
    int remotePlayers = 0;
    uint32_t packetsSent = 0;
};

class NetworkClient {
public:
    void SetOffline();
    void StartHost(const std::string& roomCode);
    void ConnectToRoom(const std::string& roomCode);
    void SetLowLatencyMode(bool enabled);

    void Update(float dt, const PlayerStatePacket& localState);
    void PushRemoteSnapshot(const PlayerStatePacket& state, double nowSec);
    bool SampleInterpolatedPlayer(uint32_t playerId, double renderTimeSec, PlayerStatePacket& out) const;
    std::vector<uint32_t> GetRemotePlayerIds() const;
    double GetSimTime() const { return simTime_; }
    void QueueBotSnapshot(const BotSyncPacket& pkt);

    const NetStatus& GetStatus() const { return status_; }
    const char* GetModeLabel() const;

private:
    NetStatus status_{};
    float sendTimer_ = 0.0f;
    double simTime_ = 0.0;
    uint32_t localSeq_ = 0;
    std::deque<PlayerStatePacket> pendingInputs_;
    std::deque<BotSyncPacket> botQueue_;
    std::unordered_map<uint32_t, std::deque<RemoteSnapshot>> remoteHistory_;
};

} // namespace lf::net
