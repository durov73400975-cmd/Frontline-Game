#pragma once

#include <string>

#include "bots.hpp"
#include "config.hpp"
#include "lobby.hpp"
#include "inventory_v29.hpp"
#include "shop_v30.hpp"
#include "character_editor_v31.hpp"
#include "network.hpp"
#include "player.hpp"
#include "profile.hpp"
#include "terrain.hpp"
#include "weapons.hpp"

namespace lf::ui {

enum class MenuAction {
    None,
    StartOrResume,
    StartTraining,
    LaunchLobbyMatch,
    CycleMode,
    CycleFaction,
    SelectMap,
    ToggleOnline,
    ReturnToLobby,
    ApplyGraphics,
    SaveProfile,
    ExitGame
};

enum class MenuPage {
    Main,
    Lobby,
    Online,
    Maps,
    Shop,
    ClassicWeaponShop,
    Inventory,
    ClassicLoadout,
    Settings,
    Stats,
    CharacterEditor
};

class MenuScreen {
public:
    void SetPage(MenuPage p);
    MenuPage GetPage() const { return page_; }
    const std::string& GetPendingMapId() const { return pendingMapId_; }
    LobbySystem& GetLobby() { return lobby_; }
    lf::shop::ShopSystemV30& GetShopV30() { return shopV30_; }
    const LobbySystem& GetLobby() const { return lobby_; }
    bool ConsumeUiAudio(bool& outHover, bool& outClick, bool& outBack);

    MenuAction Draw(bool isPause,
                    lf::core::GameConfig& cfg,
                    lf::core::PlayerProfile& profile,
                    lf::gameplay::Player& player,
                    lf::gameplay::WeaponSystem& weapons,
                    const lf::world::Terrain& terrain,
                    const lf::gameplay::BotSystem& bots,
                    const lf::net::NetworkClient& net);

private:
    void DrawTacticalAvatar(int x, int y, int size, int avatarId) const;
    MenuAction DrawMainPage(bool isPause, const lf::world::Terrain& terrain, const lf::gameplay::BotSystem& bots, const lf::net::NetworkClient& net, const lf::core::PlayerProfile& profile);
    MenuAction DrawLobbyPage(lf::core::GameConfig& cfg, lf::core::PlayerProfile& profile, const lf::world::Terrain& terrain);
    MenuAction DrawOnlinePage(lf::core::GameConfig& cfg, lf::core::PlayerProfile& profile, const lf::world::Terrain& terrain, const lf::net::NetworkClient& net);
    MenuAction DrawMapsPage(const lf::world::Terrain& terrain);
    MenuAction DrawShopPage(lf::core::PlayerProfile& profile, lf::gameplay::Player& player, lf::gameplay::WeaponSystem& weapons);
    MenuAction DrawInventoryPage(lf::core::PlayerProfile& profile, lf::gameplay::Player& player, lf::gameplay::WeaponSystem& weapons);
    MenuAction DrawSettingsPage(lf::core::GameConfig& cfg, const lf::net::NetworkClient& net);
    MenuAction DrawStatsPage(lf::core::PlayerProfile& profile, const lf::gameplay::WeaponSystem& weapons);

    MenuPage page_ = MenuPage::Main;
    LobbySystem lobby_{};
    lf::inventory::InventorySystemV29 inventoryV29_{};
    lf::shop::ShopSystemV30 shopV30_{};
    lf::appearance::CharacterEditorV31 charEditorV31_{};
    float pageAnim_ = 1.0f;     // 0..1 smooth transition animation on page change
    int shopCategory_ = 0;      // 0..6
    int shopScroll_ = 0;
    int selectedSlot_ = 0;      // 0..6 for Inventory equip target
    int invScroll_ = 0;
    int activeCredits_ = 0;
    int settingsTab_ = 0;       // 0=Graphics, 1=Perf, 2=Audio, 3=Controls, 4=UI, 5=Gameplay
    float settingsAnim_ = 1.0f; // smooth tab transition
    int rebindingKeyIdx_ = -1;  // -1=none, 0..4 interactive key bind
    std::string settingsNotice_;
    int profileTab_ = 0;        // 0=Overview/Achievements, 1=Session History
    bool showLegacyMaps_ = false;
    std::string pendingMapId_;
    std::string joinCodeInput_ = "FL-LOC1";
    std::string inviteInput_ = "Bravo-2";
    bool editingCallsign_ = false;
    bool editingRoomCode_ = false;
    bool editingInvite_ = false;
    lf::core::GameConfig* activeCfg_ = nullptr;
    bool uiHoverPending_ = false;
    bool uiClickPending_ = false;
    bool uiBackPending_ = false;
};

} // namespace lf::ui
