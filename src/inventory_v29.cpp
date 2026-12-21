#include "inventory_v29.hpp"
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

namespace lf::inventory {

using json = nlohmann::json;

namespace {

constexpr Color kBgPanel   {10, 16, 24, 244};
constexpr Color kBgCard    {16, 24, 34, 238};
constexpr Color kSlotBg    {22, 32, 42, 235};
constexpr Color kSlotHover {36, 52, 66, 245};
constexpr Color kGold      {245, 198, 86, 255};
constexpr Color kGoldDim   {168, 132, 54, 210};
constexpr Color kCyan      {88, 198, 232, 255};
constexpr Color kGreen     {86, 214, 128, 255};
constexpr Color kMuted     {154, 168, 178, 230};

std::string ToLowerAscii(std::string s) {
    for (char& ch : s) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return s;
}

bool DrawInvBtn(Rectangle r, const char* txt, Color base, Color hov, Color border, int fontSize = 14) {
    bool hover = CheckCollisionPointRec(lf::ui::UiSystemV32::GetMousePos(), r);
    DrawRectangleRounded(r, 0.16f, 8, hover ? hov : base);
    DrawRectangleRoundedLinesEx(r, 0.16f, 8, 1.4f, hover ? border : Fade(border, 0.65f));
    int tw = lf::ui::MeasureTextU(txt, fontSize);
    lf::ui::DrawTextU(txt, static_cast<int>(r.x + (r.width - tw) * 0.5f),
                      static_cast<int>(r.y + (r.height - fontSize) * 0.5f), fontSize, RAYWHITE);
    return hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

void DrawRotBox(Vector3 center, Vector3 size, Color col) {
    DrawCubeV(center, size, col);
    DrawCubeWires(center, size.x, size.y, size.z, Color{18, 22, 26, 120});
}

} // namespace

InventorySystemV29::InventorySystemV29() {
    BuildCatalog();
    PopulateDefaults();
    if (!Load()) {
        Save();
    }
    loaded_ = true;
}

void InventorySystemV29::BuildCatalog() {
    catalog_ = {
        // Clothing (Одяг)
        {"fast_highcut", "Шолом FAST High-Cut", ItemCategory::Clothing, ItemRarity::Rare, EquipSlot::Helmet, PreviewShape::Helmet, {78,92,72,255}, {210,185,112,255}, 1.4f, 1, 18, 0, 0, "fast_highcut", "Легкий балістичний шолом із бічними рейками та кріпленням ПНБ."},
        {"mich_olive", "Шолом MICH-2000 (Олива)", ItemCategory::Clothing, ItemRarity::Uncommon, EquipSlot::Helmet, PreviewShape::Helmet, {64,78,60,255}, {140,150,122,255}, 1.6f, 1, 16, 0, 0, "mich_olive", "Класичний армійський шолом підвищеного захисту вух."},
        {"urban_helmet", "Шолом Urban Slate", ItemCategory::Clothing, ItemRarity::Rare, EquipSlot::Helmet, PreviewShape::Helmet, {62,72,84,255}, {92,198,238,255}, 1.5f, 1, 19, 0, 1, "urban_helmet", "Матова міська версія шолома для забудови."},
        {"combat_jacket", "Куртка Pixel UA", ItemCategory::Clothing, ItemRarity::Common, EquipSlot::Vest, PreviewShape::Jacket, {84,96,70,255}, {162,150,104,255}, 1.2f, 1, 4, 2, 0, "combat_jacket", "Всесезонна польова куртка зі зносостійкої тканини ріпстоп."},
        {"desert_boots", "Берці Desert Tan", ItemCategory::Clothing, ItemRarity::Uncommon, EquipSlot::Gloves, PreviewShape::Boots, {168,144,102,255}, {108,86,58,255}, 1.3f, 1, 2, 1, 2, "desert_boots", "Полегшене тактичне взуття з амортизуючою підошвою."},

        // Gear (Спорядження)
        {"plate_carrier", "Плитоноска Plate Carrier", ItemCategory::Gear, ItemRarity::Epic, EquipSlot::Vest, PreviewShape::Vest, {82,92,70,255}, {235,194,84,255}, 6.2f, 1, 36, 4, 0, "plate_carrier", "Модульний бронежилет із керамічними плитами 4 класу."},
        {"heavy_vest", "Важкий жилет Osprey", ItemCategory::Gear, ItemRarity::Epic, EquipSlot::Vest, PreviewShape::Vest, {58,64,70,255}, {225,112,78,255}, 8.8f, 1, 48, 3, 1, "heavy_vest", "Посилений протиосколковий жилет для штурмових груп."},
        {"assault_20l", "Рюкзак Assault 20L", ItemCategory::Gear, ItemRarity::Uncommon, EquipSlot::Backpack, PreviewShape::Backpack, {86,90,68,255}, {182,164,116,255}, 1.5f, 1, 2, 12, 0, "assault_20l", "Компактний штурмовий рюкзак із системою MOLLE."},
        {"raid_45l", "Рюкзак Raid 45L", ItemCategory::Gear, ItemRarity::Rare, EquipSlot::Backpack, PreviewShape::Backpack, {62,74,58,255}, {122,196,136,255}, 2.4f, 1, 4, 24, 2, "raid_45l", "Місткий рейдовий рюкзак для тривалих операцій."},
        {"rifle_mag_3x", "Підсумок під 3 магазини", ItemCategory::Gear, ItemRarity::Common, EquipSlot::Pouch, PreviewShape::Pouch, {88,92,72,255}, {198,178,120,255}, 0.6f, 2, 1, 4, -1, "rifle_mag_3x", "Швидкодоступний підсумок під автоматні магазини 5.45/5.56."},
        {"tactical_gloves", "Тактичні рукавиці", ItemCategory::Gear, ItemRarity::Common, EquipSlot::Gloves, PreviewShape::Gloves, {68,72,64,255}, {186,162,118,255}, 0.3f, 2, 2, 0, -1, "tactical_gloves", "Захист кісточок із покращеним зчепленням."},

        // Accessories (Аксесуари)
        {"flipped_up", "Окуляри / ПНБ PVS-14", ItemCategory::Accessories, ItemRarity::Rare, EquipSlot::Goggles, PreviewShape::Goggles, {48,58,64,255}, {88,228,154,255}, 0.45f, 1, 2, 0, 3, "flipped_up", "Тактичні окуляри з модулем нічного бачення."},
        {"night_ops_nvg", "Бінокулярний ПНБ Night Ops", ItemCategory::Accessories, ItemRarity::Epic, EquipSlot::Goggles, PreviewShape::Goggles, {36,44,48,255}, {92,245,190,255}, 0.65f, 1, 3, 0, 3, "night_ops_nvg", "Двоканальний ПНБ із високою контрастністю у темряві."},
        {"tac_radio", "Цифрова рація Motorola", ItemCategory::Accessories, ItemRarity::Uncommon, EquipSlot::Accessory, PreviewShape::Radio, {44,50,56,255}, {245,186,74,255}, 0.4f, 1, 0, 0, -1, "", "Захищений зв'язок загону з антеною підвищеної дальності."},
        {"binoculars", "Бінокль польовий 8×42", ItemCategory::Accessories, ItemRarity::Uncommon, EquipSlot::Accessory, PreviewShape::Binoculars, {52,62,56,255}, {112,202,240,255}, 0.7f, 1, 0, 0, -1, "", "Оптична розвідка й визначення відстані до цілей."},
        {"compass_mil", "Тактичний компас", ItemCategory::Accessories, ItemRarity::Common, EquipSlot::Accessory, PreviewShape::Compass, {76,84,68,255}, {235,88,78,255}, 0.18f, 1, 0, 0, -1, "", "Люмінесцентний компас для орієнтування на місцевості."},

        // Tools (Інструменти)
        {"field_medkit", "Індивідуальна аптечка IFAK", ItemCategory::Tools, ItemRarity::Uncommon, EquipSlot::Tool, PreviewShape::Medkit, {168,54,48,255}, {242,242,242,255}, 0.75f, 3, 0, 0, -1, "", "Турнікет, бандаж і гемостатик для швидкої допомоги."},
        {"repair_wrench", "Набір ключів / ремонт", ItemCategory::Tools, ItemRarity::Common, EquipSlot::Tool, PreviewShape::Wrench, {136,146,154,255}, {240,164,62,255}, 1.8f, 2, 0, 0, -1, "", "Універсальний інструмент для польового ремонту транспорту."},
        {"tac_flashlight", "Тактичний ліхтар", ItemCategory::Tools, ItemRarity::Common, EquipSlot::Tool, PreviewShape::Flashlight, {46,52,58,255}, {255,232,148,255}, 0.35f, 2, 0, 0, -1, "", "Яскравий LED-ліхтар для інтер'єрів та нічних рейдів."},
        {"canteen_water", "Фляга армійська 1Л", ItemCategory::Tools, ItemRarity::Common, EquipSlot::Tool, PreviewShape::Canteen, {74,92,68,255}, {148,176,128,255}, 0.95f, 2, 0, 0, -1, "", "Металева фляга для відновлення витривалості."},

        // Resources (Ресурси)
        {"ammo_crate", "Ящик патронів 5.45 мм", ItemCategory::Resources, ItemRarity::Uncommon, EquipSlot::None, PreviewShape::Crate, {78,94,64,255}, {225,192,76,255}, 3.2f, 10, 0, 0, -1, "", "Резервний боєкомплект для автоматів і кулеметів."},
        {"drone_battery", "Акумулятор для дрона", ItemCategory::Resources, ItemRarity::Rare, EquipSlot::None, PreviewShape::Battery, {48,58,74,255}, {92,208,242,255}, 0.85f, 6, 0, 0, -1, "", "Високоємна LiPo-батарея для подовження польоту БПЛА."},
        {"fuel_jerrycan", "Каністра пального 10Л", ItemCategory::Resources, ItemRarity::Common, EquipSlot::None, PreviewShape::FuelCan, {146,48,42,255}, {245,198,86,255}, 7.5f, 4, 0, 0, -1, "", "Запас пального для цивільної та службової техніки."},
        {"scrap_metal", "Комплект запчастин", ItemCategory::Resources, ItemRarity::Common, EquipSlot::None, PreviewShape::Crate, {98,108,118,255}, {182,192,204,255}, 2.1f, 20, 0, 0, -1, "", "Металеві кріплення та деталі для ремонту й крафту."}
    };
}

void InventorySystemV29::PopulateDefaults() {
    for (auto& s : grid_) s.Clear();
    equipped_[static_cast<int>(EquipSlot::Helmet)]    = "fast_highcut";
    equipped_[static_cast<int>(EquipSlot::Vest)]      = "plate_carrier";
    equipped_[static_cast<int>(EquipSlot::Backpack)]  = "assault_20l";
    equipped_[static_cast<int>(EquipSlot::Goggles)]   = "flipped_up";
    equipped_[static_cast<int>(EquipSlot::Pouch)]     = "rifle_mag_3x";
    equipped_[static_cast<int>(EquipSlot::Gloves)]    = "tactical_gloves";
    equipped_[static_cast<int>(EquipSlot::Tool)]      = "field_medkit";
    equipped_[static_cast<int>(EquipSlot::Accessory)] = "tac_radio";

    const std::pair<const char*, int> starter[] = {
        {"mich_olive", 1}, {"urban_helmet", 1}, {"heavy_vest", 1}, {"raid_45l", 1},
        {"combat_jacket", 1}, {"desert_boots", 1}, {"night_ops_nvg", 1}, {"binoculars", 1},
        {"compass_mil", 1}, {"repair_wrench", 1}, {"tac_flashlight", 1}, {"canteen_water", 1},
        {"ammo_crate", 3}, {"drone_battery", 2}, {"fuel_jerrycan", 1}, {"scrap_metal", 4}
    };
    for (size_t i = 0; i < sizeof(starter) / sizeof(starter[0]) && i < kGridSize; ++i) {
        grid_[i].itemId = starter[i].first;
        grid_[i].qty = starter[i].second;
    }
    selectedGridIdx_ = 0;
}

const ItemDef* InventorySystemV29::FindItem(const std::string& id) const {
    if (id.empty()) return nullptr;
    for (const auto& it : catalog_) {
        if (it.id == id) return &it;
    }
    return nullptr;
}

float InventorySystemV29::GetTotalWeight() const {
    float sum = 0.0f;
    for (const auto& s : grid_) {
        if (const auto* d = FindItem(s.itemId)) sum += d->weightKg * s.qty;
    }
    for (const auto& eid : equipped_) {
        if (const auto* d = FindItem(eid)) sum += d->weightKg;
    }
    return sum;
}

void InventorySystemV29::OnOpen() {
    openAnim_ = 0.0f;
    editingSearch_ = false;
    draggingGridIdx_ = -1;
    draggingEquipIdx_ = -1;
}

void InventorySystemV29::OnClose() {
    editingSearch_ = false;
    draggingGridIdx_ = -1;
    draggingEquipIdx_ = -1;
    Save();
}

void InventorySystemV29::SyncEquippedToProfile(EquipSlot slot, const ItemDef* def, lf::core::PlayerProfile& profile) {
    if (!def) return;
    if (def->gearPresetHint >= 0) profile.gearPreset = def->gearPresetHint;
    switch (slot) {
        case EquipSlot::Helmet:   profile.customHelmetId = def->id; break;
        case EquipSlot::Vest:     profile.customVestId = def->id; break;
        case EquipSlot::Backpack: profile.customBackpackId = def->id; break;
        case EquipSlot::Goggles:  profile.customGogglesId = def->id; break;
        case EquipSlot::Pouch:    profile.customPouchId = def->id; break;
        case EquipSlot::Gloves:   profile.customGlovesId = def->id; break;
        default: break;
    }
}

bool InventorySystemV29::MoveOrSwap(int fromIdx, int toIdx) {
    if (fromIdx < 0 || fromIdx >= kGridSize || toIdx < 0 || toIdx >= kGridSize || fromIdx == toIdx) return false;
    auto& a = grid_[fromIdx];
    auto& b = grid_[toIdx];
    if (a.IsEmpty()) return false;
    if (!b.IsEmpty() && a.itemId == b.itemId) {
        const auto* d = FindItem(a.itemId);
        int maxS = d ? d->maxStack : 1;
        int canMove = std::min(a.qty, maxS - b.qty);
        if (canMove > 0) {
            b.qty += canMove;
            a.qty -= canMove;
            if (a.qty <= 0) a.Clear();
        } else {
            std::swap(a, b);
        }
    } else {
        std::swap(a, b);
    }
    moveFlash_ = 1.0f;
    moveFlashSlot_ = toIdx;
    selectedGridIdx_ = toIdx;
    selectedEquipIdx_ = -1;
    Save();
    return true;
}

bool InventorySystemV29::EquipFromGrid(int gridIdx, lf::core::PlayerProfile& profile) {
    if (gridIdx < 0 || gridIdx >= kGridSize) return false;
    auto& slot = grid_[gridIdx];
    const auto* def = FindItem(slot.itemId);
    if (!def || def->equipSlot == EquipSlot::None) {
        statusNotice_ = "Цей предмет є ресурсом і не екіпірується в слот.";
        return false;
    }
    int eIdx = static_cast<int>(def->equipSlot);
    std::string prevId = equipped_[eIdx];
    equipped_[eIdx] = def->id;
    SyncEquippedToProfile(def->equipSlot, def, profile);
    slot.qty -= 1;
    if (slot.qty <= 0) slot.Clear();
    if (!prevId.empty()) {
        if (slot.IsEmpty()) {
            slot.itemId = prevId;
            slot.qty = 1;
        } else {
            for (auto& g : grid_) {
                if (g.IsEmpty()) { g.itemId = prevId; g.qty = 1; break; }
            }
        }
    }
    moveFlash_ = 1.0f;
    moveFlashSlot_ = gridIdx;
    selectedEquipIdx_ = eIdx;
    statusNotice_ = "Екіпіровано: " + def->name;
    Save();
    return true;
}

bool InventorySystemV29::UnequipToGrid(EquipSlot slot, lf::core::PlayerProfile& profile) {
    (void)profile;
    int eIdx = static_cast<int>(slot);
    if (eIdx < 0 || eIdx >= kEquipCount || equipped_[eIdx].empty()) return false;
    for (int i = 0; i < kGridSize; ++i) {
        if (grid_[i].IsEmpty()) {
            grid_[i].itemId = equipped_[eIdx];
            grid_[i].qty = 1;
            equipped_[eIdx].clear();
            selectedGridIdx_ = i;
            selectedEquipIdx_ = -1;
            moveFlash_ = 1.0f;
            moveFlashSlot_ = i;
            statusNotice_ = "Знято в інвентар.";
            Save();
            return true;
        }
    }
    statusNotice_ = "Немає вільного місця в сітці інвентарю.";
    return false;
}

bool InventorySystemV29::AddItemToGrid(const std::string& itemId, int qty) {
    if (itemId.empty() || qty <= 0) return false;
    const auto* def = FindItem(itemId);
    int maxS = def ? def->maxStack : 1;
    // Try stacking into existing slot first
    if (maxS > 1) {
        for (auto& s : grid_) {
            if (s.itemId == itemId && s.qty < maxS) {
                int add = std::min(qty, maxS - s.qty);
                s.qty += add;
                qty -= add;
                if (qty <= 0) {
                    statusNotice_ = "Отримано в інвентар: " + (def ? def->name : itemId);
                    Save();
                    return true;
                }
            }
        }
    }
    // Otherwise place in first empty slot
    for (int i = 0; i < kGridSize; ++i) {
        if (grid_[i].IsEmpty()) {
            grid_[i].itemId = itemId;
            grid_[i].qty = std::min(qty, maxS);
            moveFlash_ = 1.0f;
            moveFlashSlot_ = i;
            statusNotice_ = "Отримано в інвентар: " + (def ? def->name : itemId);
            Save();
            return true;
        }
    }
    statusNotice_ = "Немає вільного місця в інвентарі!";
    return false;
}

void InventorySystemV29::SortBy(int mode) {
    sortMode_ = mode % 4;
    std::vector<InvSlot> items;
    for (auto& s : grid_) {
        if (!s.IsEmpty()) items.push_back(s);
        s.Clear();
    }
    std::sort(items.begin(), items.end(), [&](const InvSlot& a, const InvSlot& b) {
        const auto* da = FindItem(a.itemId);
        const auto* db = FindItem(b.itemId);
        if (!da || !db) return a.itemId < b.itemId;
        if (sortMode_ == 0) {
            if (da->category != db->category) return static_cast<int>(da->category) < static_cast<int>(db->category);
            return da->name < db->name;
        }
        if (sortMode_ == 1) {
            if (da->rarity != db->rarity) return static_cast<int>(da->rarity) > static_cast<int>(db->rarity);
            return da->name < db->name;
        }
        if (sortMode_ == 2) return da->name < db->name;
        return da->weightKg > db->weightKg;
    });
    for (size_t i = 0; i < items.size() && i < kGridSize; ++i) grid_[i] = items[i];
    Save();
}

bool InventorySystemV29::MatchesFilter(const InvSlot& s) const {
    if (s.IsEmpty()) return false;
    const auto* def = FindItem(s.itemId);
    if (!def) return false;
    if (filterCat_ != ItemCategory::All && def->category != filterCat_) return false;
    if (!searchQuery_.empty()) {
        std::string q = ToLowerAscii(searchQuery_);
        std::string n = ToLowerAscii(def->name);
        std::string id = ToLowerAscii(def->id);
        if (n.find(q) == std::string::npos && id.find(q) == std::string::npos) return false;
    }
    return true;
}

bool InventorySystemV29::Save(const std::string& path) const {
    try {
        json j;
        j["version"] = 29;
        j["equipped"] = json::array();
        for (const auto& eid : equipped_) j["equipped"].push_back(eid);
        j["grid"] = json::array();
        for (const auto& s : grid_) {
            j["grid"].push_back({{"id", s.itemId}, {"qty", s.qty}});
        }
        std::ofstream out(path);
        if (!out.is_open()) return false;
        out << j.dump(2);
        return true;
    } catch (...) {
        return false;
    }
}

bool InventorySystemV29::Load(const std::string& path) {
    std::ifstream in(path);
    if (!in.is_open()) return false;
    try {
        json j;
        in >> j;
        if (j.contains("equipped") && j["equipped"].is_array()) {
            for (int i = 0; i < kEquipCount && i < static_cast<int>(j["equipped"].size()); ++i) {
                std::string eid = j["equipped"][i].get<std::string>();
                if (eid.empty() || FindItem(eid)) equipped_[i] = eid;
            }
        }
        if (j.contains("grid") && j["grid"].is_array()) {
            for (int i = 0; i < kGridSize && i < static_cast<int>(j["grid"].size()); ++i) {
                std::string id = j["grid"][i].value("id", std::string{});
                int qty = j["grid"][i].value("qty", 0);
                if (!id.empty() && qty > 0 && FindItem(id)) {
                    grid_[i].itemId = id;
                    grid_[i].qty = qty;
                } else {
                    grid_[i].Clear();
                }
            }
        }
        return true;
    } catch (...) {
        return false;
    }
}

void InventorySystemV29::DrawItemIcon(const ItemDef& def, int x, int y, int size) const {
    float cx = x + size * 0.5f;
    float cy = y + size * 0.5f;
    float r = size * 0.34f;
    Color p = def.primaryCol;
    Color a = def.accentCol;

    switch (def.shape) {
        case PreviewShape::Helmet:
            DrawCircle(static_cast<int>(cx), static_cast<int>(cy + 2), r, p);
            DrawRectangle(static_cast<int>(cx - r), static_cast<int>(cy + 2), static_cast<int>(r * 2), static_cast<int>(r * 0.45f), a);
            break;
        case PreviewShape::Vest:
        case PreviewShape::Jacket:
            DrawRectangleRounded({cx - r * 0.85f, cy - r * 0.85f, r * 1.7f, r * 1.7f}, 0.2f, 6, p);
            DrawRectangle(static_cast<int>(cx - r * 0.55f), static_cast<int>(cy - r * 0.2f), static_cast<int>(r * 1.1f), static_cast<int>(r * 0.65f), a);
            break;
        case PreviewShape::Backpack:
            DrawRectangleRounded({cx - r * 0.72f, cy - r * 0.9f, r * 1.44f, r * 1.8f}, 0.28f, 6, p);
            DrawRectangle(static_cast<int>(cx - r * 0.5f), static_cast<int>(cy + r * 0.1f), static_cast<int>(r), static_cast<int>(r * 0.55f), a);
            break;
        case PreviewShape::Goggles:
        case PreviewShape::Binoculars:
            DrawCircle(static_cast<int>(cx - r * 0.45f), static_cast<int>(cy), r * 0.48f, p);
            DrawCircle(static_cast<int>(cx + r * 0.45f), static_cast<int>(cy), r * 0.48f, p);
            DrawCircle(static_cast<int>(cx - r * 0.45f), static_cast<int>(cy), r * 0.28f, a);
            DrawCircle(static_cast<int>(cx + r * 0.45f), static_cast<int>(cy), r * 0.28f, a);
            break;
        case PreviewShape::Medkit:
            DrawRectangleRounded({cx - r * 0.85f, cy - r * 0.7f, r * 1.7f, r * 1.4f}, 0.2f, 6, p);
            DrawRectangle(static_cast<int>(cx - 3), static_cast<int>(cy - r * 0.42f), 6, static_cast<int>(r * 0.84f), a);
            DrawRectangle(static_cast<int>(cx - r * 0.42f), static_cast<int>(cy - 3), static_cast<int>(r * 0.84f), 6, a);
            break;
        case PreviewShape::Radio:
            DrawRectangle(static_cast<int>(cx - r * 0.42f), static_cast<int>(cy - r * 0.45f), static_cast<int>(r * 0.84f), static_cast<int>(r * 1.35f), p);
            DrawLine(static_cast<int>(cx + r * 0.22f), static_cast<int>(cy - r * 0.45f), static_cast<int>(cx + r * 0.22f), static_cast<int>(cy - r * 1.1f), a);
            DrawRectangle(static_cast<int>(cx - r * 0.26f), static_cast<int>(cy - r * 0.22f), static_cast<int>(r * 0.52f), static_cast<int>(r * 0.3f), a);
            break;
        case PreviewShape::FuelCan:
            DrawRectangleRounded({cx - r * 0.65f, cy - r * 0.78f, r * 1.3f, r * 1.56f}, 0.16f, 6, p);
            DrawLine(static_cast<int>(cx - r * 0.4f), static_cast<int>(cy - r * 0.4f), static_cast<int>(cx + r * 0.4f), static_cast<int>(cy + r * 0.4f), a);
            DrawLine(static_cast<int>(cx + r * 0.4f), static_cast<int>(cy - r * 0.4f), static_cast<int>(cx - r * 0.4f), static_cast<int>(cy + r * 0.4f), a);
            break;
        case PreviewShape::Compass:
            DrawCircle(static_cast<int>(cx), static_cast<int>(cy), r * 0.85f, p);
            DrawCircleLines(static_cast<int>(cx), static_cast<int>(cy), r * 0.85f, a);
            DrawTriangle({cx, cy - r * 0.55f}, {cx - 5, cy + 2}, {cx + 5, cy + 2}, a);
            break;
        default:
            DrawRectangleRounded({cx - r * 0.8f, cy - r * 0.65f, r * 1.6f, r * 1.3f}, 0.14f, 6, p);
            DrawRectangle(static_cast<int>(cx - r * 0.8f), static_cast<int>(cy - 3), static_cast<int>(r * 1.6f), 6, a);
            break;
    }
}

void InventorySystemV29::Draw3DPreviewViewport(Rectangle vp, const ItemDef& def) const {
    DrawRectangleRounded(vp, 0.06f, 8, Color{10, 15, 22, 245});
    DrawRectangleRoundedLinesEx(vp, 0.06f, 8, 1.5f, Fade(GetRarityColor(def.rarity), 0.78f));

    // Render interactive 3D object directly inside the clipped region
    const float yr = previewYaw_ * DEG2RAD;
    const float pr = previewPitch_ * DEG2RAD;
    Camera3D cam{};
    cam.position = {
        std::cos(pr) * std::sin(yr) * previewZoom_,
        std::sin(pr) * previewZoom_ + 0.1f,
        std::cos(pr) * std::cos(yr) * previewZoom_
    };
    cam.target = {0.0f, 0.0f, 0.0f};
    cam.up = {0.0f, 1.0f, 0.0f};
    cam.fovy = 38.0f;
    cam.projection = CAMERA_PERSPECTIVE;

    // Fallback subtle tactical pedestal
    DrawCircleGradient(static_cast<int>(vp.x + vp.width * 0.5f), static_cast<int>(vp.y + vp.height * 0.68f),
                       vp.width * 0.34f, Fade(GetRarityColor(def.rarity), 0.16f), Fade(BLACK, 0.0f));

    BeginScissorMode(static_cast<int>(vp.x), static_cast<int>(vp.y), static_cast<int>(vp.width), static_cast<int>(vp.height));
    BeginMode3D(cam);
    DrawCylinder({0, -0.58f, 0}, 0.85f, 0.92f, 0.08f, 18, Color{34, 44, 56, 220});
    Color p = def.primaryCol;
    Color a = def.accentCol;
    switch (def.shape) {
        case PreviewShape::Helmet:
            DrawSphereEx({0, 0.05f, 0}, 0.52f, 10, 14, p);
            DrawRotBox({0, 0.0f, 0.44f}, {0.36f, 0.14f, 0.18f}, a);
            DrawRotBox({0.48f, 0.02f, 0.0f}, {0.10f, 0.12f, 0.45f}, a);
            break;
        case PreviewShape::Vest:
        case PreviewShape::Jacket:
            DrawRotBox({0, 0.02f, 0}, {0.72f, 0.86f, 0.36f}, p);
            DrawRotBox({0, 0.08f, 0.21f}, {0.48f, 0.42f, 0.08f}, a);
            DrawRotBox({-0.28f, 0.48f, 0}, {0.18f, 0.16f, 0.26f}, p);
            DrawRotBox({ 0.28f, 0.48f, 0}, {0.18f, 0.16f, 0.26f}, p);
            break;
        case PreviewShape::Backpack:
            DrawRotBox({0, 0.0f, 0}, {0.66f, 0.92f, 0.42f}, p);
            DrawRotBox({0, -0.14f, 0.24f}, {0.48f, 0.42f, 0.14f}, a);
            DrawRotBox({0, 0.26f, 0.22f}, {0.44f, 0.22f, 0.10f}, p);
            break;
        case PreviewShape::Goggles:
        case PreviewShape::Binoculars:
            DrawCylinderEx({-0.24f, 0, -0.2f}, {-0.24f, 0, 0.35f}, 0.18f, 0.16f, 12, p);
            DrawCylinderEx({ 0.24f, 0, -0.2f}, { 0.24f, 0, 0.35f}, 0.18f, 0.16f, 12, p);
            DrawCylinderEx({-0.24f, 0,  0.34f}, {-0.24f, 0, 0.38f}, 0.14f, 0.14f, 12, a);
            DrawCylinderEx({ 0.24f, 0,  0.34f}, { 0.24f, 0, 0.38f}, 0.14f, 0.14f, 12, a);
            DrawRotBox({0, 0.05f, 0.0f}, {0.26f, 0.10f, 0.16f}, p);
            break;
        case PreviewShape::Medkit:
            DrawRotBox({0, -0.05f, 0}, {0.72f, 0.56f, 0.34f}, p);
            DrawRotBox({0, -0.05f, 0.18f}, {0.10f, 0.32f, 0.04f}, a);
            DrawRotBox({0, -0.05f, 0.18f}, {0.32f, 0.10f, 0.04f}, a);
            break;
        case PreviewShape::Radio:
            DrawRotBox({0, -0.10f, 0}, {0.34f, 0.68f, 0.22f}, p);
            DrawCylinderEx({0.10f, 0.24f, 0}, {0.10f, 0.88f, 0}, 0.03f, 0.02f, 8, a);
            DrawRotBox({0, 0.04f, 0.12f}, {0.22f, 0.16f, 0.03f}, a);
            break;
        case PreviewShape::FuelCan:
            DrawRotBox({0, -0.04f, 0}, {0.52f, 0.78f, 0.28f}, p);
            DrawRotBox({0, 0.42f, 0}, {0.34f, 0.10f, 0.14f}, a);
            DrawCylinderEx({0.14f, 0.36f, 0}, {0.26f, 0.54f, 0}, 0.05f, 0.04f, 8, a);
            break;
        default:
            DrawRotBox({0, -0.08f, 0}, {0.82f, 0.52f, 0.56f}, p);
            DrawRotBox({0, -0.08f, 0.29f}, {0.68f, 0.10f, 0.04f}, a);
            DrawRotBox({0, 0.20f, 0}, {0.86f, 0.08f, 0.60f}, a);
            break;
    }
    EndMode3D();
    EndScissorMode();

    lf::ui::DrawTextU("3D ПЕРЕГЛЯД  (тягніть / колесо миші)", static_cast<int>(vp.x + 12), static_cast<int>(vp.y + 10), 11, kCyan);
}

void InventorySystemV29::Draw(int viewW, int viewH, lf::core::PlayerProfile& profile,
                              bool& outRequestBack, bool& outRequestClassicLoadout) {
    outRequestBack = false;
    outRequestClassicLoadout = false;

    const float dt = std::min(0.05f, GetFrameTime());
    openAnim_ = std::min(1.0f, openAnim_ + dt * 6.0f);
    if (moveFlash_ > 0.0f) moveFlash_ = std::max(0.0f, moveFlash_ - dt * 3.0f);
    if (!draggingPreview_) previewYaw_ += dt * 24.0f;

    const float ease = 1.0f - (1.0f - openAnim_) * (1.0f - openAnim_);
    const int panelW = std::min(1200, viewW - 36);
    const int panelH = std::min(620, viewH - 86);
    const int px = (viewW - panelW) / 2;
    const int py = std::max(68, (viewH - panelH) / 2);

    rlPushMatrix();
    rlTranslatef(0.0f, (1.0f - ease) * 26.0f, 0.0f);

    DrawRectangleRounded({static_cast<float>(px), static_cast<float>(py), static_cast<float>(panelW), static_cast<float>(panelH)}, 0.02f, 8, kBgPanel);
    DrawRectangleRoundedLinesEx({static_cast<float>(px), static_cast<float>(py), static_cast<float>(panelW), static_cast<float>(panelH)}, 0.02f, 8, 1.5f, kGoldDim);

    // Header bar
    lf::ui::DrawTextU("ІНВЕНТАР ТА СПОРЯДЖЕННЯ", px + 22, py + 14, 24, kGold);
    lf::ui::DrawTextU(TextFormat("Вага: %.1f кг   •   Позицій: %d/%d",
                                 GetTotalWeight(), kGridSize, kGridSize),
                      px + 22, py + 42, 13, kCyan);

    if (DrawInvBtn({static_cast<float>(px + panelW - 308), static_cast<float>(py + 14), 170, 34},
                   "ЗБРОЯ / ЛОДАУТ", kBgCard, kSlotHover, kCyan, 13)) {
        outRequestClassicLoadout = true;
    }
    if (DrawInvBtn({static_cast<float>(px + panelW - 126), static_cast<float>(py + 14), 104, 34},
                   "НАЗАД", kBgCard, kSlotHover, kGold, 14)) {
        OnClose();
        outRequestBack = true;
    }

    // Left column: 8 Equipment Slots (appearance & visual gear)
    const float eqX = static_cast<float>(px + 20);
    const float eqW = 248.0f;
    float eqY = static_cast<float>(py + 72);
    lf::ui::DrawTextU("СЛОТИ ПЕРСОНАЖА", static_cast<int>(eqX), static_cast<int>(eqY), 13, kGold);
    eqY += 20;

    for (int i = 0; i < kEquipCount; ++i) {
        Rectangle r{eqX, eqY, eqW, 56};
        const auto* def = FindItem(equipped_[i]);
        bool sel = (selectedEquipIdx_ == i);
        bool hover = CheckCollisionPointRec(lf::ui::UiSystemV32::GetMousePos(), r);
        DrawRectangleRounded(r, 0.12f, 6, sel ? Color{36, 54, 62, 248} : (hover ? kSlotHover : kBgCard));
        DrawRectangleRoundedLinesEx(r, 0.12f, 6, sel ? 2.0f : 1.0f,
                                    def ? GetRarityColor(def->rarity) : Color{72, 92, 108, 170});
        if (def) {
            DrawItemIcon(*def, static_cast<int>(r.x + 6), static_cast<int>(r.y + 6), 44);
            lf::ui::DrawTextU(GetEquipSlotName(static_cast<EquipSlot>(i)), static_cast<int>(r.x + 56), static_cast<int>(r.y + 10), 11, kMuted);
            lf::ui::DrawTextU(def->name.c_str(), static_cast<int>(r.x + 56), static_cast<int>(r.y + 26), 13, RAYWHITE);
        } else {
            lf::ui::DrawTextU(GetEquipSlotName(static_cast<EquipSlot>(i)), static_cast<int>(r.x + 12), static_cast<int>(r.y + 20), 13, kMuted);
        }
        if (hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            selectedEquipIdx_ = i;
            selectedGridIdx_ = -1;
        }
        if (hover && IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) && def) {
            UnequipToGrid(static_cast<EquipSlot>(i), profile);
        }
        eqY += 61.0f;
    }

    // Center column: Categories, Search, Sort & 6x4 Drag-and-Drop Grid
    const float grX = eqX + eqW + 20.0f;
    const float grW = 486.0f;
    float grY = static_cast<float>(py + 72);

    // Category filter tabs
    static constexpr const char* kCatLabels[6] = {"Усі", "Одяг", "Аксес.", "Споряд.", "Інстр.", "Ресурс."};
    const float cw = (grW - 25.0f) / 6.0f;
    for (int ci = 0; ci < 6; ++ci) {
        bool active = (static_cast<int>(filterCat_) == ci);
        if (DrawInvBtn({grX + ci * (cw + 5), grY, cw, 30}, kCatLabels[ci],
                       active ? Color{118, 84, 28, 245} : kBgCard, kSlotHover,
                       active ? kGold : Color{72, 92, 108, 170}, 12)) {
            filterCat_ = static_cast<ItemCategory>(ci);
        }
    }
    grY += 36.0f;

    // Search input & Sort button
    Rectangle searchBox{grX, grY, grW - 148.0f, 32.0f};
    if (CheckCollisionPointRec(lf::ui::UiSystemV32::GetMousePos(), searchBox) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) editingSearch_ = true;
    else if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) editingSearch_ = false;
    DrawRectangleRec(searchBox, editingSearch_ ? Color{26, 42, 56, 255} : kBgCard);
    DrawRectangleLinesEx(searchBox, 1.2f, editingSearch_ ? kCyan : Color{72, 92, 108, 170});
    lf::ui::DrawTextU(searchQuery_.empty() ? "Пошук предмета..." : searchQuery_.c_str(),
                      static_cast<int>(searchBox.x + 10), static_cast<int>(searchBox.y + 8), 14,
                      searchQuery_.empty() ? kMuted : RAYWHITE);
    if (editingSearch_) {
        int ch = GetCharPressed();
        while (ch > 0) {
            if (ch >= 32 && ch <= 125 && searchQuery_.size() < 20) searchQuery_.push_back(static_cast<char>(ch));
            ch = GetCharPressed();
        }
        if (IsKeyPressed(KEY_BACKSPACE) && !searchQuery_.empty()) searchQuery_.pop_back();
    }
    static constexpr const char* kSortNames[4] = {"Сорт: Кат.", "Сорт: Рідк.", "Сорт: Назва", "Сорт: Вага"};
    if (DrawInvBtn({grX + grW - 140.0f, grY, 140.0f, 32.0f}, kSortNames[sortMode_ % 4],
                   kBgCard, kSlotHover, kCyan, 12)) {
        SortBy((sortMode_ + 1) % 4);
    }
    grY += 40.0f;

    // 6x4 Item Grid with drag-and-drop
    const float cellSz = 76.0f;
    const float cellGap = 6.0f;
    Vector2 mp = lf::ui::UiSystemV32::GetMousePos();
    for (int i = 0; i < kGridSize; ++i) {
        int col = i % kGridCols;
        int row = i / kGridCols;
        Rectangle cell{grX + col * (cellSz + cellGap), grY + row * (cellSz + cellGap), cellSz, cellSz};
        const auto& s = grid_[i];
        bool filteredIn = s.IsEmpty() || MatchesFilter(s);
        bool hover = CheckCollisionPointRec(mp, cell);
        bool sel = (selectedGridIdx_ == i);
        const auto* def = FindItem(s.itemId);

        Color bg = sel ? Color{36, 56, 68, 250} : (hover ? kSlotHover : kSlotBg);
        if (moveFlashSlot_ == i && moveFlash_ > 0.05f) bg = Color{52, 92, 68, 255};
        DrawRectangleRounded(cell, 0.14f, 6, bg);
        DrawRectangleRoundedLinesEx(cell, 0.14f, 6, sel ? 2.0f : 1.0f,
                                    (def && filteredIn) ? GetRarityColor(def->rarity) : Color{62, 76, 90, 140});
        if (def && filteredIn && draggingGridIdx_ != i) {
            DrawItemIcon(*def, static_cast<int>(cell.x + 8), static_cast<int>(cell.y + 8), static_cast<int>(cellSz - 16));
            if (s.qty > 1) {
                lf::ui::DrawTextU(TextFormat("×%d", s.qty), static_cast<int>(cell.x + cellSz - 28),
                                  static_cast<int>(cell.y + cellSz - 20), 13, kGold);
            }
        }
        if (hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            selectedGridIdx_ = i;
            selectedEquipIdx_ = -1;
            if (!s.IsEmpty()) draggingGridIdx_ = i;
        }
        if (hover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT) && draggingGridIdx_ >= 0 && draggingGridIdx_ != i) {
            MoveOrSwap(draggingGridIdx_, i);
            draggingGridIdx_ = -1;
        }
    }
    if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) draggingGridIdx_ = -1;

    // Right column: Interactive 3D Preview + Detailed Info + Action Buttons
    const float prX = grX + grW + 20.0f;
    const float prW = static_cast<float>(panelW) - (prX - px) - 20.0f;
    const float prY = static_cast<float>(py + 72);

    const ItemDef* selDef = nullptr;
    int selQty = 0;
    bool isEquippedSel = false;
    if (selectedEquipIdx_ >= 0 && selectedEquipIdx_ < kEquipCount) {
        selDef = FindItem(equipped_[selectedEquipIdx_]);
        selQty = selDef ? 1 : 0;
        isEquippedSel = true;
    } else if (selectedGridIdx_ >= 0 && selectedGridIdx_ < kGridSize) {
        selDef = FindItem(grid_[selectedGridIdx_].itemId);
        selQty = grid_[selectedGridIdx_].qty;
    }

    Rectangle vp{prX, prY, prW, 224.0f};
    if (CheckCollisionPointRec(mp, vp)) {
        float wheel = GetMouseWheelMove();
        if (std::fabs(wheel) > 0.01f) {
            previewZoom_ = std::clamp(previewZoom_ - wheel * 0.25f, 1.5f, 4.5f);
        }
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            draggingPreview_ = true;
            lastDragMouse_ = mp;
        }
    }
    if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) draggingPreview_ = false;
    if (draggingPreview_) {
        previewYaw_ += (mp.x - lastDragMouse_.x) * 0.7f;
        previewPitch_ = std::clamp(previewPitch_ + (mp.y - lastDragMouse_.y) * 0.5f, -35.0f, 55.0f);
        lastDragMouse_ = mp;
    }

    if (selDef) {
        Draw3DPreviewViewport(vp, *selDef);
        float iy = prY + 236.0f;
        lf::ui::DrawTextU(selDef->name.c_str(), static_cast<int>(prX), static_cast<int>(iy), 18, RAYWHITE);
        iy += 24;
        lf::ui::DrawTextU(TextFormat("%s  •  %s", GetCategoryName(selDef->category), GetRarityName(selDef->rarity)),
                          static_cast<int>(prX), static_cast<int>(iy), 13, GetRarityColor(selDef->rarity));
        iy += 22;
        lf::ui::DrawTextU(TextFormat("Вага: %.2f кг   •   К-ть: %d", selDef->weightKg, selQty),
                          static_cast<int>(prX), static_cast<int>(iy), 13, kCyan);
        iy += 20;
        if (selDef->armorBonus > 0 || selDef->carryBonus > 0) {
            lf::ui::DrawTextU(TextFormat("Захист: +%d   •   Місткість: +%d", selDef->armorBonus, selDef->carryBonus),
                              static_cast<int>(prX), static_cast<int>(iy), 13, kGreen);
            iy += 20;
        }
        DrawRectangle(static_cast<int>(prX), static_cast<int>(iy), static_cast<int>(prW), 68, kBgCard);
        lf::ui::DrawTextU(selDef->description.c_str(), static_cast<int>(prX + 10), static_cast<int>(iy + 10), 12, kMuted);
        iy += 80;

        // Zoom controls (great for Android touch)
        if (DrawInvBtn({prX, iy, 64, 30}, "−", kBgCard, kSlotHover, kCyan, 18)) previewZoom_ = std::min(4.5f, previewZoom_ + 0.35f);
        if (DrawInvBtn({prX + 70, iy, 64, 30}, "+", kBgCard, kSlotHover, kCyan, 18)) previewZoom_ = std::max(1.5f, previewZoom_ - 0.35f);

        if (isEquippedSel) {
            if (DrawInvBtn({prX, iy + 40, prW, 42}, "ЗНЯТИ В ІНВЕНТАР", kBgCard, kSlotHover, kGold, 15)) {
                UnequipToGrid(static_cast<EquipSlot>(selectedEquipIdx_), profile);
            }
        } else if (selDef->equipSlot != EquipSlot::None) {
            if (DrawInvBtn({prX, iy + 40, prW, 42}, "ЕКІПІРУВАТИ", Color{118, 84, 28, 245}, Color{168, 118, 38, 255}, kGold, 15)) {
                EquipFromGrid(selectedGridIdx_, profile);
            }
        }
    } else {
        DrawRectangleRounded(vp, 0.06f, 8, kBgCard);
        lf::ui::DrawTextU("Оберіть предмет для 3D-перегляду", static_cast<int>(vp.x + 28), static_cast<int>(vp.y + 100), 14, kMuted);
    }

    // Draw dragged item floating under cursor
    if (draggingGridIdx_ >= 0 && draggingGridIdx_ < kGridSize) {
        if (const auto* d = FindItem(grid_[draggingGridIdx_].itemId)) {
            DrawItemIcon(*d, static_cast<int>(mp.x - 28), static_cast<int>(mp.y - 28), 56);
        }
    }

    // Bottom hint bar
    lf::ui::DrawTextU(statusNotice_.empty()
                          ? "ЛКМ: вибрати/перетягнути • ПКМ по слоту: зняти • Колесо миші: масштаб 3D"
                          : statusNotice_.c_str(),
                      px + 22, py + panelH - 28, 12, statusNotice_.empty() ? kMuted : kGreen);

    rlPopMatrix();
}

const char* InventorySystemV29::GetCategoryName(ItemCategory c) {
    switch (c) {
        case ItemCategory::All:         return "Усі";
        case ItemCategory::Clothing:    return "Одяг";
        case ItemCategory::Accessories: return "Аксесуари";
        case ItemCategory::Gear:        return "Спорядження";
        case ItemCategory::Tools:       return "Інструменти";
        case ItemCategory::Resources:   return "Ресурси";
    }
    return "Усі";
}

const char* InventorySystemV29::GetRarityName(ItemRarity r) {
    switch (r) {
        case ItemRarity::Common:   return "Звичайний";
        case ItemRarity::Uncommon: return "Незвичайний";
        case ItemRarity::Rare:     return "Рідкісний";
        case ItemRarity::Epic:     return "Епічний";
    }
    return "Звичайний";
}

Color InventorySystemV29::GetRarityColor(ItemRarity r) {
    switch (r) {
        case ItemRarity::Common:   return Color{150, 164, 174, 220};
        case ItemRarity::Uncommon: return Color{86, 214, 128, 240};
        case ItemRarity::Rare:     return Color{88, 198, 232, 245};
        case ItemRarity::Epic:     return Color{245, 198, 86, 255};
    }
    return Color{150, 164, 174, 220};
}

const char* InventorySystemV29::GetEquipSlotName(EquipSlot s) {
    switch (s) {
        case EquipSlot::Helmet:    return "ШОЛОМ";
        case EquipSlot::Vest:      return "ЖИЛЕТ / БРОНЯ";
        case EquipSlot::Backpack:  return "РЮКЗАК";
        case EquipSlot::Goggles:   return "ОКУЛЯРИ / ПНБ";
        case EquipSlot::Pouch:     return "ПІДСУМОК";
        case EquipSlot::Gloves:    return "РУКАВИЦІ / ВЗУТТЯ";
        case EquipSlot::Tool:      return "ІНСТРУМЕНТ";
        case EquipSlot::Accessory: return "АКСЕСУАР";
        default:                   return "СЛОТ";
    }
}

} // namespace lf::inventory
