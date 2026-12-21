#include "lobby.hpp"

#include <algorithm>
#include <array>
#include <cstdio>

namespace lf::ui {

LobbySystem::LobbySystem() {
    // Prepare one local skirmish room ready for instant launch;
    // do NOT populate fake online players or pretend a live server exists.
    LobbyRoom localDefault;
    localDefault.code = "FL-LOC1";
    localDefault.name = "Локальна операція (з ботами)";
    localDefault.regionId = "kharkiv";
    localDefault.mode = lf::gameplay::GameMode::Skirmish8;
    localDefault.maxPlayers = 16;
    localDefault.currentPlayers = 1;
    localDefault.timeLimitMin = 15;
    localDefault.scoreLimit = 100;
    localDefault.difficulty = 1;
    localDefault.isLocalOnly = true;
    localDefault.requiresServer = false;
    localDefault.hostName = hostName_;
    rooms_.push_back(localDefault);
    activeRoomIdx_ = 0;
    RebuildParticipants();
}

void LobbySystem::SyncHostPlayer(const std::string& callsign, int level, int avatarId) {
    hostName_ = callsign.empty() ? "Operator" : callsign;
    hostLevel_ = std::max(1, level);
    hostAvatar_ = std::clamp(avatarId, 0, 5);
    if (HasActiveRoom()) {
        rooms_[activeRoomIdx_].hostName = hostName_;
    }
    RebuildParticipants();
}

void LobbySystem::RebuildParticipants() {
    participants_.clear();

    LobbyParticipant me;
    me.name = hostName_;
    me.level = hostLevel_;
    me.team = 0;
    me.isHost = true;
    me.isBot = false;
    me.ready = hostReady_;
    me.avatarId = hostAvatar_;
    participants_.push_back(me);

    if (settings_.mode == lf::gameplay::GameMode::Train) {
        if (HasActiveRoom()) {
            rooms_[activeRoomIdx_].currentPlayers = 1;
            rooms_[activeRoomIdx_].maxPlayers = 1;
        }
        return;
    }

    int botCount = std::clamp(settings_.botCount, 0, 24);
    if (settings_.mode == lf::gameplay::GameMode::Skirmish8 && botCount > 15) botCount = 15;
    int allies = (settings_.mode == lf::gameplay::GameMode::Survival) ? std::min(3, botCount / 2) : botCount / 2;
    int enemies = botCount - allies;

    static constexpr std::array<const char*, 8> kAllyCallsigns = {
        "Сокіл [БОТ]", "Барс [БОТ]", "Граніт [БОТ]", "Дніпро [БОТ]",
        "Тайга [БОТ]", "Козак [БОТ]", "Кобра [БОТ]", "Шторм [БОТ]"
    };
    static constexpr std::array<const char*, 8> kEnemyCallsigns = {
        "Вектор [БОТ]", "Сапфір [БОТ]", "Омега [БОТ]", "Скіф [БОТ]",
        "Імпульс [БОТ]", "Тінь [БОТ]", "Буран [БОТ]", "Рись [БОТ]"
    };

    for (int i = 0; i < allies; ++i) {
        LobbyParticipant p;
        p.name = kAllyCallsigns[i % kAllyCallsigns.size()];
        p.level = 1 + (i + settings_.difficulty * 3) % 12;
        p.team = 0;
        p.isBot = true;
        p.ready = true;
        p.avatarId = (i + 1) % 6;
        participants_.push_back(p);
    }
    for (int i = 0; i < enemies; ++i) {
        LobbyParticipant p;
        p.name = kEnemyCallsigns[i % kEnemyCallsigns.size()];
        p.level = 1 + (i + settings_.difficulty * 4) % 15;
        p.team = 1;
        p.isBot = true;
        p.ready = true;
        p.avatarId = (i + 3) % 6;
        participants_.push_back(p);
    }

    if (HasActiveRoom()) {
        rooms_[activeRoomIdx_].regionId = settings_.regionId;
        rooms_[activeRoomIdx_].mode = settings_.mode;
        rooms_[activeRoomIdx_].timeLimitMin = settings_.timeLimitMin;
        rooms_[activeRoomIdx_].scoreLimit = settings_.scoreLimit;
        rooms_[activeRoomIdx_].difficulty = settings_.difficulty;
        rooms_[activeRoomIdx_].timeOfDay = settings_.timeOfDay;
        rooms_[activeRoomIdx_].weather = settings_.weather;
        rooms_[activeRoomIdx_].currentPlayers = static_cast<int>(participants_.size());
        rooms_[activeRoomIdx_].maxPlayers = std::max(16, static_cast<int>(participants_.size()));
    }
}

std::string LobbySystem::GenerateRoomCode() {
    char buf[16]{};
    std::snprintf(buf, sizeof(buf), "FL-%d", roomSeq_++);
    return std::string(buf);
}

std::string LobbySystem::CreateLocalRoom(const std::string& hostName, const std::string& roomName) {
    LobbyRoom r;
    r.code = GenerateRoomCode();
    r.name = roomName.empty() ? ("Кімната " + hostName) : roomName;
    r.regionId = settings_.regionId;
    r.mode = settings_.mode;
    r.timeLimitMin = settings_.timeLimitMin;
    r.scoreLimit = settings_.scoreLimit;
    r.difficulty = settings_.difficulty;
    r.timeOfDay = settings_.timeOfDay;
    r.weather = settings_.weather;
    r.isLocalOnly = true;
    r.requiresServer = false;
    r.hostName = hostName.empty() ? hostName_ : hostName;
    rooms_.push_back(r);
    activeRoomIdx_ = static_cast<int>(rooms_.size()) - 1;
    RebuildParticipants();
    lastNotice_ = "Створено локальну кімнату " + r.code + " (гра з ботами; онлайн-доступ потребує сервера).";
    return r.code;
}

bool LobbySystem::JoinRoomByCode(const std::string& code, const std::string& /*playerName*/) {
    if (code.empty()) {
        lastNotice_ = "Введіть код кімнати (наприклад, FL-LOC1 або створений локально).";
        return false;
    }
    for (size_t i = 0; i < rooms_.size(); ++i) {
        if (rooms_[i].code == code) {
            activeRoomIdx_ = static_cast<int>(i);
            settings_.regionId = rooms_[i].regionId;
            settings_.mode = rooms_[i].mode;
            settings_.timeLimitMin = rooms_[i].timeLimitMin;
            settings_.scoreLimit = rooms_[i].scoreLimit;
            settings_.difficulty = rooms_[i].difficulty;
            settings_.timeOfDay = rooms_[i].timeOfDay;
            settings_.weather = rooms_[i].weather;
            RebuildParticipants();
            lastNotice_ = "Приєднано до локальної кімнати " + code + ".";
            return true;
        }
    }
    lastNotice_ = "Кімнату '" + code + "' не знайдено локально. Пошук онлайн-кімнат потребує сервера.";
    return false;
}

void LobbySystem::LeaveRoom() {
    if (rooms_.empty()) {
        activeRoomIdx_ = -1;
        return;
    }
    activeRoomIdx_ = 0;
    RebuildParticipants();
    lastNotice_ = "Повернено до стандартного локального лобі.";
}

const LobbyRoom* LobbySystem::GetActiveRoom() const {
    if (!HasActiveRoom()) return nullptr;
    return &rooms_[activeRoomIdx_];
}

void LobbySystem::CycleMode() {
    int next = (static_cast<int>(settings_.mode) + 1) % 4;
    settings_.mode = static_cast<lf::gameplay::GameMode>(next);
    RebuildParticipants();
}

void LobbySystem::CycleBotCount() {
    static constexpr int kCounts[] = {0, 6, 10, 15, 20, 24};
    int idx = 0;
    for (int i = 0; i < 6; ++i) {
        if (kCounts[i] == settings_.botCount) { idx = i; break; }
    }
    settings_.botCount = kCounts[(idx + 1) % 6];
    RebuildParticipants();
}

void LobbySystem::CycleTimeLimit() {
    static constexpr int kTimes[] = {5, 10, 15, 20, 30};
    int idx = 0;
    for (int i = 0; i < 5; ++i) {
        if (kTimes[i] == settings_.timeLimitMin) { idx = i; break; }
    }
    settings_.timeLimitMin = kTimes[(idx + 1) % 5];
    RebuildParticipants();
}

void LobbySystem::CycleScoreLimit() {
    static constexpr int kScores[] = {25, 50, 100, 150, 200};
    int idx = 0;
    for (int i = 0; i < 5; ++i) {
        if (kScores[i] == settings_.scoreLimit) { idx = i; break; }
    }
    settings_.scoreLimit = kScores[(idx + 1) % 5];
    RebuildParticipants();
}

void LobbySystem::CycleDifficulty() {
    settings_.difficulty = (settings_.difficulty + 1) % 3;
    RebuildParticipants();
}

void LobbySystem::CycleTimeOfDay() {
    settings_.timeOfDay = (settings_.timeOfDay + 1) % 4;
    RebuildParticipants();
}

void LobbySystem::CycleWeather() {
    settings_.weather = (settings_.weather + 1) % 5;
    RebuildParticipants();
}

void LobbySystem::ToggleHostReady() {
    hostReady_ = !hostReady_;
    RebuildParticipants();
}

std::string LobbySystem::QueueFriendInvite(const std::string& friendName) {
    if (serverState_ != ServerInfraState::Connected) {
        lastNotice_ = "Запрошення друзів («" + (friendName.empty() ? "—" : friendName) +
                      "») потребує підключеного онлайн-сервера. Код кімнати збережено локально.";
        return lastNotice_;
    }
    lastNotice_ = "Запрошення надіслано: " + friendName;
    return lastNotice_;
}

const char* LobbySystem::GetServerStatusLabel() const {
    switch (serverState_) {
        case ServerInfraState::Connected: return "СЕРВЕР ПІДКЛЮЧЕНО";
        case ServerInfraState::Connecting: return "ПІДКЛЮЧЕННЯ ДО СЕРВЕРА...";
        case ServerInfraState::OfflineLocalOnly:
        default: return "ОФЛАЙН (ПОТРЕБУЄ СЕРВЕРА)";
    }
}

const char* LobbySystem::GetModeLabel(lf::gameplay::GameMode m) {
    switch (m) {
        case lf::gameplay::GameMode::Train: return "Навчання (Полігон)";
        case lf::gameplay::GameMode::Skirmish8: return "Сутичка 8×8";
        case lf::gameplay::GameMode::Capture12: return "Захоплення 12×12";
        case lf::gameplay::GameMode::Survival: return "Виживання (Хвилі)";
    }
    return "Сутичка 8×8";
}

const char* LobbySystem::GetRegionLabel(const std::string& id) {
    if (id == "berdyansk") return "Бердянськ";
    if (id == "kharkiv") return "Харків";
    if (id == "donetsk") return "Донецьк";
    if (id == "bakhmut") return "Бахмут (клас.)";
    if (id == "mariupol") return "Маріуполь (клас.)";
    if (id == "avdiivka") return "Авдіївка (клас.)";
    return id.c_str();
}

const char* LobbySystem::GetDifficultyLabel(int d) {
    switch (d) {
        case 0: return "Новобранець";
        case 1: return "Боєць";
        default: return "Ветеран";
    }
}

const char* LobbySystem::GetTimeOfDayLabel(int t) {
    switch (t) {
        case 0: return "Світанок";
        case 1: return "День";
        case 2: return "Захід";
        default: return "Ніч";
    }
}

const char* LobbySystem::GetWeatherLabel(int w) {
    switch (w) {
        case 0: return "Ясно";
        case 1: return "Хмарно";
        case 2: return "Туман";
        case 3: return "Дощ";
        default: return "Сніг";
    }
}

} // namespace lf::ui
