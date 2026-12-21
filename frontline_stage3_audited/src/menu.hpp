#pragma once

#include <string>

#include "bots.hpp"
#include "config.hpp"
#include "network.hpp"
#include "player.hpp"
#include "profile.hpp"
#include "terrain.hpp"
#include "weapons.hpp"

namespace lf::ui {

enum class MenuAction {
    None,
    StartOrResume,
    CycleMode,
    CycleFaction,
    SelectMap,
    ToggleOnline,
    ReturnToLobby,
    ApplyGraphics,
    ExitGame
};

enum class MenuPage {
    Main,
    Maps,
    Shop,
    Inventory,
    Settings,
    Stats
};

class MenuScreen {
public:
    void SetPage(MenuPage p) { page_ = p; }
    MenuPage GetPage() const { return page_; }
    const std::string& GetPendingMapId() const { return pendingMapId_; }

    MenuAction Draw(bool isPause,
                    lf::core::GameConfig& cfg,
                    lf::core::PlayerProfile& profile,
                    lf::gameplay::Player& player,
                    lf::gameplay::WeaponSystem& weapons,
                    const lf::world::Terrain& terrain,
                    const lf::gameplay::BotSystem& bots,
                    const lf::net::NetworkClient& net);

private:
    MenuAction DrawMainPage(bool isPause, const lf::world::Terrain& terrain, const lf::gameplay::BotSystem& bots, const lf::net::NetworkClient& net, const lf::core::PlayerProfile& profile);
    MenuAction DrawMapsPage(const lf::world::Terrain& terrain);
    MenuAction DrawShopPage(lf::core::PlayerProfile& profile, lf::gameplay::Player& player, lf::gameplay::WeaponSystem& weapons);
    MenuAction DrawInventoryPage(lf::core::PlayerProfile& profile, lf::gameplay::Player& player, lf::gameplay::WeaponSystem& weapons);
    MenuAction DrawSettingsPage(lf::core::GameConfig& cfg, const lf::net::NetworkClient& net);
    MenuAction DrawStatsPage(const lf::core::PlayerProfile& profile, const lf::gameplay::WeaponSystem& weapons);

    MenuPage page_ = MenuPage::Main;
    int shopCategory_ = 0;      // 0..6
    int shopScroll_ = 0;
    int selectedSlot_ = 0;      // 0..6 for Inventory equip target
    int invScroll_ = 0;
    int activeCredits_ = 0;
    int settingsTab_ = 0;       // 0=Graphics, 1=Audio, 2=Controls, 3=HUD
    std::string pendingMapId_;
    lf::core::GameConfig* activeCfg_ = nullptr;
};

} // namespace lf::ui
