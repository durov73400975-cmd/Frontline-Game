#pragma once

#include "core/config.hpp"
#include "gameplay/bots.hpp"
#include "world/terrain.hpp"

namespace lf::ui {

enum class MenuAction {
    None,
    StartOrResume,
    CycleMode,
    CycleMap,
    ExitGame
};

class MenuScreen {
public:
    MenuAction Draw(bool isPause,
                    lf::core::GameConfig& cfg,
                    const lf::world::Terrain& terrain,
                    const lf::gameplay::BotSystem& bots);

private:
    bool showSettings_ = false;
};

} // namespace lf::ui
