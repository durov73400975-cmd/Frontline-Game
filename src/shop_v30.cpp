#include "shop_v30.hpp"
#include "ui_font.hpp"
#include "ui_system_v32.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <nlohmann/json.hpp>

#include "raymath.h"
#include "rlgl.h"

namespace lf::shop {

using json = nlohmann::json;

namespace {

constexpr Color kBgPanel   {10, 16, 24, 246};
constexpr Color kBgCard    {16, 24, 34, 240};
constexpr Color kCardHover {28, 42, 56, 248};
constexpr Color kGold      {245, 198, 86, 255};
constexpr Color kGoldDim   {168, 132, 54, 210};
constexpr Color kCyan      {88, 198, 232, 255};
constexpr Color kGreen     {86, 214, 128, 255};
constexpr Color kRedErr    {235, 92, 86, 255};
constexpr Color kMuted     {154, 168, 178, 230};

std::string ToLower(std::string s) {
    for (char& ch : s) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return s;
}

bool DrawShopBtn(Rectangle r, const char* txt, Color base, Color hov, Color border, int fontSize = 14) {
    bool hover = CheckCollisionPointRec(lf::ui::UiSystemV32::GetMousePos(), r);
    DrawRectangleRounded(r, 0.16f, 8, hover ? hov : base);
    DrawRectangleRoundedLinesEx(r, 0.16f, 8, 1.4f, hover ? border : Fade(border, 0.6f));
    int tw = lf::ui::MeasureTextU(txt, fontSize);
    lf::ui::DrawTextU(txt, static_cast<int>(r.x + (r.width - tw) * 0.5f),
                      static_cast<int>(r.y + (r.height - fontSize) * 0.5f), fontSize, RAYWHITE);
    return hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

void DrawBoxW(Vector3 c, Vector3 s, Color col) {
    DrawCubeV(c, s, col);
    DrawCubeWires(c, s.x, s.y, s.z, Color{18, 22, 26, 110});
}

} // namespace

ShopSystemV30::ShopSystemV30() {
    BuildCatalog();
    if (!Load()) {
        Save();
    }
    if (!catalog_.empty()) selectedItemId_ = catalog_[0].id;
}

void ShopSystemV30::BuildCatalog() {
    catalog_ = {
        // Одяг
        {"shop_helm_mich", "mich_olive", "Шолом MICH-2000", ShopCategory::Clothing, ShopRarity::Uncommon, ShopShape::Helmet, {64,78,60,255}, {150,162,126,255}, 180, false, true, true, "Армійський стандарт", "Повнопрофільний балістичний шолом у кольорі Олива.", "Захист: +16 | Вага: 1.6 кг"},
        {"shop_helm_urban", "urban_helmet", "Шолом Urban Slate", ShopCategory::Clothing, ShopRarity::Rare, ShopShape::Helmet, {62,72,84,255}, {92,198,238,255}, 320, true, true, true, "Міський патруль", "Матовий шолом із бічними рейками для міських умов.", "Захист: +19 | Вага: 1.5 кг"},
        {"shop_jacket_ua", "combat_jacket", "Куртка Pixel UA", ShopCategory::Clothing, ShopRarity::Common, ShopShape::Vest, {84,96,70,255}, {162,150,104,255}, 140, false, false, true, "Армійський стандарт", "Всесезонна польова куртка з тканини ріпстоп.", "Захист: +4 | Місткість: +2"},
        {"shop_boots_tan", "desert_boots", "Берці Desert Tan", ShopCategory::Clothing, ShopRarity::Uncommon, ShopShape::Vest, {168,144,102,255}, {108,86,58,255}, 160, true, false, true, "Армійський стандарт", "Легкі тактичні черевики з високим гомілковостопом.", "Захист: +2 | Вага: 1.3 кг"},
        {"shop_vest_osprey", "heavy_vest", "Жилет Osprey Heavy", ShopCategory::Gear, ShopRarity::Epic, ShopShape::Vest, {58,64,70,255}, {235,122,82,255}, 640, true, true, true, "Міський патруль", "Важкий штурмовий жилет із захистом шиї та плечей.", "Захист: +48 | Вага: 8.8 кг"},

        // Спорядження
        {"shop_plate_pro", "plate_carrier", "Плитоноска Pro Mk4", ShopCategory::Gear, ShopRarity::Epic, ShopShape::Vest, {82,92,70,255}, {245,198,86,255}, 520, false, true, true, "Армійський стандарт", "Модульна плитоноска з керамічними плитами.", "Захист: +36 | Місткість: +4"},
        {"shop_pack_raid", "raid_45l", "Рюкзак Raid 45L", ShopCategory::Gear, ShopRarity::Rare, ShopShape::Backpack, {62,74,58,255}, {122,196,136,255}, 290, false, true, true, "Армійський стандарт", "Місткий рейдовий рюкзак із системою MOLLE.", "Місткість: +24 | Вага: 2.4 кг"},
        {"shop_pack_20l", "assault_20l", "Рюкзак Assault 20L", ShopCategory::Gear, ShopRarity::Uncommon, ShopShape::Backpack, {86,90,68,255}, {182,164,116,255}, 170, false, false, true, "Міський патруль", "Штурмовий рюкзак для коротких виходів.", "Місткість: +12 | Вага: 1.5 кг"},
        {"shop_medkit_ifak", "field_medkit", "Аптечка IFAK Pro", ShopCategory::Gear, ShopRarity::Uncommon, ShopShape::DecorCrate, {168,54,48,255}, {242,242,242,255}, 120, false, true, false, "Армійський стандарт", "Індивідуальний набір першої допомоги.", "Кількість: ×1 | Вага: 0.75 кг"},
        {"shop_pouch_3x", "rifle_mag_3x", "Підсумок під 3 маг.", ShopCategory::Gear, ShopRarity::Common, ShopShape::Backpack, {88,92,72,255}, {198,178,120,255}, 95, false, false, false, "Армійський стандарт", "Швидкодоступний підсумок 5.45/5.56.", "Місткість: +4 | Вага: 0.6 кг"},

        // Аксесуари
        {"shop_nvg_dual", "night_ops_nvg", "ПНБ Night Ops Dual", ShopCategory::Accessories, ShopRarity::Epic, ShopShape::Goggles, {36,44,48,255}, {92,245,190,255}, 720, true, true, true, "Нічна операція", "Двоканальний прилад нічного бачення високої чіткості.", "Режим: Ніч | Вага: 0.65 кг"},
        {"shop_radio_mot", "tac_radio", "Рація Motorola Tac", ShopCategory::Accessories, ShopRarity::Uncommon, ShopShape::Radio, {44,50,56,255}, {245,186,74,255}, 210, false, true, true, "Нічна операція", "Цифрова радіостанція підвищеної дальності.", "Радіус: 5 км | Вага: 0.4 кг"},
        {"shop_bino_8x", "binoculars", "Бінокль польовий 8×42", ShopCategory::Accessories, ShopRarity::Uncommon, ShopShape::Binoculars, {52,62,56,255}, {112,202,240,255}, 230, false, false, true, "Нічна операція", "Оптична розвідка з просвітленими лінзами.", "Кратність: 8× | Вага: 0.7 кг"},
        {"shop_compass", "compass_mil", "Тактичний компас", ShopCategory::Accessories, ShopRarity::Common, ShopShape::Compass, {76,84,68,255}, {235,88,78,255}, 85, false, false, true, "Армійський стандарт", "Люмінесцентний польовий компас.", "Вага: 0.18 кг"},
        {"shop_flashlight", "tac_flashlight", "LED-ліхтар тактичний", ShopCategory::Accessories, ShopRarity::Common, ShopShape::Radio, {46,52,58,255}, {255,232,148,255}, 110, true, false, false, "Нічна операція", "Потужний ліхтар для темних приміщень.", "Яскравість: 900 лм"},

        // Транспорт (цивільний автопарк)
        {"shop_veh_sedan", "", "Цивільний Седан", ShopCategory::Vehicles, ShopRarity::Common, ShopShape::VehicleCar, {132,144,158,255}, {245,198,86,255}, 850, false, true, true, "Цивільний автопарк", "Легкий швидкісний седан для міських маршрутів.", "Макс. швидк.: 137 км/год | 5 передач"},
        {"shop_veh_suv", "", "Позашляховик 4×4", ShopCategory::Vehicles, ShopRarity::Rare, ShopShape::VehicleCar, {74,92,76,255}, {235,184,74,255}, 1250, true, true, true, "Цивільний автопарк", "Підвищена прохідність на ґрунті та піску.", "Повний привід | Посилена підвіска"},
        {"shop_veh_pickup", "", "Пікап утилітарний", ShopCategory::Vehicles, ShopRarity::Uncommon, ShopShape::VehicleTruck, {118,98,74,255}, {225,194,116,255}, 1100, false, false, true, "Цивільний автопарк", "Практичний пікап із вантажною платформою.", "Вантаж: 900 кг | Посилена рама"},
        {"shop_veh_truck", "", "Вантажівка Cargo", ShopCategory::Vehicles, ShopRarity::Rare, ShopShape::VehicleTruck, {94,102,92,255}, {240,152,62,255}, 1650, false, true, true, "Цивільний автопарк", "Велика вантажівка для перевезення спорядження.", "Вантаж: 6000 кг | 6 передач"},
        {"shop_veh_bus", "", "Міський автобус", ShopCategory::Vehicles, ShopRarity::Epic, ShopShape::VehicleBus, {212,172,58,255}, {44,54,68,255}, 1900, true, false, true, "Цивільний автопарк", "Місткий пасажирський автобус.", "Місць: 28 | Пневмопідвіска"},

        // Декоративні предмети
        {"shop_dec_flag", "", "Прапор підрозділу", ShopCategory::Decor, ShopRarity::Rare, ShopShape::DecorFlag, {54,118,196,255}, {245,204,72,255}, 150, true, true, true, "Міський патруль", "Декоративний стяг для бази та лобі.", "Тип: Декор бази"},
        {"shop_dec_lamp", "", "Стильна підлогова лампа", ShopCategory::Decor, ShopRarity::Common, ShopShape::DecorLamp, {58,64,72,255}, {255,222,138,255}, 130, false, false, true, "Міський патруль", "М'яке тепле освітлення для інтер'єру.", "Тип: Інтер'єр v25"},
        {"shop_dec_crate", "ammo_crate", "Ящик декоративний", ShopCategory::Decor, ShopRarity::Common, ShopShape::DecorCrate, {92,102,78,255}, {214,178,94,255}, 90, false, false, false, "Армійський стандарт", "Дерев'яний армійський ящик для складу.", "Тип: Склад / Інтер'єр"},
        {"shop_dec_plant", "", "Парковий вазон", ShopCategory::Decor, ShopRarity::Uncommon, ShopShape::DecorPlant, {68,128,74,255}, {154,112,78,255}, 115, false, false, true, "Міський патруль", "Декоративний кущ у бетонному кашпо.", "Тип: Двір / Парк"},
        {"shop_dec_battery", "drone_battery", "Запасний LiPo-блок", ShopCategory::Gear, ShopRarity::Rare, ShopShape::DecorCrate, {48,58,74,255}, {92,208,242,255}, 240, true, true, false, "Нічна операція", "Ресурсний блок живлення для БПЛА.", "Можна відправити в інвентар"}
    };
}

void ShopSystemV30::OnOpen() {
    openAnim_ = 0.0f;
    pageAnim_ = 0.0f;
    confirmPurchaseId_.clear();
    detailItemId_.clear();
    purchaseBusy_ = false;
    editingSearch_ = false;
}

bool ShopSystemV30::IsOwned(const std::string& itemId) const {
    return std::find(ownedIds_.begin(), ownedIds_.end(), itemId) != ownedIds_.end();
}

std::string ShopSystemV30::NextTxId() {
    char buf[24]{};
    std::snprintf(buf, sizeof(buf), "TX-%d", txCounter_++);
    return std::string(buf);
}

bool ShopSystemV30::PurchaseItem(const std::string& itemId,
                                 lf::core::PlayerProfile& profile,
                                 int& playerCredits,
                                 std::string& outMessage) {
    if (purchaseBusy_) {
        outMessage = "Транзакція вже виконується...";
        return false;
    }
    purchaseBusy_ = true;

    const ShopItem* it = nullptr;
    for (const auto& c : catalog_) {
        if (c.id == itemId) { it = &c; break; }
    }
    if (!it) {
        outMessage = "Товар не знайдено.";
        purchaseBusy_ = false;
        return false;
    }
    if (it->uniquePurchase && IsOwned(it->id)) {
        outMessage = "Цей предмет уже придбано — повторне списання заблоковано.";
        purchaseBusy_ = false;
        return false;
    }
    int bal = std::max(playerCredits, profile.savedCredits);
    if (bal < it->price) {
        outMessage = "Недостатньо коштів на балансі!";
        purchaseBusy_ = false;
        return false;
    }

    // Atomic single debit
    bal -= it->price;
    playerCredits = bal;
    profile.savedCredits = bal;

    if (!IsOwned(it->id)) ownedIds_.push_back(it->id);
    TransactionRecord rec;
    rec.txId = NextTxId();
    rec.itemName = it->name;
    rec.delta = -it->price;
    rec.balanceAfter = bal;
    rec.kind = "ПОКУПКА";
    history_.insert(history_.begin(), rec);
    if (history_.size() > 30) history_.resize(30);

    Save();
    outMessage = "Придбано: " + it->name + " (" + rec.txId + ")";
    purchaseBusy_ = false;
    return true;
}

void ShopSystemV30::GrantActivityReward(const std::string& reason, int amount,
                                        lf::core::PlayerProfile& profile,
                                        int& playerCredits) {
    if (amount <= 0) return;
    int bal = std::max(playerCredits, profile.savedCredits) + amount;
    playerCredits = bal;
    profile.savedCredits = bal;

    TransactionRecord rec;
    rec.txId = NextTxId();
    rec.itemName = reason;
    rec.delta = amount;
    rec.balanceAfter = bal;
    rec.kind = "НАГОРОДА";
    history_.insert(history_.begin(), rec);
    if (history_.size() > 30) history_.resize(30);
    Save();
}

bool ShopSystemV30::Save(const std::string& path) const {
    try {
        json j;
        j["version"] = 30;
        j["txCounter"] = txCounter_;
        j["owned"] = ownedIds_;
        j["sentToInv"] = sentToInvIds_;
        j["history"] = json::array();
        for (const auto& h : history_) {
            j["history"].push_back({
                {"id", h.txId},
                {"name", h.itemName},
                {"delta", h.delta},
                {"bal", h.balanceAfter},
                {"kind", h.kind}
            });
        }
        std::ofstream out(path);
        if (!out.is_open()) return false;
        out << j.dump(2);
        return true;
    } catch (...) {
        return false;
    }
}

bool ShopSystemV30::Load(const std::string& path) {
    std::ifstream in(path);
    if (!in.is_open()) return false;
    try {
        json j;
        in >> j;
        txCounter_ = std::max(1001, j.value("txCounter", txCounter_));
        if (j.contains("owned") && j["owned"].is_array()) {
            ownedIds_ = j["owned"].get<std::vector<std::string>>();
        }
        if (j.contains("sentToInv") && j["sentToInv"].is_array()) {
            sentToInvIds_ = j["sentToInv"].get<std::vector<std::string>>();
        }
        if (j.contains("history") && j["history"].is_array()) {
            history_.clear();
            for (const auto& item : j["history"]) {
                TransactionRecord r;
                r.txId = item.value("id", std::string{});
                r.itemName = item.value("name", std::string{});
                r.delta = item.value("delta", 0);
                r.balanceAfter = item.value("bal", 0);
                r.kind = item.value("kind", std::string("ПОКУПКА"));
                history_.push_back(r);
            }
        }
        return true;
    } catch (...) {
        return false;
    }
}

void ShopSystemV30::DrawItemIcon(const ShopItem& it, int x, int y, int size) const {
    float cx = x + size * 0.5f;
    float cy = y + size * 0.5f;
    float r = size * 0.34f;
    Color p = it.primaryCol;
    Color a = it.accentCol;
    switch (it.shape) {
        case ShopShape::Helmet:
            DrawCircle(static_cast<int>(cx), static_cast<int>(cy + 2), r, p);
            DrawRectangle(static_cast<int>(cx - r), static_cast<int>(cy + 2), static_cast<int>(r * 2), static_cast<int>(r * 0.42f), a);
            break;
        case ShopShape::Vest:
            DrawRectangleRounded({cx - r * 0.85f, cy - r * 0.85f, r * 1.7f, r * 1.7f}, 0.2f, 6, p);
            DrawRectangle(static_cast<int>(cx - r * 0.55f), static_cast<int>(cy - r * 0.15f), static_cast<int>(r * 1.1f), static_cast<int>(r * 0.6f), a);
            break;
        case ShopShape::Backpack:
            DrawRectangleRounded({cx - r * 0.7f, cy - r * 0.9f, r * 1.4f, r * 1.8f}, 0.25f, 6, p);
            DrawRectangle(static_cast<int>(cx - r * 0.45f), static_cast<int>(cy + r * 0.1f), static_cast<int>(r * 0.9f), static_cast<int>(r * 0.5f), a);
            break;
        case ShopShape::VehicleCar:
        case ShopShape::VehicleTruck:
        case ShopShape::VehicleBus:
            DrawRectangleRounded({cx - r * 1.0f, cy - r * 0.35f, r * 2.0f, r * 0.78f}, 0.22f, 6, p);
            DrawRectangle(static_cast<int>(cx - r * 0.55f), static_cast<int>(cy - r * 0.72f), static_cast<int>(r * 1.1f), static_cast<int>(r * 0.42f), a);
            DrawCircle(static_cast<int>(cx - r * 0.58f), static_cast<int>(cy + r * 0.46f), r * 0.28f, Color{30,34,38,255});
            DrawCircle(static_cast<int>(cx + r * 0.58f), static_cast<int>(cy + r * 0.46f), r * 0.28f, Color{30,34,38,255});
            break;
        case ShopShape::Goggles:
        case ShopShape::Binoculars:
            DrawCircle(static_cast<int>(cx - r * 0.45f), static_cast<int>(cy), r * 0.48f, p);
            DrawCircle(static_cast<int>(cx + r * 0.45f), static_cast<int>(cy), r * 0.48f, p);
            DrawCircle(static_cast<int>(cx - r * 0.45f), static_cast<int>(cy), r * 0.28f, a);
            DrawCircle(static_cast<int>(cx + r * 0.45f), static_cast<int>(cy), r * 0.28f, a);
            break;
        case ShopShape::DecorFlag:
            DrawLine(static_cast<int>(cx - r * 0.6f), static_cast<int>(cy - r), static_cast<int>(cx - r * 0.6f), static_cast<int>(cy + r), a);
            DrawRectangle(static_cast<int>(cx - r * 0.55f), static_cast<int>(cy - r * 0.9f), static_cast<int>(r * 1.35f), static_cast<int>(r * 0.48f), p);
            DrawRectangle(static_cast<int>(cx - r * 0.55f), static_cast<int>(cy - r * 0.42f), static_cast<int>(r * 1.35f), static_cast<int>(r * 0.48f), a);
            break;
        default:
            DrawRectangleRounded({cx - r * 0.78f, cy - r * 0.62f, r * 1.56f, r * 1.24f}, 0.16f, 6, p);
            DrawRectangle(static_cast<int>(cx - r * 0.78f), static_cast<int>(cy - 3), static_cast<int>(r * 1.56f), 6, a);
            break;
    }
}

void ShopSystemV30::Draw3DPreview(Rectangle vp, const ShopItem& it) const {
    DrawRectangleRounded(vp, 0.06f, 8, Color{10, 15, 22, 245});
    DrawRectangleRoundedLinesEx(vp, 0.06f, 8, 1.5f, Fade(GetRarityColor(it.rarity), 0.78f));

    const float yr = previewYaw_ * DEG2RAD;
    const float pr = previewPitch_ * DEG2RAD;
    Camera3D cam{};
    cam.position = {std::cos(pr) * std::sin(yr) * previewZoom_, std::sin(pr) * previewZoom_ + 0.15f, std::cos(pr) * std::cos(yr) * previewZoom_};
    cam.target = {0.0f, 0.0f, 0.0f};
    cam.up = {0.0f, 1.0f, 0.0f};
    cam.fovy = 38.0f;
    cam.projection = CAMERA_PERSPECTIVE;

    BeginScissorMode(static_cast<int>(vp.x), static_cast<int>(vp.y), static_cast<int>(vp.width), static_cast<int>(vp.height));
    BeginMode3D(cam);
    DrawCylinder({0, -0.58f, 0}, 0.92f, 0.98f, 0.08f, 18, Color{30, 42, 54, 220});
    Color p = it.primaryCol;
    Color a = it.accentCol;
    switch (it.shape) {
        case ShopShape::Helmet:
            DrawSphereEx({0, 0.06f, 0}, 0.52f, 10, 14, p);
            DrawBoxW({0, 0.02f, 0.44f}, {0.36f, 0.14f, 0.18f}, a);
            break;
        case ShopShape::Vest:
            DrawBoxW({0, 0.02f, 0}, {0.72f, 0.86f, 0.36f}, p);
            DrawBoxW({0, 0.08f, 0.21f}, {0.48f, 0.42f, 0.08f}, a);
            break;
        case ShopShape::Backpack:
            DrawBoxW({0, 0.0f, 0}, {0.66f, 0.92f, 0.42f}, p);
            DrawBoxW({0, -0.14f, 0.24f}, {0.48f, 0.42f, 0.14f}, a);
            break;
        case ShopShape::VehicleCar:
        case ShopShape::VehicleTruck:
        case ShopShape::VehicleBus:
            DrawBoxW({0, -0.12f, 0}, {0.78f, 0.38f, 1.55f}, p);
            DrawBoxW({0, 0.22f, -0.05f}, {0.68f, 0.36f, (it.shape == ShopShape::VehicleBus) ? 1.42f : 0.82f}, a);
            DrawCylinderEx({-0.42f, -0.34f,  0.48f}, {-0.30f, -0.34f,  0.48f}, 0.18f, 0.18f, 10, Color{24,28,32,255});
            DrawCylinderEx({ 0.30f, -0.34f,  0.48f}, { 0.42f, -0.34f,  0.48f}, 0.18f, 0.18f, 10, Color{24,28,32,255});
            DrawCylinderEx({-0.42f, -0.34f, -0.48f}, {-0.30f, -0.34f, -0.48f}, 0.18f, 0.18f, 10, Color{24,28,32,255});
            DrawCylinderEx({ 0.30f, -0.34f, -0.48f}, { 0.42f, -0.34f, -0.48f}, 0.18f, 0.18f, 10, Color{24,28,32,255});
            break;
        case ShopShape::DecorFlag:
            DrawCylinderEx({-0.35f, -0.55f, 0}, {-0.35f, 0.72f, 0}, 0.04f, 0.04f, 8, a);
            DrawBoxW({0.18f, 0.50f, 0}, {1.0f, 0.28f, 0.04f}, p);
            DrawBoxW({0.18f, 0.22f, 0}, {1.0f, 0.28f, 0.04f}, a);
            break;
        default:
            DrawBoxW({0, -0.05f, 0}, {0.78f, 0.56f, 0.54f}, p);
            DrawBoxW({0, 0.24f, 0}, {0.82f, 0.08f, 0.58f}, a);
            break;
    }
    EndMode3D();
    EndScissorMode();
    lf::ui::DrawTextU("3D ПЕРЕГЛЯД (тягніть / колесо)", static_cast<int>(vp.x + 10), static_cast<int>(vp.y + 8), 11, kCyan);
}

std::vector<const ShopItem*> ShopSystemV30::GetFilteredItems() const {
    std::vector<const ShopItem*> out;
    for (const auto& it : catalog_) {
        if (section_ == ShopSection::NewArrivals && !it.isNew) continue;
        if (section_ == ShopSection::Popular && !it.isPopular) continue;
        if (section_ == ShopSection::Owned && !IsOwned(it.id)) continue;
        if (section_ == ShopSection::Collections && !activeCollection_.empty() && activeCollection_ != it.collection) continue;
        if (filterCat_ != ShopCategory::All && it.category != filterCat_) continue;
        if (!searchQuery_.empty()) {
            std::string q = ToLower(searchQuery_);
            if (ToLower(it.name).find(q) == std::string::npos && ToLower(it.description).find(q) == std::string::npos) continue;
        }
        out.push_back(&it);
    }
    std::sort(out.begin(), out.end(), [&](const ShopItem* a, const ShopItem* b) {
        if (sortMode_ == 1) return a->price < b->price;
        if (sortMode_ == 2) return a->price > b->price;
        if (sortMode_ == 3) return a->name < b->name;
        if (sortMode_ == 4) return static_cast<int>(a->rarity) > static_cast<int>(b->rarity);
        if (a->isPopular != b->isPopular) return a->isPopular;
        return a->price < b->price;
    });
    return out;
}

void ShopSystemV30::Draw(int viewW, int viewH,
                         lf::core::PlayerProfile& profile,
                         int& playerCredits,
                         lf::inventory::InventorySystemV29& inventory,
                         bool& outRequestBack,
                         bool& outRequestWeaponShop,
                         bool& outProfileChanged) {
    outRequestBack = false;
    outRequestWeaponShop = false;
    outProfileChanged = false;

    const float dt = std::min(0.05f, GetFrameTime());
    openAnim_ = std::min(1.0f, openAnim_ + dt * 6.0f);
    pageAnim_ = std::min(1.0f, pageAnim_ + dt * 7.0f);
    if (!draggingPreview_) previewYaw_ += dt * 22.0f;

    const int balance = std::max(playerCredits, profile.savedCredits);
    playerCredits = balance;
    profile.savedCredits = balance;

    const int panelW = std::min(1220, viewW - 36);
    const int panelH = std::min(620, viewH - 86);
    const int px = (viewW - panelW) / 2;
    const int py = std::max(68, (viewH - panelH) / 2);

    const float ease = 1.0f - (1.0f - openAnim_) * (1.0f - openAnim_);
    rlPushMatrix();
    rlTranslatef(0.0f, (1.0f - ease) * 24.0f, 0.0f);

    DrawRectangleRounded({static_cast<float>(px), static_cast<float>(py), static_cast<float>(panelW), static_cast<float>(panelH)}, 0.02f, 8, kBgPanel);
    DrawRectangleRoundedLinesEx({static_cast<float>(px), static_cast<float>(py), static_cast<float>(panelW), static_cast<float>(panelH)}, 0.02f, 8, 1.5f, kGoldDim);

    // Header
    lf::ui::DrawTextU("МАГАЗИН FRONTLINE  //  ЕКОНОМІКА", px + 22, py + 14, 24, kGold);
    lf::ui::DrawTextU(TextFormat("БАЛАНС: $%d   (лише внутрішньоігрова валюта, без донатів)", balance), px + 22, py + 42, 13, kGreen);

    if (DrawShopBtn({static_cast<float>(px + panelW - 306), static_cast<float>(py + 14), 168, 34},
                    "ЗБРОЙОВИЙ МАГАЗИН", kBgCard, kCardHover, kCyan, 12)) {
        outRequestWeaponShop = true;
    }
    if (DrawShopBtn({static_cast<float>(px + panelW - 126), static_cast<float>(py + 14), 104, 34},
                    "НАЗАД", kBgCard, kCardHover, kGold, 14)) {
        Save();
        outRequestBack = true;
    }

    // Section tabs
    static constexpr const char* kSections[6] = {"КАТАЛОГ", "НОВИНКИ", "ПОПУЛЯРНЕ", "КОЛЕКЦІЇ", "ПРИДБАНЕ", "ІСТОРІЯ"};
    float tx = static_cast<float>(px + 20);
    float ty = static_cast<float>(py + 68);
    float tw = (static_cast<float>(panelW - 40) - 30.0f) / 6.0f;
    for (int i = 0; i < 6; ++i) {
        bool sel = (static_cast<int>(section_) == i);
        if (DrawShopBtn({tx + i * (tw + 6), ty, tw, 34}, kSections[i],
                        sel ? Color{118, 84, 28, 245} : kBgCard, kCardHover,
                        sel ? kGold : Color{72, 92, 108, 170}, 13)) {
            section_ = static_cast<ShopSection>(i);
            pageAnim_ = 0.0f;
            detailItemId_.clear();
        }
    }

    const float contentY = ty + 44.0f;
    if (section_ == ShopSection::History) {
        // Transaction history view
        float hy = contentY;
        DrawRectangle(px + 20, static_cast<int>(hy), panelW - 40, panelH - 150, Color{12, 18, 26, 238});
        DrawRectangleLines(px + 20, static_cast<int>(hy), panelW - 40, panelH - 150, Color{72, 92, 108, 180});
        if (history_.empty()) {
            lf::ui::DrawTextU("Історія транзакцій поки порожня. Валюта нараховується за бої та завдання.", px + 40, static_cast<int>(hy + 26), 15, kMuted);
        } else {
            int maxShow = std::min(static_cast<int>(history_.size()), 12);
            for (int i = 0; i < maxShow; ++i) {
                const auto& h = history_[i];
                int ry = static_cast<int>(hy + 10 + i * 36);
                DrawRectangle(px + 30, ry, panelW - 60, 32, (i % 2 == 0) ? kBgCard : Color{14, 22, 30, 235});
                lf::ui::DrawTextU(h.txId.c_str(), px + 42, ry + 8, 13, kGold);
                lf::ui::DrawTextU(h.kind.c_str(), px + 130, ry + 8, 13, h.delta < 0 ? kCyan : kGreen);
                lf::ui::DrawTextU(h.itemName.c_str(), px + 240, ry + 8, 14, RAYWHITE);
                lf::ui::DrawTextU(TextFormat("%s$%d   →   $%d", h.delta >= 0 ? "+" : "-", std::abs(h.delta), h.balanceAfter),
                                  px + panelW - 240, ry + 8, 14, h.delta >= 0 ? kGreen : kGold);
            }
        }
    } else {
        // Catalog / New / Popular / Collections / Owned
        const float leftW = static_cast<float>(panelW - 400);
        float ly = contentY;

        // Collections quick chips when in Collections tab
        if (section_ == ShopSection::Collections) {
            static constexpr const char* kCols[4] = {"Армійський стандарт", "Нічна операція", "Міський патруль", "Цивільний автопарк"};
            float cw = (leftW - 18.0f) / 4.0f;
            for (int i = 0; i < 4; ++i) {
                bool sel = (activeCollection_ == kCols[i]);
                if (DrawShopBtn({tx + i * (cw + 6), ly, cw, 28}, kCols[i],
                                sel ? Color{26, 62, 82, 245} : kBgCard, kCardHover,
                                sel ? kCyan : Color{72, 92, 108, 160}, 11)) {
                    activeCollection_ = sel ? "" : kCols[i];
                }
            }
            ly += 34.0f;
        }

        // Category filters
        static constexpr const char* kCats[6] = {"Усі", "Одяг", "Аксес.", "Споряд.", "Транспорт", "Декор"};
        float catW = (leftW - 25.0f) / 6.0f;
        for (int ci = 0; ci < 6; ++ci) {
            bool sel = (static_cast<int>(filterCat_) == ci);
            if (DrawShopBtn({tx + ci * (catW + 5), ly, catW, 28}, kCats[ci],
                            sel ? Color{118, 84, 28, 245} : kBgCard, kCardHover,
                            sel ? kGold : Color{72, 92, 108, 160}, 12)) {
                filterCat_ = static_cast<ShopCategory>(ci);
            }
        }
        ly += 34.0f;

        // Search & Sort row
        Rectangle sBox{tx, ly, leftW - 166.0f, 30.0f};
        if (CheckCollisionPointRec(lf::ui::UiSystemV32::GetMousePos(), sBox) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) editingSearch_ = true;
        else if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) editingSearch_ = false;
        DrawRectangleRec(sBox, editingSearch_ ? Color{26, 42, 56, 255} : kBgCard);
        DrawRectangleLinesEx(sBox, 1.2f, editingSearch_ ? kCyan : Color{72, 92, 108, 170});
        lf::ui::DrawTextU(searchQuery_.empty() ? "Пошук товару..." : searchQuery_.c_str(),
                          static_cast<int>(sBox.x + 10), static_cast<int>(sBox.y + 7), 13,
                          searchQuery_.empty() ? kMuted : RAYWHITE);
        if (editingSearch_) {
            int ch = GetCharPressed();
            while (ch > 0) {
                if (ch >= 32 && ch <= 125 && searchQuery_.size() < 20) searchQuery_.push_back(static_cast<char>(ch));
                ch = GetCharPressed();
            }
            if (IsKeyPressed(KEY_BACKSPACE) && !searchQuery_.empty()) searchQuery_.pop_back();
        }
        static constexpr const char* kSortLabels[5] = {"Сорт: Попул.", "Сорт: Дешевші", "Сорт: Дорожчі", "Сорт: Назва", "Сорт: Рідкість"};
        if (DrawShopBtn({tx + leftW - 158.0f, ly, 158.0f, 30.0f}, kSortLabels[sortMode_ % 5],
                        kBgCard, kCardHover, kCyan, 12)) {
            sortMode_ = (sortMode_ + 1) % 5;
        }
        ly += 38.0f;

        // Product cards grid (4x3 visible)
        auto items = GetFilteredItems();
        const int cols = 4;
        const float cardW = (leftW - (cols - 1) * 8.0f) / cols;
        const float cardH = 122.0f;
        int maxCards = std::min(static_cast<int>(items.size()), 12);
        for (int i = 0; i < maxCards; ++i) {
            const auto* it = items[i];
            int c = i % cols;
            int r = i / cols;
            Rectangle cr{tx + c * (cardW + 8), ly + r * (cardH + 8), cardW, cardH};
            bool owned = IsOwned(it->id);
            bool sel = (selectedItemId_ == it->id);
            bool hover = CheckCollisionPointRec(lf::ui::UiSystemV32::GetMousePos(), cr);
            DrawRectangleRounded(cr, 0.10f, 6, sel ? Color{34, 52, 66, 250} : (hover ? kCardHover : kBgCard));
            DrawRectangleRoundedLinesEx(cr, 0.10f, 6, sel ? 2.0f : 1.0f,
                                        owned ? kGreen : GetRarityColor(it->rarity));
            DrawItemIcon(*it, static_cast<int>(cr.x + (cr.width - 54) * 0.5f), static_cast<int>(cr.y + 8), 54);
            lf::ui::DrawTextU(it->name.c_str(), static_cast<int>(cr.x + 8), static_cast<int>(cr.y + 66), 12, RAYWHITE);
            if (owned) {
                lf::ui::DrawTextU("ПРИДБАНО", static_cast<int>(cr.x + 8), static_cast<int>(cr.y + 92), 12, kGreen);
            } else {
                lf::ui::DrawTextU(TextFormat("$%d", it->price), static_cast<int>(cr.x + 8), static_cast<int>(cr.y + 92), 15, kGold);
            }
            if (it->isNew) {
                lf::ui::DrawTextU("NEW", static_cast<int>(cr.x + cr.width - 34), static_cast<int>(cr.y + 6), 10, kCyan);
            }
            if (hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                selectedItemId_ = it->id;
                detailItemId_ = it->id;
            }
        }

        // Right column: Interactive 3D Preview + Dedicated Product Detail Panel
        const float prX = tx + leftW + 20.0f;
        const float prW = static_cast<float>(panelW) - (prX - px) - 20.0f;
        const ShopItem* selIt = nullptr;
        for (const auto& c : catalog_) if (c.id == selectedItemId_) { selIt = &c; break; }
        if (selIt) {
            Rectangle vp{prX, contentY, prW, 212.0f};
            Vector2 mp = lf::ui::UiSystemV32::GetMousePos();
            if (CheckCollisionPointRec(mp, vp)) {
                float wheel = GetMouseWheelMove();
                if (std::fabs(wheel) > 0.01f) previewZoom_ = std::clamp(previewZoom_ - wheel * 0.25f, 1.6f, 4.8f);
                if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) { draggingPreview_ = true; lastMouse_ = mp; }
            }
            if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) draggingPreview_ = false;
            if (draggingPreview_) {
                previewYaw_ += (mp.x - lastMouse_.x) * 0.7f;
                previewPitch_ = std::clamp(previewPitch_ + (mp.y - lastMouse_.y) * 0.5f, -35.0f, 55.0f);
                lastMouse_ = mp;
            }
            Draw3DPreview(vp, *selIt);
            float dy = contentY + 224.0f;
            lf::ui::DrawTextU(selIt->name.c_str(), static_cast<int>(prX), static_cast<int>(dy), 18, RAYWHITE);
            dy += 24;
            lf::ui::DrawTextU(TextFormat("%s • %s • %s", GetCategoryName(selIt->category), GetRarityName(selIt->rarity), selIt->collection),
                              static_cast<int>(prX), static_cast<int>(dy), 11, GetRarityColor(selIt->rarity));
            dy += 20;
            DrawRectangle(static_cast<int>(prX), static_cast<int>(dy), static_cast<int>(prW), 72, kBgCard);
            lf::ui::DrawTextU(selIt->description.c_str(), static_cast<int>(prX + 10), static_cast<int>(dy + 8), 12, kMuted);
            lf::ui::DrawTextU(selIt->specs.c_str(), static_cast<int>(prX + 10), static_cast<int>(dy + 44), 12, kCyan);
            dy += 82;

            bool owned = IsOwned(selIt->id);
            if (!owned || !selIt->uniquePurchase) {
                if (DrawShopBtn({prX, dy, prW, 42}, TextFormat("КУПИТИ ЗА $%d", selIt->price),
                                Color{118, 84, 28, 248}, Color{168, 118, 38, 255}, kGold, 16)) {
                    confirmPurchaseId_ = selIt->id;
                }
            } else {
                DrawRectangleRounded({prX, dy, prW, 42}, 0.16f, 8, Color{28, 62, 42, 235});
                lf::ui::DrawTextU("ВЖЕ ПРИДБАНО", static_cast<int>(prX + (prW - lf::ui::MeasureTextU("ВЖЕ ПРИДБАНО", 15)) * 0.5f), static_cast<int>(dy + 13), 15, kGreen);
            }
            dy += 50;
            if (owned && !selIt->inventoryItemId.empty()) {
                if (DrawShopBtn({prX, dy, prW, 38}, "ВІДПРАВИТИ В ІНВЕНТАР", Color{24, 54, 72, 245}, Color{36, 78, 102, 255}, kCyan, 13)) {
                    if (inventory.AddItemToGrid(selIt->inventoryItemId, 1)) {
                        notice_ = "Предмет відправлено в інвентар!";
                        noticeIsError_ = false;
                        Save();
                    } else {
                        notice_ = "Немає вільного місця в інвентарі!";
                        noticeIsError_ = true;
                    }
                }
            }
        }
    }

    // Notice line
    if (!notice_.empty()) {
        lf::ui::DrawTextU(notice_.c_str(), px + 22, py + panelH - 28, 13, noticeIsError_ ? kRedErr : kGreen);
    }

    // Purchase Confirmation Modal
    if (!confirmPurchaseId_.empty()) {
        const ShopItem* cit = nullptr;
        for (const auto& c : catalog_) if (c.id == confirmPurchaseId_) { cit = &c; break; }
        if (cit) {
            DrawRectangle(px, py, panelW, panelH, Color{0, 0, 0, 165});
            Rectangle modal{static_cast<float>(px + (panelW - 440) / 2), static_cast<float>(py + (panelH - 210) / 2), 440, 210};
            DrawRectangleRounded(modal, 0.08f, 10, Color{16, 24, 34, 252});
            DrawRectangleRoundedLinesEx(modal, 0.08f, 10, 2.0f, kGold);
            lf::ui::DrawTextU("ПІДТВЕРДЖЕННЯ ПОКУПКИ", static_cast<int>(modal.x + 28), static_cast<int>(modal.y + 22), 18, kGold);
            lf::ui::DrawTextU(cit->name.c_str(), static_cast<int>(modal.x + 28), static_cast<int>(modal.y + 62), 17, RAYWHITE);
            lf::ui::DrawTextU(TextFormat("Ціна: $%d   •   Залишок після покупки: $%d", cit->price, balance - cit->price),
                              static_cast<int>(modal.x + 28), static_cast<int>(modal.y + 92), 13, (balance >= cit->price) ? kGreen : kRedErr);
            if (DrawShopBtn({modal.x + 28, modal.y + 138, 182, 42}, "ПІДТВЕРДИТИ", Color{32, 92, 54, 248}, Color{44, 128, 72, 255}, kGreen, 15)) {
                std::string msg;
                bool ok = PurchaseItem(cit->id, profile, playerCredits, msg);
                notice_ = msg;
                noticeIsError_ = !ok;
                if (ok) {
                    outProfileChanged = true;
                    if (!cit->inventoryItemId.empty()) {
                        inventory.AddItemToGrid(cit->inventoryItemId, 1);
                    }
                }
                confirmPurchaseId_.clear();
            }
            if (DrawShopBtn({modal.x + 230, modal.y + 138, 182, 42}, "СКАСУВАТИ", Color{92, 32, 32, 248}, Color{132, 44, 42, 255}, kRedErr, 15)) {
                confirmPurchaseId_.clear();
            }
        }
    }

    rlPopMatrix();
}

const char* ShopSystemV30::GetCategoryName(ShopCategory c) {
    switch (c) {
        case ShopCategory::All:         return "Усі";
        case ShopCategory::Clothing:    return "Одяг";
        case ShopCategory::Accessories: return "Аксесуари";
        case ShopCategory::Gear:        return "Спорядження";
        case ShopCategory::Vehicles:    return "Транспорт";
        case ShopCategory::Decor:       return "Декор";
    }
    return "Усі";
}

const char* ShopSystemV30::GetRarityName(ShopRarity r) {
    switch (r) {
        case ShopRarity::Common:   return "Звичайний";
        case ShopRarity::Uncommon: return "Незвичайний";
        case ShopRarity::Rare:     return "Рідкісний";
        case ShopRarity::Epic:     return "Епічний";
    }
    return "Звичайний";
}

Color ShopSystemV30::GetRarityColor(ShopRarity r) {
    switch (r) {
        case ShopRarity::Common:   return Color{150, 164, 174, 220};
        case ShopRarity::Uncommon: return Color{86, 214, 128, 240};
        case ShopRarity::Rare:     return Color{88, 198, 232, 245};
        case ShopRarity::Epic:     return Color{245, 198, 86, 255};
    }
    return Color{150, 164, 174, 220};
}

} // namespace lf::shop
