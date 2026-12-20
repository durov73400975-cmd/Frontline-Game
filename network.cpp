#include "net/network.hpp"

namespace lf::net {

void NetworkClient::SetOffline() {
    status_.mode = NetMode::Offline;
    status_.connected = false;
    status_.pingMs = 0;
    status_.remotePlayers = 0;
}

void NetworkClient::StartHost(const std::string& roomCode) {
    status_.mode = NetMode::Host;
    status_.roomCode = roomCode;
    // Транспортний шар (libwebsockets / ENet) підключається тут без зміни ігрової логіки
    status_.connected = false;
    status_.pingMs = 0;
    status_.remotePlayers = 1;
}

void NetworkClient::ConnectToRoom(const std::string& roomCode) {
    status_.mode = NetMode::Client;
    status_.roomCode = roomCode;
    status_.connected = false;
    status_.pingMs = 0;
    status_.remotePlayers = 0;
}

void NetworkClient::Update(float dt, const PlayerStatePacket& /*localState*/) {
    if (status_.mode == NetMode::Offline) return;
    sendTimer_ += dt;
    if (sendTimer_ >= 0.05f) {
        sendTimer_ = 0.0f;
        // 20 Hz тік синхронізації (готове місце для відправки PlayerStatePacket)
    }
}

const char* NetworkClient::GetModeLabel() const {
    switch (status_.mode) {
        case NetMode::Offline: return "OFFLINE";
        case NetMode::Host:    return "HOST (READY)";
        case NetMode::Client:  return "CLIENT (READY)";
    }
    return "OFFLINE";
}

} // namespace lf::net
