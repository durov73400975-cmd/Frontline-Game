#include "weapons.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>

#include "raymath.h"

namespace lf::gameplay {

const char* GetCategoryName(WeaponCategory cat) {
    switch (cat) {
        case WeaponCategory::AR:     return "Assault Rifles";
        case WeaponCategory::SMG:    return "Submachine Guns";
        case WeaponCategory::SG:     return "Shotguns";
        case WeaponCategory::Sniper: return "DMR & Snipers";
        case WeaponCategory::LMG:    return "Machine Guns";
        case WeaponCategory::Pistol: return "Pistols";
        case WeaponCategory::Heavy:  return "Anti-Tank / Heavy";
        default:                     return "Weapons";
    }
}

const char* GetCategoryShortName(WeaponCategory cat) {
    switch (cat) {
        case WeaponCategory::AR:     return "AR";
        case WeaponCategory::SMG:    return "SMG";
        case WeaponCategory::SG:     return "SG";
        case WeaponCategory::Sniper: return "SNP";
        case WeaponCategory::LMG:    return "LMG";
        case WeaponCategory::Pistol: return "PST";
        case WeaponCategory::Heavy:  return "AT";
        default:                     return "WPN";
    }
}

namespace {

constexpr float kBallisticGravity = 9.81f;

float RandSigned() {
    return (static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX)) * 2.0f - 1.0f;
}

Vector3 MakeOrthonormalRight(Vector3 dir) {
    Vector3 up = (std::fabs(dir.y) > 0.92f) ? Vector3{1.0f, 0.0f, 0.0f} : Vector3{0.0f, 1.0f, 0.0f};
    return Vector3Normalize(Vector3CrossProduct(dir, up));
}

} // namespace

WeaponSystem::WeaponSystem() {
    InitCatalog();
}

void WeaponSystem::InitCatalog() {
    catalog_.clear();
    // Format: id, name, category, price, dmg, rate, speed, spread, adsSpread, recP, recY, reload, mag, reserve, pellets, auto, exp, blast, bodyCol, accentCol, scale, drag, zero, heat, modeMask
    auto add = [&](const char* id, const char* name, WeaponCategory cat, int price,
                   float dmg, float rate, float speed, float spr, float ads,
                   float recP, float recY, float rel, int mag, int res, int pel,
                   bool fullAuto, bool exp, float blast, Color col, Color acc,
                   Vector3 sc, float drag, float zero, float heat, int modes) {
        WeaponDef d{};
        d.id = id; d.name = name; d.category = cat; d.price = price;
        d.damage = dmg; d.fireRate = rate; d.muzzleSpeed = speed;
        d.spread = spr; d.adsSpread = ads; d.recoilPitch = recP; d.recoilYaw = recY;
        d.reloadTime = rel; d.magSize = mag; d.maxReserve = res; d.pellets = pel;
        d.fullAuto = fullAuto; d.isExplosive = exp; d.blastRadius = blast;
        d.bodyColor = col; d.accentColor = acc; d.viewScale = sc;
        d.drag = drag; d.defaultZero = zero; d.heatPerShot = heat; d.modeMask = modes;
        catalog_.push_back(d);
    };

    Color steel{56, 60, 66, 255}, dark{38, 40, 46, 255}, tan{162, 138, 102, 255};
    Color olive{72, 86, 62, 255}, wood{112, 74, 44, 255}, slate{68, 76, 86, 255};
    Color gold{195, 162, 84, 255}, sand{178, 152, 110, 255}, rust{92, 62, 48, 255};

    // === 10 ASSAULT RIFLES ===
    add("ak74m", "AK-74M",       WeaponCategory::AR, 0,    29, 9.5f,  215, 0.017f, 0.0040f, 0.018f, 0.007f, 2.1f, 30, 150, 1, true,  false, 0.0f, dark,  wood,  {0.075f,0.11f,0.56f}, 0.0012f, 100, 0.028f, 7);
    add("ak12",  "AK-12",        WeaponCategory::AR, 450,  31, 10.2f, 225, 0.015f, 0.0034f, 0.016f, 0.006f, 2.0f, 30, 150, 1, true,  false, 0.0f, dark,  steel, {0.074f,0.11f,0.57f}, 0.0011f, 100, 0.026f, 7);
    add("akm",   "AKM 7.62",     WeaponCategory::AR, 350,  36, 8.8f,  200, 0.020f, 0.0048f, 0.023f, 0.009f, 2.2f, 30, 120, 1, true,  false, 0.0f, steel, wood,  {0.076f,0.11f,0.56f}, 0.0013f, 100, 0.032f, 5);
    add("m4a1",  "M4A1",         WeaponCategory::AR, 500,  28, 11.2f, 232, 0.014f, 0.0030f, 0.014f, 0.005f, 1.9f, 30, 150, 1, true,  false, 0.0f, steel, tan,   {0.070f,0.105f,0.54f},0.0011f, 100, 0.024f, 7);
    add("hk416", "HK416",        WeaponCategory::AR, 680,  30, 11.6f, 238, 0.013f, 0.0028f, 0.013f, 0.005f, 1.85f,30, 150, 1, true,  false, 0.0f, dark,  tan,   {0.070f,0.108f,0.55f},0.0010f, 100, 0.023f, 7);
    add("scarl", "SCAR-L",       WeaponCategory::AR, 720,  31, 10.0f, 235, 0.013f, 0.0026f, 0.015f, 0.005f, 2.0f, 30, 150, 1, true,  false, 0.0f, tan,   dark,  {0.078f,0.115f,0.56f},0.0011f, 100, 0.025f, 5);
    add("scarh", "SCAR-H",       WeaponCategory::AR, 950,  42, 8.2f,  245, 0.016f, 0.0029f, 0.024f, 0.008f, 2.3f, 20, 100, 1, true,  false, 0.0f, sand,  dark,  {0.080f,0.12f,0.62f}, 0.0009f, 150, 0.036f, 5);
    add("uar15", "UAR-15",       WeaponCategory::AR, 620,  30, 10.8f, 234, 0.013f, 0.0029f, 0.014f, 0.005f, 1.9f, 30, 150, 1, true,  false, 0.0f, olive, dark,  {0.071f,0.108f,0.55f},0.0010f, 100, 0.024f, 7);
    add("bren2", "CZ Bren 2",    WeaponCategory::AR, 780,  32, 10.5f, 236, 0.014f, 0.0028f, 0.015f, 0.006f, 1.95f,30, 150, 1, true,  false, 0.0f, slate, dark,  {0.074f,0.112f,0.55f},0.0010f, 100, 0.025f, 7);
    add("auga3", "Steyr AUG A3", WeaponCategory::AR, 640,  29, 10.8f, 240, 0.013f, 0.0027f, 0.014f, 0.005f, 2.15f,30, 150, 1, true,  false, 0.0f, olive, steel, {0.075f,0.115f,0.48f},0.0010f, 100, 0.024f, 5);

    // === 7 SUBMACHINE GUNS ===
    add("mp5",   "MP5",          WeaponCategory::SMG, 0,   21, 13.0f, 165, 0.022f, 0.0060f, 0.013f, 0.009f, 1.7f, 30, 180, 1, true,  false, 0.0f, dark,  steel, {0.068f,0.10f,0.42f}, 0.0025f, 50,  0.030f, 7);
    add("mp7",   "HK MP7A2",     WeaponCategory::SMG, 380, 23, 15.0f, 185, 0.019f, 0.0048f, 0.012f, 0.008f, 1.6f, 40, 160, 1, true,  false, 0.0f, slate, dark,  {0.062f,0.095f,0.36f},0.0021f, 50,  0.026f, 5);
    add("p90",   "FN P90",       WeaponCategory::SMG, 520, 22, 14.8f, 188, 0.018f, 0.0045f, 0.011f, 0.007f, 2.1f, 50, 200, 1, true,  false, 0.0f, dark,  olive, {0.070f,0.10f,0.38f}, 0.0020f, 50,  0.022f, 5);
    add("vect",  "KRISS Vector", WeaponCategory::SMG, 640, 24, 17.5f, 172, 0.021f, 0.0052f, 0.010f, 0.009f, 1.65f,25, 175, 1, true,  false, 0.0f, tan,   dark,  {0.072f,0.11f,0.39f}, 0.0024f, 50,  0.028f, 7);
    add("ump45", "UMP-45",       WeaponCategory::SMG, 320, 29, 9.6f,  158, 0.022f, 0.0055f, 0.016f, 0.008f, 1.85f,25, 150, 1, true,  false, 0.0f, dark,  slate, {0.070f,0.105f,0.44f},0.0026f, 50,  0.028f, 7);
    add("aks74u","AKS-74U",      WeaponCategory::SMG, 340, 26, 11.4f, 182, 0.021f, 0.0050f, 0.017f, 0.008f, 1.9f, 30, 150, 1, true,  false, 0.0f, steel, wood,  {0.070f,0.105f,0.43f},0.0018f, 75,  0.030f, 5);
    add("bizon", "PP-19 Bizon",  WeaponCategory::SMG, 410, 20, 12.2f, 162, 0.023f, 0.0058f, 0.013f, 0.008f, 2.2f, 64, 192, 1, true,  false, 0.0f, steel, dark,  {0.072f,0.105f,0.44f},0.0025f, 50,  0.024f, 5);

    // === 5 SHOTGUNS ===
    add("m870",  "M870",         WeaponCategory::SG, 0,    16, 1.4f,  135, 0.058f, 0.036f,  0.048f, 0.014f, 2.5f, 8,  40,  7, false, false, 0.0f, rust,  wood,  {0.085f,0.11f,0.62f}, 0.0040f, 40,  0.050f, 1);
    add("saiga", "Saiga-12",     WeaponCategory::SG, 580,  15, 3.8f,  132, 0.062f, 0.040f,  0.038f, 0.015f, 2.6f, 10, 50,  7, false, false, 0.0f, dark,  steel, {0.085f,0.12f,0.60f}, 0.0042f, 40,  0.045f, 1);
    add("bm4",   "Benelli M4",   WeaponCategory::SG, 650,  17, 3.2f,  142, 0.054f, 0.033f,  0.040f, 0.012f, 2.4f, 7,  42,  8, false, false, 0.0f, slate, dark,  {0.082f,0.11f,0.62f}, 0.0039f, 40,  0.042f, 1);
    add("m590",  "Mossberg 590", WeaponCategory::SG, 290,  17, 1.55f, 138, 0.056f, 0.034f,  0.046f, 0.013f, 2.45f,8,  40,  8, false, false, 0.0f, steel, dark,  {0.085f,0.11f,0.63f}, 0.0040f, 40,  0.048f, 1);
    add("aa12",  "AA-12 Auto",   WeaponCategory::SG, 1100, 14, 5.2f,  130, 0.064f, 0.042f,  0.030f, 0.014f, 2.9f, 20, 60,  7, true,  false, 0.0f, dark,  tan,   {0.095f,0.135f,0.58f},0.0043f, 40,  0.040f, 5);

    // === 8 DMR / SNIPER RIFLES ===
    add("svd",   "SVD Dragunov", WeaponCategory::Sniper, 0,    58,  3.0f,  295, 0.012f, 0.0015f, 0.034f, 0.008f, 2.4f, 10, 50,  1, false, false, 0.0f, wood,  dark,  {0.072f,0.11f,0.74f}, 0.0008f, 200, 0.060f, 1);
    add("awm",   "AWM .338",     WeaponCategory::Sniper, 0,    98,  0.85f, 365, 0.025f, 0.0006f, 0.055f, 0.009f, 2.8f, 5,  25,  1, false, false, 0.0f, olive, dark,  {0.078f,0.12f,0.80f}, 0.0005f, 300, 0.120f, 1);
    add("m82",   "Barrett M82",  WeaponCategory::Sniper, 1850, 145, 0.9f,  410, 0.028f, 0.0007f, 0.075f, 0.014f, 3.2f, 10, 30,  1, false, false, 0.0f, dark,  gold,  {0.092f,0.13f,0.92f}, 0.0004f, 400, 0.150f, 1);
    add("m110",  "M110 SASS",    WeaponCategory::Sniper, 880,  62,  3.4f,  305, 0.011f, 0.0012f, 0.030f, 0.007f, 2.3f, 20, 60,  1, false, false, 0.0f, tan,   dark,  {0.074f,0.11f,0.72f}, 0.0007f, 200, 0.055f, 1);
    add("mk14",  "MK14 EBR",     WeaponCategory::Sniper, 820,  56,  3.8f,  298, 0.013f, 0.0014f, 0.032f, 0.008f, 2.4f, 20, 60,  1, false, false, 0.0f, slate, steel, {0.076f,0.115f,0.70f},0.0008f, 200, 0.052f, 5);
    add("vss",   "VSS Vintorez", WeaponCategory::Sniper, 920,  54,  5.5f,  220, 0.010f, 0.0011f, 0.019f, 0.005f, 2.0f, 20, 80,  1, true,  false, 0.0f, wood,  olive, {0.068f,0.105f,0.62f},0.0014f, 150, 0.035f, 5);
    add("m200",  "CheyTac M200", WeaponCategory::Sniper, 1650, 128, 0.78f, 405, 0.022f, 0.0004f, 0.062f, 0.010f, 3.0f, 7,  28,  1, false, false, 0.0f, sand,  steel, {0.082f,0.125f,0.88f},0.0004f, 400, 0.130f, 1);
    add("mosin", "Mosin-Nagant", WeaponCategory::Sniper, 260,  86,  0.95f, 320, 0.022f, 0.0012f, 0.050f, 0.009f, 2.9f, 5,  25,  1, false, false, 0.0f, wood,  steel, {0.068f,0.105f,0.82f},0.0007f, 200, 0.090f, 1);

    // === 5 LIGHT MACHINE GUNS ===
    add("pkm",   "PKM",          WeaponCategory::LMG, 980,  38, 10.8f, 250, 0.024f, 0.0065f, 0.022f, 0.010f, 3.8f, 100, 200, 1, true, false, 0.0f, olive, steel, {0.090f,0.125f,0.68f},0.0010f, 150, 0.018f, 4);
    add("m249",  "M249 SAW",     WeaponCategory::LMG, 1050, 30, 12.8f, 240, 0.023f, 0.0060f, 0.018f, 0.009f, 3.6f, 100, 200, 1, true, false, 0.0f, dark,  tan,   {0.088f,0.125f,0.64f},0.0011f, 100, 0.016f, 4);
    add("rpk74", "RPK-74M",      WeaponCategory::LMG, 690,  32, 10.2f, 232, 0.019f, 0.0046f, 0.017f, 0.008f, 2.6f, 45,  180, 1, true, false, 0.0f, dark,  wood,  {0.078f,0.115f,0.66f},0.0011f, 100, 0.020f, 5);
    add("m240b", "M240B 7.62",   WeaponCategory::LMG, 1280, 42, 9.6f,  260, 0.023f, 0.0058f, 0.025f, 0.011f, 4.0f, 100, 200, 1, true, false, 0.0f, steel, tan,   {0.092f,0.13f,0.72f}, 0.0009f, 150, 0.018f, 4);
    add("negev", "IWI Negev",    WeaponCategory::LMG, 1180, 29, 14.0f, 238, 0.022f, 0.0055f, 0.016f, 0.009f, 3.5f, 150, 300, 1, true, false, 0.0f, slate, olive, {0.090f,0.125f,0.62f},0.0011f, 100, 0.015f, 5);

    // === 5 PISTOLS ===
    add("pm",    "PM Makarov",   WeaponCategory::Pistol, 0,   24, 5.2f, 140, 0.020f, 0.0070f, 0.016f, 0.006f, 1.3f, 12, 60, 1, false, false, 0.0f, dark,  wood,  {0.048f,0.085f,0.28f},0.0030f, 25, 0.020f, 1);
    add("g17",   "Glock 17",     WeaponCategory::Pistol, 180, 23, 6.8f, 148, 0.018f, 0.0058f, 0.013f, 0.005f, 1.25f,17, 68, 1, false, false, 0.0f, dark,  slate, {0.048f,0.086f,0.28f},0.0029f, 25, 0.018f, 1);
    add("m9",    "Beretta M9",   WeaponCategory::Pistol, 210, 25, 6.2f, 150, 0.017f, 0.0055f, 0.014f, 0.005f, 1.35f,15, 60, 1, false, false, 0.0f, steel, dark,  {0.049f,0.086f,0.29f},0.0028f, 25, 0.019f, 1);
    add("deag",  "Desert Eagle", WeaponCategory::Pistol, 490, 56, 3.0f, 195, 0.022f, 0.0052f, 0.044f, 0.010f, 1.75f,7,  35, 1, false, false, 0.0f, gold,  dark,  {0.056f,0.098f,0.34f},0.0022f, 50, 0.040f, 1);
    add("f57",   "FN Five-SeveN",WeaponCategory::Pistol, 340, 26, 7.2f, 178, 0.016f, 0.0046f, 0.012f, 0.005f, 1.3f, 20, 80, 1, false, false, 0.0f, tan,   dark,  {0.047f,0.084f,0.29f},0.0022f, 35, 0.018f, 1);

    // === 4 ANTI-TANK / HEAVY LAUNCHERS ===
    add("rpg7",  "RPG-7",        WeaponCategory::Heavy, 0,    140, 0.65f, 65,  0.010f, 0.004f, 0.060f, 0.012f, 3.0f, 1, 5,  1, false, true,  7.8f,  olive, rust,  {0.10f,0.13f,0.86f}, 0.0000f, 50,  0.0f, 1);
    add("at4",   "M136 AT4",     WeaponCategory::Heavy, 900,  185, 0.55f, 78,  0.009f, 0.003f, 0.068f, 0.012f, 3.2f, 1, 4,  1, false, true,  9.5f,  olive, gold,  {0.11f,0.14f,0.90f}, 0.0000f, 75,  0.0f, 1);
    add("jav",   "FGM-148 Javelin",WeaponCategory::Heavy,2400,290, 0.40f, 92,  0.006f, 0.002f, 0.072f, 0.010f, 3.8f, 1, 3,  1, false, true,  13.0f, tan,   dark,  {0.13f,0.16f,0.94f}, 0.0000f, 100, 0.0f, 1);
    add("m32",   "M32 MGL",      WeaponCategory::Heavy, 1550, 110, 1.85f, 58,  0.016f, 0.006f, 0.042f, 0.012f, 3.9f, 6, 18, 1, false, true,  6.2f,  dark,  gold,  {0.11f,0.14f,0.68f}, 0.0004f, 50,  0.02f,1);

    // Build default 7 slots
    const char* defaults[7] = {"ak74m", "mp5", "m870", "svd", "pm", "awm", "rpg7"};
    slots_.clear();
    for (int i = 0; i < 7; ++i) {
        const WeaponDef* def = FindWeaponDef(defaults[i]);
        if (!def) def = &catalog_[0];
        WeaponSlot s{def, def->magSize, def->maxReserve, def->defaultZero};
        s.mode = def->fullAuto ? FireMode::Auto : FireMode::Semi;
        slots_.push_back(s);
    }
}

const WeaponDef* WeaponSystem::FindWeaponDef(const std::string& id) const {
    for (const auto& d : catalog_) {
        if (id == d.id) return &d;
    }
    return nullptr;
}

int WeaponSystem::FindEquippedSlot(const std::string& id) const {
    for (int i = 0; i < static_cast<int>(slots_.size()); ++i) {
        if (slots_[i].def && id == slots_[i].def->id) return i;
    }
    return -1;
}

void WeaponSystem::ApplyLoadout(const lf::core::PlayerProfile& profile) {
    for (int i = 0; i < 7 && i < static_cast<int>(slots_.size()); ++i) {
        if (i < static_cast<int>(profile.loadoutSlots.size())) {
            const WeaponDef* def = FindWeaponDef(profile.loadoutSlots[i]);
            if (def && profile.OwnsWeapon(def->id)) {
                slots_[i].def = def;
                slots_[i].ammoInMag = def->magSize;
                slots_[i].ammoReserve = def->maxReserve;
                slots_[i].zeroRange = def->defaultZero;
                slots_[i].mode = def->fullAuto ? FireMode::Auto : FireMode::Semi;
                slots_[i].heat = 0.0f;
                slots_[i].jammed = false;
            }
        }
    }
}

bool WeaponSystem::BuyWeapon(const std::string& id, Player& player, lf::core::PlayerProfile& profile) {
    const WeaponDef* def = FindWeaponDef(id);
    if (!def) return false;
    if (profile.OwnsWeapon(id)) return false;
    if (!player.SpendCredits(def->price)) return false;
    profile.AddOwnedWeapon(id);
    profile.savedCredits = player.GetCredits();
    profile.RefreshAchievements();
    PushKillFeed(std::string("PURCHASED: ") + def->name, false, false);
    return true;
}

bool WeaponSystem::EquipWeaponToSlot(const std::string& id, int slotIdx, lf::core::PlayerProfile& profile) {
    if (slotIdx < 0 || slotIdx >= static_cast<int>(slots_.size())) return false;
    const WeaponDef* def = FindWeaponDef(id);
    if (!def || !profile.OwnsWeapon(id)) return false;
    slots_[slotIdx].def = def;
    slots_[slotIdx].ammoInMag = def->magSize;
    slots_[slotIdx].ammoReserve = def->maxReserve;
    slots_[slotIdx].zeroRange = def->defaultZero;
    slots_[slotIdx].mode = def->fullAuto ? FireMode::Auto : FireMode::Semi;
    slots_[slotIdx].heat = 0.0f;
    slots_[slotIdx].jammed = false;
    if (slotIdx < static_cast<int>(profile.loadoutSlots.size())) {
        profile.loadoutSlots[slotIdx] = id;
    }
    return true;
}

void WeaponSystem::PushKillFeed(const std::string& text, bool headshot, bool explosive) {
    killFeed_.push_front({text, headshot, explosive, 5.5f});
    while (killFeed_.size() > 5) killFeed_.pop_back();
}

void WeaponSystem::CycleFireMode() {
    auto& slot = slots_[currentIndex_];
    int cur = static_cast<int>(slot.mode);
    for (int i = 1; i <= 3; ++i) {
        int next = (cur + i) % 3;
        if (slot.def->modeMask & (1 << next)) { slot.mode = static_cast<FireMode>(next); break; }
    }
    burstLeft_ = 0;
}

void WeaponSystem::AdjustZero(int dir) {
    static const float steps[] = {25, 50, 100, 150, 200, 300, 400, 500, 600};
    constexpr int n = sizeof(steps) / sizeof(steps[0]);
    auto& slot = slots_[currentIndex_];
    int idx = 0;
    for (int i = 0; i < n; ++i) if (steps[i] <= slot.zeroRange + 0.5f) idx = i;
    idx = std::clamp(idx + dir, 0, n - 1);
    slot.zeroRange = steps[idx];
}

void WeaponSystem::RefillAmmo() {
    for (auto& slot : slots_) {
        slot.ammoInMag = slot.def->magSize;
        slot.ammoReserve = slot.def->maxReserve;
    }
    reloadTimer_ = 0.0f;
}

void WeaponSystem::ResetTargetsAndAmmo(const lf::world::Terrain& terrain) {
    RefillAmmo();
    fireCooldown_ = 0.0f;
    projectiles_.clear();
    explosions_.clear();

    targets_.clear();
    const Vector2 coords[] = {
        { -6.0f, -12.0f },
        {  0.0f, -14.0f },
        {  6.0f, -12.0f },
        { -14.0f, -28.0f },
        {  0.0f, -34.0f },
        {  14.0f, -28.0f },
        { -8.0f, -56.0f },
        {  10.0f, -72.0f }
    };

    for (const auto& c : coords) {
        TargetDummy t;
        t.pos = { c.x, terrain.GetHeightAt(c.x, c.y), c.y };
        t.hp = t.maxHp;
        t.alive = true;
        targets_.push_back(t);
    }
}

void WeaponSystem::SwitchTo(int index) {
    if (index < 0 || index >= static_cast<int>(slots_.size()) || index == currentIndex_) return;
    currentIndex_ = index;
    reloadTimer_ = 0.0f;
    jamClearTimer_ = 0.0f;
    burstLeft_ = 0;
    fireCooldown_ = 0.16f;
}

void WeaponSystem::CycleWeapon(int delta) {
    int n = static_cast<int>(slots_.size());
    int next = (currentIndex_ + delta) % n;
    if (next < 0) next += n;
    SwitchTo(next);
}

float WeaponSystem::GetReloadProgress() const {
    const auto* def = slots_[currentIndex_].def;
    if (reloadTimer_ <= 0.0f || def->reloadTime <= 0.0f) return 0.0f;
    return 1.0f - (reloadTimer_ / def->reloadTime);
}

void WeaponSystem::Update(float dt,
                          lf::world::Terrain& terrain,
                          BotSystem& bots,
                          Player& player,
                          Vector3 muzzlePos,
                          Vector3 aimDir,
                          bool fireHeld,
                          bool firePressed,
                          bool aiming,
                          bool crouching,
                          bool prone,
                          bool reloadPressed,
                          bool allowInput,
                          float& outRecoilPitch,
                          float& outRecoilYaw) {
    outRecoilPitch = 0.0f;
    outRecoilYaw = 0.0f;

    fireCooldown_ = std::max(0.0f, fireCooldown_ - dt);
    muzzleFlashTimer_ = std::max(0.0f, muzzleFlashTimer_ - dt);
    recoilKick_ = std::max(0.0f, recoilKick_ - dt * 7.5f);
    hitFeedback_.timer = std::max(0.0f, hitFeedback_.timer - dt);

    for (auto it = killFeed_.begin(); it != killFeed_.end();) {
        it->timer -= dt;
        if (it->timer <= 0.0f) it = killFeed_.erase(it);
        else ++it;
    }

    auto& slot = slots_[currentIndex_];
    const auto* def = slot.def;

    for (auto& s : slots_) s.heat = std::max(0.0f, s.heat - 0.10f * dt);
    if (allowInput && reloadPressed && slot.jammed && jamClearTimer_ <= 0.0f && reloadTimer_ <= 0.0f) {
        jamClearTimer_ = 1.6f;
        reloadEvent_ = true;
        reloadPressed = false;
    }
    if (jamClearTimer_ > 0.0f) {
        jamClearTimer_ -= dt;
        if (jamClearTimer_ <= 0.0f) {
            jamClearTimer_ = 0.0f;
            slot.jammed = false;
            slot.heat *= 0.6f;
        }
    }

    if (allowInput && reloadPressed && reloadTimer_ <= 0.0f && !slot.jammed &&
        slot.ammoInMag < def->magSize && slot.ammoReserve > 0) {
        reloadTimer_ = def->reloadTime;
        reloadEvent_ = true;
    }

    if (reloadTimer_ > 0.0f) {
        reloadTimer_ -= dt;
        if (reloadTimer_ <= 0.0f) {
            int needed = def->magSize - slot.ammoInMag;
            int take = std::min(needed, slot.ammoReserve);
            slot.ammoInMag += take;
            slot.ammoReserve -= take;
            reloadTimer_ = 0.0f;
        }
    }

    bool wantsFire = (slot.mode == FireMode::Auto) ? fireHeld : firePressed;
    if (slot.mode == FireMode::Burst) {
        if (firePressed && burstLeft_ == 0 && fireCooldown_ <= 0.0f) burstLeft_ = 3;
        wantsFire = burstLeft_ > 0;
    } else {
        burstLeft_ = 0;
    }
    if (allowInput && wantsFire && !slot.jammed && jamClearTimer_ <= 0.0f &&
        reloadTimer_ <= 0.0f && fireCooldown_ <= 0.0f) {
        if (slot.ammoInMag > 0) {
            float spread = aiming ? def->adsSpread : def->spread;
            if (prone) spread *= 0.6f;
            else if (crouching) spread *= 0.8f;

            FireOne(muzzlePos, aimDir, spread, outRecoilPitch, outRecoilYaw);
            slot.ammoInMag--;
            fireCooldown_ = 1.0f / def->fireRate;
            muzzleFlashTimer_ = 0.055f;
            recoilKick_ = 1.0f;
            shotEvent_ = true;
            if (burstLeft_ > 0) burstLeft_--;

            if (def->heatPerShot > 0.0f) {
                slot.heat = std::min(1.2f, slot.heat + def->heatPerShot);
                float jamChance = 0.0012f + std::max(0.0f, slot.heat - 0.65f) * 0.22f;
                if (static_cast<float>(GetRandomValue(0, 9999)) / 10000.0f < jamChance) {
                    slot.jammed = true;
                    burstLeft_ = 0;
                    jamEvent_ = true;
                }
            }
        } else if (slot.ammoReserve > 0) {
            reloadTimer_ = def->reloadTime;
            burstLeft_ = 0;
        }
    }

    bool dummiesActive = (bots.GetMode() == GameMode::Train);

    for (auto& p : projectiles_) {
        if (!p.active) continue;

        p.prevPos = p.pos;
        p.vel.y -= kBallisticGravity * dt;
        if (p.drag > 0.0f) {
            float speed = Vector3Length(p.vel);
            p.vel = Vector3Scale(p.vel, 1.0f / (1.0f + p.drag * speed * dt));
        }
        p.pos = Vector3Add(p.pos, Vector3Scale(p.vel, dt));
        p.travel += Vector3Distance(p.prevPos, p.pos);
        p.life -= dt;

        bool hitSomething = false;

        if (dummiesActive) {
            for (auto& t : targets_) {
                if (!t.alive) continue;
                Vector3 hitPt{};
                HitZone zone = RaycastHuman(p.prevPos, p.pos, t.pos, hitPt);
                if (zone != HitZone::None) {
                    if (p.explosive) ApplyExplosion(hitPt, p.blastRadius, p.damage, terrain, bots, player);
                    else {
                        float sr = Vector3Length(p.vel) / std::max(1.0f, p.muzzleSpeed);
                        float energy = std::clamp(sr * sr, 0.25f, 1.0f);
                        lastHitDistance_ = p.travel;
                        RegisterDummyHit(t, p.damage * energy, zone, player);
                    }
                    hitSomething = true;
                    break;
                }
            }
        }

        if (!hitSomething) {
            for (auto& b : bots.GetBots()) {
                if (!b.alive || b.team == Team::Ally) continue;
                Vector3 hitPt{};
                HitZone zone = RaycastHuman(p.prevPos, p.pos, b.pos, hitPt);
                if (zone != HitZone::None) {
                    if (p.explosive) ApplyExplosion(hitPt, p.blastRadius, p.damage, terrain, bots, player);
                    else {
                        float sr = Vector3Length(p.vel) / std::max(1.0f, p.muzzleSpeed);
                        float energy = std::clamp(sr * sr, 0.25f, 1.0f);
                        lastHitDistance_ = p.travel;
                        RegisterBotHit(b, p.damage * energy, zone, bots, player, false);
                    }
                    hitSomething = true;
                    break;
                }
            }
        }

        if (!hitSomething) {
            auto& boxes = terrain.GetBoxesMutable();
            for (size_t i = 0; i < boxes.size(); ++i) {
                const auto& box = boxes[i];
                if (box.destroyed || box.decor) continue;
                if (static_cast<int>(i) == p.ignoreBox) continue;
                if (SegmentHitsBox(p.prevPos, p.pos, box.center, box.size)) {
                    if (p.explosive) {
                        ApplyExplosion(p.pos, p.blastRadius, p.damage, terrain, bots, player);
                        hitSomething = true;
                        break;
                    }
                    terrain.DamageBox(i, p.damage * 0.65f, p.pos);
                    float thickness = std::min(box.size.x, box.size.z);
                    bool canPierce = p.penetrations < 2 && thickness < 0.7f && Vector3Length(p.vel) > 95.0f;
                    if (canPierce) {
                        p.penetrations++;
                        p.ignoreBox = static_cast<int>(i);
                        p.vel = Vector3Scale(p.vel, 0.62f);
                        p.damage *= 0.65f;
                    } else {
                        hitSomething = true;
                        break;
                    }
                }
            }
        }

        if (!hitSomething) {
            float gh = terrain.GetHeightAt(p.pos.x, p.pos.z);
            if (p.pos.y <= gh) {
                p.pos.y = gh;
                if (p.explosive) ApplyExplosion(p.pos, p.blastRadius, p.damage, terrain, bots, player);
                hitSomething = true;
            }
        }

        if (hitSomething || p.life <= 0.0f) p.active = false;
    }

    projectiles_.erase(
        std::remove_if(projectiles_.begin(), projectiles_.end(), [](const Projectile& p) { return !p.active; }),
        projectiles_.end());

    for (auto& fx : explosions_) fx.timer += dt;
    explosions_.erase(
        std::remove_if(explosions_.begin(), explosions_.end(), [](const ExplosionFx& fx) { return fx.timer >= fx.maxTime; }),
        explosions_.end());

    for (auto& t : targets_) {
        t.hitFlash = std::max(0.0f, t.hitFlash - dt * 6.0f);
        if (!t.alive) {
            t.fallAngle = std::min(1.57f, t.fallAngle + dt * 5.0f);
            t.respawnTimer -= dt;
            if (t.respawnTimer <= 0.0f) {
                t.alive = true;
                t.hp = t.maxHp;
                t.fallAngle = 0.0f;
            }
        }
    }
}

void WeaponSystem::FireOne(Vector3 muzzlePos, Vector3 aimDir, float spread, float& outRecoilPitch, float& outRecoilYaw) {
    const auto* def = slots_[currentIndex_].def;
    Vector3 fwd = Vector3Normalize(aimDir);
    Vector3 right = MakeOrthonormalRight(fwd);
    Vector3 up = Vector3CrossProduct(right, fwd);

    float zero = slots_[currentIndex_].zeroRange;
    if (!def->isExplosive && zero > 1.0f) {
        float comp = std::atan(0.5f * kBallisticGravity * zero / (def->muzzleSpeed * def->muzzleSpeed));
        fwd = Vector3Normalize(Vector3Add(fwd, Vector3Scale(up, std::clamp(comp, 0.0f, 0.06f))));
    }

    for (int i = 0; i < def->pellets; ++i) {
        float rx = RandSigned() * spread;
        float ry = RandSigned() * spread;
        Vector3 dir = Vector3Normalize(Vector3Add(fwd, Vector3Add(Vector3Scale(right, rx), Vector3Scale(up, ry))));

        Projectile p;
        p.pos = Vector3Add(muzzlePos, Vector3Scale(fwd, 0.65f));
        p.prevPos = p.pos;
        p.vel = Vector3Scale(dir, def->muzzleSpeed);
        p.damage = def->damage;
        p.life = def->isExplosive ? 4.5f : 3.2f;
        p.explosive = def->isExplosive;
        p.blastRadius = def->blastRadius;
        p.muzzleSpeed = def->muzzleSpeed;
        p.drag = def->drag;
        p.active = true;
        projectiles_.push_back(p);
    }

    outRecoilPitch = def->recoilPitch * (0.85f + 0.3f * std::fabs(RandSigned()));
    outRecoilYaw = def->recoilYaw * RandSigned();
}

HitZone WeaponSystem::RaycastHuman(Vector3 a, Vector3 b, Vector3 footPos, Vector3& outHit) const {
    Vector3 seg = Vector3Subtract(b, a);
    float segLenSq = Vector3LengthSqr(seg);
    if (segLenSq < 1e-6f) return HitZone::None;

    Vector3 foot = {footPos.x, footPos.y, footPos.z};
    float t = Vector3DotProduct(Vector3Subtract(foot, a), seg) / segLenSq;
    t = std::clamp(t, 0.0f, 1.0f);
    Vector3 closest = Vector3Add(a, Vector3Scale(seg, t));

    float dx = closest.x - footPos.x;
    float dz = closest.z - footPos.z;
    float horizDistSq = dx * dx + dz * dz;
    float relY = closest.y - footPos.y;

    if (relY >= 1.48f && relY <= 1.94f && horizDistSq <= 0.30f * 0.30f) {
        outHit = closest;
        return HitZone::Head;
    }
    if (relY >= 0.72f && relY < 1.48f && horizDistSq <= 0.44f * 0.44f) {
        outHit = closest;
        return HitZone::Torso;
    }
    if (relY >= 0.0f && relY < 0.72f && horizDistSq <= 0.40f * 0.40f) {
        outHit = closest;
        return HitZone::Legs;
    }
    return HitZone::None;
}

bool WeaponSystem::SegmentHitsBox(Vector3 a, Vector3 b, Vector3 center, Vector3 size) const {
    Vector3 minB = {center.x - size.x * 0.5f, center.y - size.y * 0.5f, center.z - size.z * 0.5f};
    Vector3 maxB = {center.x + size.x * 0.5f, center.y + size.y * 0.5f, center.z + size.z * 0.5f};

    Vector3 d = Vector3Subtract(b, a);
    float tMin = 0.0f;
    float tMax = 1.0f;

    auto slab = [&](float start, float dir, float lo, float hi) -> bool {
        if (std::fabs(dir) < 1e-6f) return start >= lo && start <= hi;
        float t1 = (lo - start) / dir;
        float t2 = (hi - start) / dir;
        if (t1 > t2) std::swap(t1, t2);
        tMin = std::max(tMin, t1);
        tMax = std::min(tMax, t2);
        return tMin <= tMax;
    };

    return slab(a.x, d.x, minB.x, maxB.x) &&
           slab(a.y, d.y, minB.y, maxB.y) &&
           slab(a.z, d.z, minB.z, maxB.z);
}

void WeaponSystem::ApplyExplosion(Vector3 center, float radius, float baseDamage,
                                  lf::world::Terrain& terrain, BotSystem& bots, Player& player) {
    explosions_.push_back({center, radius, 0.0f, 0.50f});
    terrain.ApplyBlastDamage(center, radius * 1.15f, baseDamage);

    for (auto& t : targets_) {
        if (!t.alive) continue;
        float dist = Vector3Distance(center, {t.pos.x, t.pos.y + 1.0f, t.pos.z});
        if (dist <= radius) {
            float dmg = baseDamage * (1.0f - dist / (radius * 1.1f));
            if (dmg > 0.0f) RegisterDummyHit(t, dmg, HitZone::Torso, player);
        }
    }

    for (auto& b : bots.GetBots()) {
        if (!b.alive || b.team == Team::Ally) continue;
        float dist = Vector3Distance(center, {b.pos.x, b.pos.y + 1.0f, b.pos.z});
        if (dist <= radius) {
            float dmg = baseDamage * (1.0f - dist / (radius * 1.1f));
            if (dmg > 0.0f) RegisterBotHit(b, dmg, HitZone::Torso, bots, player, true);
        }
    }
}

void WeaponSystem::RegisterDummyHit(TargetDummy& t, float dmg, HitZone zone, Player& player) {
    float mult = (zone == HitZone::Head) ? 2.2f : (zone == HitZone::Legs ? 0.72f : 1.0f);
    float finalDmg = dmg * mult;
    t.hp -= finalDmg;
    t.hitFlash = 1.0f;
    totalHits_++;
    hitEvent_ = true;
    hitEventHead_ = (zone == HitZone::Head);

    bool killed = false;
    int pts = 0;
    if (t.hp <= 0.0f) {
        t.alive = false;
        t.respawnTimer = 4.5f;
        totalKills_++;
        pts = (zone == HitZone::Head) ? 150 : 100;
        matchScore_ += pts;
        player.AddCredits(zone == HitZone::Head ? 60 : 40);
        killed = true;
    }

    hitFeedback_ = {0.35f, zone == HitZone::Head, killed, finalDmg, pts};
}

void WeaponSystem::RegisterBotHit(Bot& b, float dmg, HitZone zone, BotSystem& bots, Player& player, bool explosive) {
    float mult = (zone == HitZone::Head) ? 2.25f : (zone == HitZone::Legs ? 0.72f : 1.0f);
    float finalDmg = dmg * mult;
    bool wasAlive = b.alive;
    bots.OnBotDamagedByPlayer(b, finalDmg);
    totalHits_++;
    hitEvent_ = true;
    hitEventHead_ = (zone == HitZone::Head);

    bool killed = wasAlive && !b.alive;
    int pts = 0;
    if (killed) {
        totalKills_++;
        currentStreak_++;
        if (currentStreak_ > bestStreak_) bestStreak_ = currentStreak_;

        bool hs = (zone == HitZone::Head);
        pts = 100 + (hs ? 75 : 0) + (explosive ? 50 : 0) + std::min(150, (currentStreak_ - 1) * 25);
        int cred = (hs ? 110 : 75) + (explosive ? 35 : 0) + std::min(60, (currentStreak_ - 1) * 10);
        matchScore_ += pts;
        player.AddCredits(cred);

        std::string wname = slots_[currentIndex_].def ? slots_[currentIndex_].def->name : "Weapon";
        std::string line = wname + (hs ? " [HS] " : (explosive ? " [BLAST] " : " ")) + "-> Enemy +" + std::to_string(pts);
        PushKillFeed(line, hs, explosive);
    }

    hitFeedback_ = {0.38f, zone == HitZone::Head, killed, finalDmg, pts};
}

} // namespace lf::gameplay
