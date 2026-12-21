#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "profile.hpp"
#include "raylib.h"

namespace lf::inventory {

enum class ItemCategory : uint8_t {
    All = 0,
    Clothing,      // Одяг
    Accessories,   // Аксесуари
    Gear,          // Спорядження
    Tools,         // Інструменти
    Resources      // Ресурси
};

enum class EquipSlot : int8_t {
    None = -1,
    Helmet = 0,
    Vest,
    Backpack,
    Goggles,
    Pouch,
    Gloves,
    Tool,
    Accessory,
    Count
};

enum class ItemRarity : uint8_t {
    Common = 0,
    Uncommon,
    Rare,
    Epic
};

enum class PreviewShape : uint8_t {
    Helmet = 0,
    Vest,
    Backpack,
    Goggles,
    Pouch,
    Gloves,
    Medkit,
    Radio,
    Wrench,
    Flashlight,
    Binoculars,
    Canteen,
    Crate,
    Battery,
    FuelCan,
    Compass,
    Jacket,
    Boots
};

struct ItemDef {
    std::string id;
    std::string name;
    ItemCategory category = ItemCategory::Gear;
    ItemRarity rarity = ItemRarity::Common;
    EquipSlot equipSlot = EquipSlot::None;
    PreviewShape shape = PreviewShape::Crate;
    Color primaryCol{120, 132, 118, 255};
    Color accentCol{245, 198, 86, 255};
    float weightKg = 0.5f;
    int maxStack = 1;
    int armorBonus = 0;
    int carryBonus = 0;
    int gearPresetHint = -1; // >=0 updates PlayerProfile::gearPreset when equipped
    const char* profileSlotId = ""; // maps to customHelmetId, customVestId, etc.
    std::string description;
};

struct InvSlot {
    std::string itemId;
    int qty = 0;
    bool IsEmpty() const { return itemId.empty() || qty <= 0; }
    void Clear() { itemId.clear(); qty = 0; }
};

class InventorySystemV29 {
public:
    static constexpr int kGridCols = 6;
    static constexpr int kGridRows = 4;
    static constexpr int kGridSize = kGridCols * kGridRows; // 24 slots
    static constexpr int kEquipCount = static_cast<int>(EquipSlot::Count);

    InventorySystemV29();

    void Draw(int viewW, int viewH, lf::core::PlayerProfile& profile, bool& outRequestBack, bool& outRequestClassicLoadout);
    void OnOpen();
    void OnClose();

    bool MoveOrSwap(int fromIdx, int toIdx);
    bool EquipFromGrid(int gridIdx, lf::core::PlayerProfile& profile);
    bool UnequipToGrid(EquipSlot slot, lf::core::PlayerProfile& profile);
    bool AddItemToGrid(const std::string& itemId, int qty = 1);
    void SortBy(int mode); // 0=Category, 1=Rarity, 2=Name, 3=Weight
    bool Save(const std::string& path = "frontline_v29_inventory.json") const;
    bool Load(const std::string& path = "frontline_v29_inventory.json");

    const ItemDef* FindItem(const std::string& id) const;
    const std::vector<ItemDef>& GetCatalog() const { return catalog_; }
    float GetTotalWeight() const;

    static const char* GetCategoryName(ItemCategory c);
    static const char* GetRarityName(ItemRarity r);
    static Color GetRarityColor(ItemRarity r);
    static const char* GetEquipSlotName(EquipSlot s);

private:
    void BuildCatalog();
    void PopulateDefaults();
    void SyncEquippedToProfile(EquipSlot slot, const ItemDef* def, lf::core::PlayerProfile& profile);
    void DrawItemIcon(const ItemDef& def, int x, int y, int size) const;
    void Draw3DPreviewViewport(Rectangle vp, const ItemDef& def) const;
    bool MatchesFilter(const InvSlot& s) const;

    std::vector<ItemDef> catalog_;
    std::array<InvSlot, kGridSize> grid_{};
    std::array<std::string, kEquipCount> equipped_{};

    ItemCategory filterCat_ = ItemCategory::All;
    int sortMode_ = 0; // 0=Category, 1=Rarity, 2=Name, 3=Weight
    std::string searchQuery_;
    bool editingSearch_ = false;

    int selectedGridIdx_ = 0;
    int selectedEquipIdx_ = -1;
    int draggingGridIdx_ = -1;
    int draggingEquipIdx_ = -1;

    // 3D preview camera state
    float previewYaw_ = 32.0f;
    float previewPitch_ = 18.0f;
    float previewZoom_ = 2.6f;
    bool draggingPreview_ = false;
    Vector2 lastDragMouse_{};

    // Animations
    float openAnim_ = 1.0f;
    float moveFlash_ = 0.0f;
    int moveFlashSlot_ = -1;
    std::string statusNotice_;
    bool loaded_ = false;
};

} // namespace lf::inventory
