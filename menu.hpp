#pragma once

#include "core/config.hpp"
#include "core/profile.hpp"
#include "gameplay/bots.hpp"
#include "net/network.hpp"
#include "world/terrain.hpp"

namespace lf::ui {

enum class MenuAction {
    None,
    StartOrResume,
    CycleMode,
    CycleMap,
    ToggleOnline,
    ExitGame
};

class MenuScreen {
public:
    MenuAction Draw(bool isPause,
                    lf::core::GameConfig& cfg,
                    const lf::core::PlayerProfile& profile,
                    const lf::world::Terrain& terrain,
                    const lf::gameplay::BotSystem& bots,
                    const lf::net::NetworkClient& net);

private:
    enum class SubPage { Main, Settings, Stats };
    SubPage page_ = SubPage::Main;
};

} // namespace lf::ui
