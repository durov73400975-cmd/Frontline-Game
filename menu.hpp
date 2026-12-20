#pragma once

#include "config.hpp"
#include "profile.hpp"
#include "bots.hpp"
#include "network.hpp"
#include "terrain.hpp"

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
