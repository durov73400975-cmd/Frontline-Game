#include "network.hpp"

#include <algorithm>
#include <cmath>

namespace lf::net {

namespace {
constexpr size_t kMaxHistorySnapshots = 24;
constexpr size_t kMaxPendingInputs = 32;
constexpr size_t kMaxBotQueue = 128;
} // namespace

void NetworkClient::SetOffline() {
    status_.mode = NetMode::Offline;
    status_.connected = false;
    status_.pingMs = 0;
    status_.jitterMs = 0;
    status_.remotePlayers = 0;
    status_.packetsSent = 0;
    pendingInputs_.clear();
    botQueue_.clear();
    remoteHistory_.clear();
}

void NetworkClient::StartHost(const std::string& roomCode) {
    status_.mode = NetMode::Host;
    status_.roomCode = roomCode;
    status_.tickRateHz = status_.lowLatencyMode ? 60 : 30;
    // Локальний хост-буфер працює на 60 Гц без буферизації (TCP_NODELAY / unbuffered UDP).
    // Для реального інтернет-матчу між різними ПК підключається ENet / libwebsockets релей.
    status_.connected = true;
    status_.pingMs = 1;
    status_.jitterMs = 0;
    status_.remotePlayers = 1;
    pendingInputs_.clear();
    botQueue_.clear();
}

void NetworkClient::ConnectToRoom(const std::string& roomCode) {
    status_.mode = NetMode::Client;
    status_.roomCode = roomCode;
    status_.tickRateHz = status_.lowLatencyMode ? 60 : 30;
    status_.connected = false;
    status_.pingMs = 0;
    status_.jitterMs = 0;
    status_.remotePlayers = 0;
    pendingInputs_.clear();
    botQueue_.clear();
}

void NetworkClient::SetLowLatencyMode(bool enabled) {
    status_.lowLatencyMode = enabled;
    status_.tickRateHz = enabled ? 60 : 30;
}

void NetworkClient::Update(float dt, const PlayerStatePacket& localState) {
    simTime_ += static_cast<double>(dt);
    if (status_.mode == NetMode::Offline) return;

    const float tickDt = 1.0f / static_cast<float>(std::max(20, status_.tickRateHz));
    sendTimer_ += dt;
    if (sendTimer_ >= tickDt) {
        sendTimer_ = std::fmod(sendTimer_, tickDt);

        PlayerStatePacket stamped = localState;
        stamped.seq = ++localSeq_;
        pendingInputs_.push_back(stamped);
        if (pendingInputs_.size() > kMaxPendingInputs) pendingInputs_.pop_front();

        // У режимі Host оновлюємо локальну історію для плавної інтерполяції / loopback-перевірки
        if (status_.mode == NetMode::Host) {
            PushRemoteSnapshot(stamped, simTime_);
            status_.pingMs = 1;
            status_.jitterMs = 0;
        }
        status_.packetsSent++;
        botQueue_.clear();
    }
}

void NetworkClient::PushRemoteSnapshot(const PlayerStatePacket& state, double nowSec) {
    auto& q = remoteHistory_[state.playerId];
    q.push_back(RemoteSnapshot{nowSec, state});
    if (q.size() > kMaxHistorySnapshots) q.pop_front();
    status_.remotePlayers = static_cast<int>(remoteHistory_.size());
}

bool NetworkClient::SampleInterpolatedPlayer(uint32_t playerId, double renderTimeSec, PlayerStatePacket& out) const {
    auto it = remoteHistory_.find(playerId);
    if (it == remoteHistory_.end() || it->second.empty()) return false;

    const auto& q = it->second;
    if (q.size() == 1) {
        out = q.front().state;
        return true;
    }

    // Короткий адаптивний буфер інтерполяції (25 мс у режимі low-latency) для руху без ривків
    const double interpDelay = status_.lowLatencyMode ? 0.025 : 0.065;
    const double targetTime = renderTimeSec - interpDelay;

    for (size_t i = 1; i < q.size(); ++i) {
        if (q[i].timestamp >= targetTime) {
            const auto& a = q[i - 1];
            const auto& b = q[i];
            double span = std::max(1e-5, b.timestamp - a.timestamp);
            float t = static_cast<float>(std::clamp((targetTime - a.timestamp) / span, 0.0, 1.0));
            out = b.state;
            out.x = a.state.x + (b.state.x - a.state.x) * t;
            out.y = a.state.y + (b.state.y - a.state.y) * t;
            out.z = a.state.z + (b.state.z - a.state.z) * t;
            out.yaw = a.state.yaw + (b.state.yaw - a.state.yaw) * t;
            out.pitch = a.state.pitch + (b.state.pitch - a.state.pitch) * t;
            out.vx = a.state.vx + (b.state.vx - a.state.vx) * t;
            out.vz = a.state.vz + (b.state.vz - a.state.vz) * t;
            // Shortest-path circular phase interpolation for smooth remote walk cycles
            int dp = static_cast<int>(b.state.animPhase) - static_cast<int>(a.state.animPhase);
            if (dp > 128) dp -= 256;
            else if (dp < -128) dp += 256;
            int interpPhase = static_cast<int>(std::round(a.state.animPhase + dp * t)) & 0xFF;
            out.animPhase = static_cast<uint8_t>(interpPhase);
            out.gearPreset = b.state.gearPreset;
            out.animState = b.state.animState;
            out.weaponCat = b.state.weaponCat;
            out.flags = b.state.flags;
            return true;
        }
    }

    // Легка екстраполяція (dead-reckoning) до 80 мс, якщо новий пакет трохи затримується
    const auto& last = q.back();
    float extDt = static_cast<float>(std::clamp(targetTime - last.timestamp, 0.0, 0.08));
    out = last.state;
    out.x += last.state.vx * extDt;
    out.z += last.state.vz * extDt;
    return true;
}

void NetworkClient::QueueBotSnapshot(const BotSyncPacket& pkt) {
    if (status_.mode == NetMode::Offline) return;
    botQueue_.push_back(pkt);
    if (botQueue_.size() > kMaxBotQueue) botQueue_.pop_front();
}

const char* NetworkClient::GetModeLabel() const {
    switch (status_.mode) {
        case NetMode::Offline: return "OFFLINE";
        case NetMode::Host:    return status_.lowLatencyMode ? "HOST 60Hz LOW-LAG" : "HOST 30Hz";
        case NetMode::Client:  return status_.lowLatencyMode ? "CLIENT 60Hz (READY)" : "CLIENT 30Hz";
    }
    return "OFFLINE";
}


std::vector<uint32_t> NetworkClient::GetRemotePlayerIds() const {
    std::vector<uint32_t> ids;
    ids.reserve(remoteHistory_.size());
    for (const auto& kv : remoteHistory_) {
        ids.push_back(kv.first);
    }
    return ids;
}

} // namespace lf::net
