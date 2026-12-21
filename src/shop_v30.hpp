#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "inventory_v29.hpp"
#include "profile.hpp"
#include "raylib.h"

namespace lf::shop {

enum class ShopCategory : uint8_t {
    All = 0,
    Clothing,     // Одяг
    Accessories,  // Аксесуари
    Gear,         // Спорядження
    Vehicles,     // Транспорт
    Decor         // Декоративні предмети
};

enum class ShopSection : uint8_t {
    Catalog = 0,
    NewArrivals,
    Popular,
    Collections,
    Owned,
    History
};

enum class ShopRarity : uint8_t {
    Common = 0,
    Uncommon,
    Rare,
    Epic
};

enum class ShopShape : uint8_t {
    Helmet = 0,
    Vest,
    Backpack,
    Goggles,
    Radio,
    Binoculars,
    Compass,
    VehicleCar,
    VehicleTruck,
    VehicleBus,
    DecorFlag,
    DecorLamp,
    DecorCrate,
    DecorPlant
};

struct ShopItem {
    std::string id;
    std::string inventoryItemId; // links directly to InventorySystemV29 item when applicable
    std::string name;
    ShopCategory category = ShopCategory::Gear;
    ShopRarity rarity = ShopRarity::Common;
    ShopShape shape = ShopShape::DecorCrate;
    Color primaryCol{88, 102, 82, 255};
    Color accentCol{245, 198, 86, 255};
    int price = 150;
    bool isNew = false;
    bool isPopular = false;
    bool uniquePurchase = true;
    const char* collection = "Армійський стандарт";
    std::string description;
    std::string specs;
};

struct TransactionRecord {
    std::string txId;
    std::string itemName;
    int delta = 0; // negative = purchase, positive = activity reward
    int balanceAfter = 0;
    std::string kind; // "ПОКУПКА" / "НАГОРОДА"
};

class ShopSystemV30 {
public:
    ShopSystemV30();

    void OnOpen();
    void Draw(int viewW, int viewH,
              lf::core::PlayerProfile& profile,
              int& playerCredits,
              lf::inventory::InventorySystemV29& inventory,
              bool& outRequestBack,
              bool& outRequestWeaponShop,
              bool& outProfileChanged);

    // Safe, idempotent purchase logic (checks balance & prevents double charge)
    bool PurchaseItem(const std::string& itemId,
                      lf::core::PlayerProfile& profile,
                      int& playerCredits,
                      std::string& outMessage);

    // Earn in-game currency from normal gameplay activity
    void GrantActivityReward(const std::string& reason, int amount,
                             lf::core::PlayerProfile& profile,
                             int& playerCredits);

    bool IsOwned(const std::string& itemId) const;
    bool Save(const std::string& path = "frontline_v30_shop.json") const;
    bool Load(const std::string& path = "frontline_v30_shop.json");

    static const char* GetCategoryName(ShopCategory c);
    static const char* GetRarityName(ShopRarity r);
    static Color GetRarityColor(ShopRarity r);

private:
    void BuildCatalog();
    void DrawItemIcon(const ShopItem& it, int x, int y, int size) const;
    void Draw3DPreview(Rectangle vp, const ShopItem& it) const;
    std::vector<const ShopItem*> GetFilteredItems() const;
    std::string NextTxId();

    std::vector<ShopItem> catalog_;
    std::vector<std::string> ownedIds_;
    std::vector<std::string> sentToInvIds_;
    std::vector<TransactionRecord> history_;
    int txCounter_ = 1001;

    ShopSection section_ = ShopSection::Catalog;
    ShopCategory filterCat_ = ShopCategory::All;
    int sortMode_ = 0; // 0=Popular, 1=PriceAsc, 2=PriceDesc, 3=Name, 4=Rarity
    std::string searchQuery_;
    bool editingSearch_ = false;
    std::string activeCollection_;

    std::string selectedItemId_;
    std::string detailItemId_;      // non-empty when dedicated item page is open
    std::string confirmPurchaseId_; // non-empty when confirmation modal is open
    bool purchaseBusy_ = false;     // prevents double-charge on rapid clicks

    // 3D preview state
    float previewYaw_ = 30.0f;
    float previewPitch_ = 16.0f;
    float previewZoom_ = 2.8f;
    bool draggingPreview_ = false;
    Vector2 lastMouse_{};

    // Animations & notice
    float openAnim_ = 1.0f;
    float pageAnim_ = 1.0f;
    std::string notice_;
    bool noticeIsError_ = false;
};

} // namespace lf::shop
