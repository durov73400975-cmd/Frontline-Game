#pragma once

#include <string>

namespace lf::net {

// Заглушка мережевого модуля (Етап 7: MQTT over WebSocket / ENet)
struct NetStatus {
    bool connected = false;
    std::string brokerUrl;
    int pingMs = 0;
};

} // namespace lf::net
