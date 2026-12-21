#pragma once

#include <string>
#include <vector>

#include "bots.hpp"

namespace lf::ui {

enum class ServerInfraState {
    OfflineLocalOnly,   // Виділений сервер не підключено (локальний режим / боти)
    Connecting,         // Зарезервовано під майбутнє підключення
    Connected           // Зарезервовано під майбутнє підключення
};

struct LobbyParticipant {
    std::string name;
    int level = 1;
    int team = 0;       // 0=Альфа (Союзники), 1=Браво (Суперник)
    bool isHost = false;
    bool isBot = false;
    bool ready = true;
    int avatarId = 0;
};

struct LobbyRoom {
    std::string code;
    std::string name;
    std::string regionId = "kharkiv";
    lf::gameplay::GameMode mode = lf::gameplay::GameMode::Skirmish8;
    int maxPlayers = 16;
    int currentPlayers = 1;
    int timeLimitMin = 15;
    int scoreLimit = 100;
    int difficulty = 1;     // 0=Новобранець, 1=Боєць, 2=Ветеран
    int timeOfDay = 1;      // 0=Світанок, 1=День, 2=Захід, 3=Ніч
    int weather = 0;        // 0=Ясно, 1=Хмарно, 2=Туман, 3=Дощ, 4=Сніг
    bool isLocalOnly = true;
    bool requiresServer = false;
    std::string hostName;
};

struct MatchSettings {
    std::string regionId = "kharkiv";
    lf::gameplay::GameMode mode = lf::gameplay::GameMode::Skirmish8;
    int botCount = 15;      // 0..24
    int timeLimitMin = 15;  // 5, 10, 15, 20, 30
    int scoreLimit = 100;   // 25, 50, 100, 150, 200
    int difficulty = 1;     // 0=Новобранець, 1=Боєць, 2=Ветеран
    int timeOfDay = 1;      // 0..3
    int weather = 0;        // 0..4
    bool allowVehicles = true;
    bool friendlyFire = false;
};

class LobbySystem {
public:
    LobbySystem();

    void SyncHostPlayer(const std::string& callsign, int level, int avatarId);
    void RebuildParticipants();

    // Local room management (honest offline/LAN-ready room model)
    std::string CreateLocalRoom(const std::string& hostName, const std::string& roomName);
    bool JoinRoomByCode(const std::string& code, const std::string& playerName);
    void LeaveRoom();
    bool HasActiveRoom() const { return activeRoomIdx_ >= 0 && activeRoomIdx_ < static_cast<int>(rooms_.size()); }
    const LobbyRoom* GetActiveRoom() const;
    const std::vector<LobbyRoom>& GetRooms() const { return rooms_; }
    const std::vector<LobbyParticipant>& GetParticipants() const { return participants_; }

    // Match settings
    MatchSettings& Settings() { return settings_; }
    const MatchSettings& Settings() const { return settings_; }
    void CycleMode();
    void CycleBotCount();
    void CycleTimeLimit();
    void CycleScoreLimit();
    void CycleDifficulty();
    void CycleTimeOfDay();
    void CycleWeather();
    void ToggleHostReady();

    // Friend invite (explicitly reports server requirement when offline)
    std::string QueueFriendInvite(const std::string& friendName);
    const std::string& GetLastNotice() const { return lastNotice_; }
    void SetNotice(const std::string& msg) { lastNotice_ = msg; }
    ServerInfraState GetServerState() const { return serverState_; }
    const char* GetServerStatusLabel() const;

    static const char* GetModeLabel(lf::gameplay::GameMode m);
    static const char* GetRegionLabel(const std::string& id);
    static const char* GetDifficultyLabel(int d);
    static const char* GetTimeOfDayLabel(int t);
    static const char* GetWeatherLabel(int w);

private:
    std::string GenerateRoomCode();

    ServerInfraState serverState_ = ServerInfraState::OfflineLocalOnly;
    MatchSettings settings_{};
    std::vector<LobbyRoom> rooms_;
    int activeRoomIdx_ = -1;
    std::vector<LobbyParticipant> participants_;
    std::string hostName_ = "Operator";
    int hostLevel_ = 1;
    int hostAvatar_ = 0;
    bool hostReady_ = true;
    int roomSeq_ = 1042;
    std::string lastNotice_ = "Локальне лобі активне. Мережевий режим очікує підключення сервера.";
};

} // namespace lf::ui
