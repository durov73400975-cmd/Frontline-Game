#include "prop_library.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace lf::world {

namespace {

constexpr const char* kMatNames[static_cast<size_t>(PropMaterialKind::Count)] = {
    "wood_oak",
    "plastic_matte",
    "glass_tinted",
    "fabric_weave",
    "concrete_smooth",
    "metal_brushed",
};

constexpr float kSmallCull  = 65.0f;
constexpr float kMedCull    = 95.0f;
constexpr float kLargeCull  = 145.0f;

const std::array<PropMeta, static_cast<size_t>(PropId::Count)> kPropMeta = {{
    // Household (10)
    {"kettle",          "Електрочайник",        "assets/models/props_v25/household/kettle.glb",          PropCategory::Household,   PropMaterialKind::Metal,    PROP_ACT_INSPECT | PROP_ACT_MOVE | PROP_ACT_USE,  {0.135f, 0.119f, 0.096f}, 0.237f, kSmallCull, false},
    {"pot_pan_set",     "Каструля і сковорода", "assets/models/props_v25/household/pot_pan_set.glb",     PropCategory::Household,   PropMaterialKind::Metal,    PROP_ACT_INSPECT | PROP_ACT_MOVE,                 {0.362f, 0.092f, 0.140f}, 0.183f, kSmallCull, false},
    {"dinner_plates",   "Набір тарілок",        "assets/models/props_v25/household/dinner_plates.glb",   PropCategory::Household,   PropMaterialKind::Plastic,  PROP_ACT_INSPECT | PROP_ACT_MOVE,                 {0.227f, 0.038f, 0.126f}, 0.075f, kSmallCull, false},
    {"mug_cup",         "Чашка",                "assets/models/props_v25/household/mug_cup.glb",         PropCategory::Household,   PropMaterialKind::Plastic,  PROP_ACT_INSPECT | PROP_ACT_MOVE | PROP_ACT_USE,  {0.057f, 0.052f, 0.041f}, 0.104f, kSmallCull, false},
    {"microwave",       "Мікрохвильовка",       "assets/models/props_v25/household/microwave.glb",       PropCategory::Household,   PropMaterialKind::Metal,    PROP_ACT_INSPECT | PROP_ACT_OPEN | PROP_ACT_USE,  {0.260f, 0.160f, 0.196f}, 0.320f, kSmallCull, false},
    {"fridge",          "Холодильник",          "assets/models/props_v25/household/fridge.glb",          PropCategory::Household,   PropMaterialKind::Metal,    PROP_ACT_INSPECT | PROP_ACT_OPEN | PROP_ACT_USE,  {0.350f, 0.910f, 0.375f}, 1.820f, kMedCull,   true},
    {"washing_machine", "Пральна машина",       "assets/models/props_v25/household/washing_machine.glb", PropCategory::Household,   PropMaterialKind::Metal,    PROP_ACT_INSPECT | PROP_ACT_OPEN | PROP_ACT_USE,  {0.300f, 0.425f, 0.299f}, 0.850f, kMedCull,   false},
    {"toolbox",         "Ящик з інструментами", "assets/models/props_v25/household/toolbox.glb",         PropCategory::Household,   PropMaterialKind::Metal,    PROP_ACT_INSPECT | PROP_ACT_OPEN | PROP_ACT_MOVE, {0.243f, 0.138f, 0.118f}, 0.275f, kSmallCull, false},
    {"hammer_wrench",   "Молоток і ключ",       "assets/models/props_v25/household/hammer_wrench.glb",   PropCategory::Household,   PropMaterialKind::Metal,    PROP_ACT_INSPECT | PROP_ACT_MOVE | PROP_ACT_USE,  {0.177f, 0.017f, 0.113f}, 0.034f, kSmallCull, false},
    {"floor_lamp",      "Торшер",               "assets/models/props_v25/household/floor_lamp.glb",      PropCategory::Household,   PropMaterialKind::Fabric,   PROP_ACT_INSPECT | PROP_ACT_USE,                  {0.240f, 0.855f, 0.240f}, 1.710f, kMedCull,   false},
    // Electronics (7)
    {"smartphone",      "Смартфон",             "assets/models/props_v25/electronics/smartphone.glb",      PropCategory::Electronics, PropMaterialKind::Glass,    PROP_ACT_INSPECT | PROP_ACT_MOVE | PROP_ACT_USE,  {0.038f, 0.007f, 0.079f}, 0.014f, kSmallCull, false},
    {"landline_phone",  "Стаціонарний телефон", "assets/models/props_v25/electronics/landline_phone.glb",  PropCategory::Electronics, PropMaterialKind::Plastic,  PROP_ACT_INSPECT | PROP_ACT_USE,                  {0.090f, 0.060f, 0.113f}, 0.119f, kSmallCull, false},
    {"laptop",          "Ноутбук",              "assets/models/props_v25/electronics/laptop.glb",          PropCategory::Electronics, PropMaterialKind::Metal,    PROP_ACT_INSPECT | PROP_ACT_OPEN | PROP_ACT_MOVE | PROP_ACT_USE, {0.175f, 0.122f, 0.124f}, 0.243f, kSmallCull, false},
    {"desktop_monitor", "Монітор",              "assets/models/props_v25/electronics/desktop_monitor.glb", PropCategory::Electronics, PropMaterialKind::Plastic,  PROP_ACT_INSPECT | PROP_ACT_USE,                  {0.310f, 0.237f, 0.090f}, 0.474f, kSmallCull, false},
    {"crt_tv",          "Телевізор (ЕПТ)",      "assets/models/props_v25/electronics/crt_tv.glb",          PropCategory::Electronics, PropMaterialKind::Plastic,  PROP_ACT_INSPECT | PROP_ACT_USE,                  {0.290f, 0.356f, 0.261f}, 0.712f, kMedCull,   false},
    {"flat_tv",         "Телевізор LED",        "assets/models/props_v25/electronics/flat_tv.glb",         PropCategory::Electronics, PropMaterialKind::Glass,    PROP_ACT_INSPECT | PROP_ACT_USE,                  {0.590f, 0.361f, 0.124f}, 0.722f, kMedCull,   false},
    {"radio_receiver",  "Радіоприймач",         "assets/models/props_v25/electronics/radio_receiver.glb",  PropCategory::Electronics, PropMaterialKind::Wood,     PROP_ACT_INSPECT | PROP_ACT_MOVE | PROP_ACT_USE,  {0.160f, 0.209f, 0.087f}, 0.417f, kSmallCull, false},
    // Furniture (10)
    {"dining_table",    "Обідній стіл",         "assets/models/props_v25/furniture/dining_table.glb",      PropCategory::Furniture,   PropMaterialKind::Wood,     PROP_ACT_INSPECT,                                 {0.825f, 0.389f, 0.450f}, 0.777f, kMedCull,   false},
    {"office_desk",     "Офісний стіл",         "assets/models/props_v25/furniture/office_desk.glb",       PropCategory::Furniture,   PropMaterialKind::Wood,     PROP_ACT_INSPECT | PROP_ACT_OPEN,                 {0.750f, 0.381f, 0.380f}, 0.762f, kMedCull,   false},
    {"wooden_chair",    "Дерев'яний стілець",   "assets/models/props_v25/furniture/wooden_chair.glb",      PropCategory::Furniture,   PropMaterialKind::Wood,     PROP_ACT_INSPECT | PROP_ACT_MOVE,                 {0.220f, 0.460f, 0.220f}, 0.920f, kSmallCull, false},
    {"office_chair",    "Офісне крісло",        "assets/models/props_v25/furniture/office_chair.glb",      PropCategory::Furniture,   PropMaterialKind::Fabric,   PROP_ACT_INSPECT | PROP_ACT_MOVE,                 {0.291f, 0.531f, 0.293f}, 1.061f, kSmallCull, false},
    {"wardrobe",        "Шафа",                 "assets/models/props_v25/furniture/wardrobe.glb",          PropCategory::Furniture,   PropMaterialKind::Wood,     PROP_ACT_INSPECT | PROP_ACT_OPEN,                 {0.680f, 0.994f, 0.323f}, 1.988f, kMedCull,   true},
    {"sofa_3seat",      "Диван тримісний",      "assets/models/props_v25/furniture/sofa_3seat.glb",        PropCategory::Furniture,   PropMaterialKind::Fabric,   PROP_ACT_INSPECT,                                 {1.080f, 0.475f, 0.445f}, 0.950f, kMedCull,   false},
    {"armchair",        "Крісло",               "assets/models/props_v25/furniture/armchair.glb",          PropCategory::Furniture,   PropMaterialKind::Fabric,   PROP_ACT_INSPECT | PROP_ACT_MOVE,                 {0.440f, 0.470f, 0.410f}, 0.940f, kMedCull,   false},
    {"bed_double",      "Двоспальне ліжко",     "assets/models/props_v25/furniture/bed_double.glb",        PropCategory::Furniture,   PropMaterialKind::Fabric,   PROP_ACT_INSPECT,                                 {0.870f, 0.530f, 1.068f}, 1.060f, kMedCull,   false},
    {"bookshelf",       "Книжкова полиця",      "assets/models/props_v25/furniture/bookshelf.glb",         PropCategory::Furniture,   PropMaterialKind::Wood,     PROP_ACT_INSPECT,                                 {0.500f, 0.920f, 0.170f}, 1.840f, kMedCull,   true},
    {"nightstand",      "Тумбочка",             "assets/models/props_v25/furniture/nightstand.glb",        PropCategory::Furniture,   PropMaterialKind::Wood,     PROP_ACT_INSPECT | PROP_ACT_OPEN,                 {0.280f, 0.276f, 0.252f}, 0.552f, kSmallCull, false},
    // Street & Urban (8)
    {"trash_bin",         "Урна",               "assets/models/props_v25/street/trash_bin.glb",            PropCategory::Street,      PropMaterialKind::Metal,    PROP_ACT_INSPECT | PROP_ACT_OPEN,                 {0.260f, 0.420f, 0.205f}, 0.840f, kMedCull,   false},
    {"park_lamp_ornate",  "Парковий ліхтар",    "assets/models/props_v25/street/park_lamp_ornate.glb",     PropCategory::Street,      PropMaterialKind::Metal,    PROP_ACT_INSPECT | PROP_ACT_USE,                  {0.240f, 1.955f, 0.209f}, 3.910f, kLargeCull, false},
    {"road_sign_stop",    "Знак СТОП",          "assets/models/props_v25/street/road_sign_stop.glb",       PropCategory::Street,      PropMaterialKind::Metal,    PROP_ACT_INSPECT,                                 {0.360f, 1.320f, 0.048f}, 2.640f, kLargeCull, false},
    {"road_sign_info",    "Інформаційний знак", "assets/models/props_v25/street/road_sign_info.glb",       PropCategory::Street,      PropMaterialKind::Metal,    PROP_ACT_INSPECT,                                 {0.310f, 1.305f, 0.051f}, 2.610f, kLargeCull, false},
    {"fence_metal_panel", "Металева огорожа",   "assets/models/props_v25/street/fence_metal_panel.glb",    PropCategory::Street,      PropMaterialKind::Metal,    PROP_ACT_INSPECT,                                 {1.240f, 0.850f, 0.040f}, 1.700f, kLargeCull, false},
    {"fence_concrete",    "Бетонний паркан",    "assets/models/props_v25/street/fence_concrete.glb",       PropCategory::Street,      PropMaterialKind::Concrete, PROP_ACT_INSPECT,                                 {1.560f, 1.050f, 0.120f}, 2.100f, kLargeCull, true},
    {"bus_shelter_v25",   "Зупинка транспорту", "assets/models/props_v25/street/bus_shelter_v25.glb",      PropCategory::Street,      PropMaterialKind::Glass,    PROP_ACT_INSPECT,                                 {2.090f, 1.295f, 0.870f}, 2.590f, kLargeCull, false},
    {"fire_hydrant",      "Пожежний гідрант",   "assets/models/props_v25/street/fire_hydrant.glb",         PropCategory::Street,      PropMaterialKind::Metal,    PROP_ACT_INSPECT,                                 {0.160f, 0.398f, 0.154f}, 0.795f, kMedCull,   false},
    // Medical (5)
    {"stretcher",        "Медичні ноші",        "assets/models/props_v25/medical/stretcher.glb",           PropCategory::Medical,     PropMaterialKind::Metal,    PROP_ACT_INSPECT | PROP_ACT_MOVE,                 {0.362f, 0.405f, 1.140f}, 0.810f, kMedCull,   false},
    {"medicine_cabinet", "Аптечна шафа",        "assets/models/props_v25/medical/medicine_cabinet.glb",    PropCategory::Medical,     PropMaterialKind::Glass,    PROP_ACT_INSPECT | PROP_ACT_OPEN | PROP_ACT_USE,  {0.490f, 0.880f, 0.239f}, 1.760f, kMedCull,   true},
    {"hospital_bed",     "Лікарняне ліжко",     "assets/models/props_v25/medical/hospital_bed.glb",        PropCategory::Medical,     PropMaterialKind::Fabric,   PROP_ACT_INSPECT,                                 {0.535f, 0.575f, 1.070f}, 1.150f, kMedCull,   false},
    {"iv_drip_stand",    "Штатив крапельниці",  "assets/models/props_v25/medical/iv_drip_stand.glb",       PropCategory::Medical,     PropMaterialKind::Metal,    PROP_ACT_INSPECT | PROP_ACT_MOVE,                 {0.264f, 0.943f, 0.292f}, 1.886f, kSmallCull, false},
    {"ecg_monitor",      "ЕКГ-монітор",         "assets/models/props_v25/medical/ecg_monitor.glb",         PropCategory::Medical,     PropMaterialKind::Plastic,  PROP_ACT_INSPECT | PROP_ACT_USE,                  {0.250f, 0.690f, 0.250f}, 1.380f, kSmallCull, false},
    // Industrial (6)
    {"wooden_crate",        "Дерев'яний ящик",    "assets/models/props_v25/industrial/wooden_crate.glb",        PropCategory::Industrial, PropMaterialKind::Wood,  PROP_ACT_INSPECT | PROP_ACT_OPEN | PROP_ACT_MOVE, {0.475f, 0.434f, 0.493f}, 0.867f, kMedCull,   false},
    {"shipping_container",  "Морський контейнер", "assets/models/props_v25/industrial/shipping_container.glb",  PropCategory::Industrial, PropMaterialKind::Metal, PROP_ACT_INSPECT | PROP_ACT_OPEN,                 {1.280f, 1.300f, 3.090f}, 2.600f, kLargeCull, true},
    {"wooden_pallet",       "Палета",             "assets/models/props_v25/industrial/wooden_pallet.glb",       PropCategory::Industrial, PropMaterialKind::Wood,  PROP_ACT_INSPECT | PROP_ACT_MOVE,                 {0.600f, 0.064f, 0.500f}, 0.127f, kMedCull,   false},
    {"oil_barrel",          "Металева бочка",     "assets/models/props_v25/industrial/oil_barrel.glb",          PropCategory::Industrial, PropMaterialKind::Metal, PROP_ACT_INSPECT | PROP_ACT_MOVE,                 {0.305f, 0.453f, 0.301f}, 0.905f, kMedCull,   false},
    {"generator_unit",      "Дизель-генератор",   "assets/models/props_v25/industrial/generator_unit.glb",      PropCategory::Industrial, PropMaterialKind::Metal, PROP_ACT_INSPECT | PROP_ACT_USE,                  {0.900f, 0.705f, 0.460f}, 1.410f, kLargeCull, true},
    {"forklift_pallet_jack","Рокла (візок)",      "assets/models/props_v25/industrial/forklift_pallet_jack.glb",PropCategory::Industrial, PropMaterialKind::Metal, PROP_ACT_INSPECT | PROP_ACT_MOVE,                 {0.280f, 0.568f, 0.707f}, 1.136f, kMedCull,   false},
    // Public / Shop / School / Office / Decor (6)
    {"shop_shelf",       "Торговий стелаж",     "assets/models/props_v25/public/shop_shelf.glb",       PropCategory::Public, PropMaterialKind::Metal,    PROP_ACT_INSPECT,                 {0.900f, 0.980f, 0.430f}, 1.960f, kMedCull,   true},
    {"checkout_counter", "Касова стійка",       "assets/models/props_v25/public/checkout_counter.glb", PropCategory::Public, PropMaterialKind::Plastic,  PROP_ACT_INSPECT | PROP_ACT_USE,  {1.100f, 0.670f, 0.390f}, 1.340f, kMedCull,   false},
    {"school_desk",      "Шкільна парта",       "assets/models/props_v25/public/school_desk.glb",      PropCategory::Public, PropMaterialKind::Wood,     PROP_ACT_INSPECT,                 {0.600f, 0.379f, 0.260f}, 0.758f, kMedCull,   false},
    {"chalkboard",       "Класна дошка",        "assets/models/props_v25/public/chalkboard.glb",       PropCategory::Public, PropMaterialKind::Wood,     PROP_ACT_INSPECT,                 {1.600f, 0.645f, 0.084f}, 1.290f, kMedCull,   false},
    {"filing_cabinet",   "Архівна шафа",        "assets/models/props_v25/public/filing_cabinet.glb",   PropCategory::Public, PropMaterialKind::Metal,    PROP_ACT_INSPECT | PROP_ACT_OPEN, {0.240f, 0.660f, 0.327f}, 1.320f, kMedCull,   true},
    {"park_fountain",    "Парковий фонтан",     "assets/models/props_v25/public/park_fountain.glb",    PropCategory::Public, PropMaterialKind::Concrete, PROP_ACT_INSPECT | PROP_ACT_USE,  {1.920f, 0.940f, 1.920f}, 1.880f, kLargeCull, false},
}};

Color TintScale(Color c, float k) {
    return Color{
        static_cast<unsigned char>(std::clamp(c.r * k, 12.0f, 255.0f)),
        static_cast<unsigned char>(std::clamp(c.g * k, 12.0f, 255.0f)),
        static_cast<unsigned char>(std::clamp(c.b * k, 12.0f, 255.0f)),
        c.a
    };
}

} // namespace

PropLibraryManager::~PropLibraryManager() {
    UnloadAll();
}

const PropMeta& PropLibraryManager::GetMeta(PropId id) {
    const size_t idx = static_cast<size_t>(id);
    return kPropMeta[idx < kPropMeta.size() ? idx : 0];
}

const Model* PropLibraryManager::GetModel(PropId id) const {
    const size_t idx = static_cast<size_t>(id);
    if (idx >= loaded_.size() || !loaded_[idx]) return nullptr;
    return &models_[idx];
}

const PropPbrSet* PropLibraryManager::GetMaterialTextures(PropMaterialKind mat) const {
    const size_t idx = static_cast<size_t>(mat);
    if (idx >= matSets_.size() || !matSets_[idx].loaded) return nullptr;
    return &matSets_[idx];
}

void PropLibraryManager::LoadAll(Shader sharedPbrShader, bool hasSharedShader) {
    if (initialized_) return;
    initialized_ = true;
    loadedModelCount_ = 0;
    loadedTexSetCount_ = 0;

    // 1. Load 6 PBR material texture sets (wood, plastic, glass, fabric, concrete, metal)
    for (size_t i = 0; i < static_cast<size_t>(PropMaterialKind::Count); ++i) {
        std::string base = std::string("assets/textures/props_v25/") + kMatNames[i];
        std::string alb = base + "_albedo.png";
        std::string nrm = base + "_normal.png";
        std::string rgh = base + "_roughness.png";
        if (FileExists(alb.c_str())) {
            auto setup = [](Texture2D& t) {
                if (t.id == 0) return;
                SetTextureWrap(t, TEXTURE_WRAP_REPEAT);
#if defined(PLATFORM_ANDROID)
                SetTextureFilter(t, TEXTURE_FILTER_BILINEAR);
#else
                GenTextureMipmaps(&t);
                SetTextureFilter(t, TEXTURE_FILTER_TRILINEAR);
#endif
            };
            matSets_[i].albedo = LoadTexture(alb.c_str());
            setup(matSets_[i].albedo);
            if (FileExists(nrm.c_str())) {
                matSets_[i].normal = LoadTexture(nrm.c_str());
                setup(matSets_[i].normal);
            }
            if (FileExists(rgh.c_str())) {
                matSets_[i].roughness = LoadTexture(rgh.c_str());
                setup(matSets_[i].roughness);
            }
            matSets_[i].loaded = (matSets_[i].albedo.id != 0);
            if (matSets_[i].loaded) loadedTexSetCount_++;
        }
    }

    // 2. Load all 52 distinct GLB prop models
    for (size_t i = 0; i < static_cast<size_t>(PropId::Count); ++i) {
        const char* path = kPropMeta[i].path;
        if (!path || !FileExists(path)) continue;
        Model m = LoadModel(path);
        if (m.meshCount > 0) {
            if (hasSharedShader && sharedPbrShader.id != 0 && m.materials && m.materialCount > 0) {
                for (int mi = 0; mi < m.materialCount; ++mi) {
                    m.materials[mi].shader = sharedPbrShader;
                }
            }
            models_[i] = m;
            loaded_[i] = true;
            loadedModelCount_++;
        }
    }
}

void PropLibraryManager::UnloadAll() {
    if (!initialized_) return;
    for (size_t i = 0; i < static_cast<size_t>(PropId::Count); ++i) {
        if (loaded_[i]) {
            UnloadModel(models_[i]);
            models_[i] = Model{};
            loaded_[i] = false;
        }
    }
    for (auto& s : matSets_) {
        if (s.loaded) {
            if (s.albedo.id != 0) UnloadTexture(s.albedo);
            if (s.normal.id != 0) UnloadTexture(s.normal);
            if (s.roughness.id != 0) UnloadTexture(s.roughness);
            s = PropPbrSet{};
        }
    }
    worldProps_.clear();
    carriedIdx_ = -1;
    loadedModelCount_ = 0;
    loadedTexSetCount_ = 0;
    initialized_ = false;
}

void PropLibraryManager::SnapToHeight(PropInstance& inst, float groundY) {
    inst.pos.y = groundY;
    inst.restPos.y = groundY;
}

void PropLibraryManager::ClearWorldProps() {
    worldProps_.clear();
    carriedIdx_ = -1;
    activeRegion_.clear();
}

void PropLibraryManager::PopulateWorldProps(const std::string& mapId,
                                            const std::function<float(float, float)>& heightFn) {
    worldProps_.clear();
    carriedIdx_ = -1;
    activeRegion_ = mapId;

    auto add = [&](PropId id, float x, float z, float yawDeg, float scale = 1.0f, Color tint = WHITE, bool collidable = true) {
        float gy = heightFn ? heightFn(x, z) : 0.0f;
        PropInstance p{};
        p.id = id;
        p.pos = {x, gy, z};
        p.restPos = p.pos;
        p.yawDeg = yawDeg;
        p.baseYawDeg = yawDeg;
        p.scale = scale;
        p.tint = tint;
        p.collidable = collidable;
        worldProps_.push_back(p);
    };

    // Central park & plaza decor (logical across Berdyansk / Kharkiv / Donetsk)
    add(PropId::ParkFountain, 0.0f, 0.0f, 0.0f, 1.0f);
    for (int i = 0; i < 4; ++i) {
        float a = i * 1.5707963f + 0.785398f;
        add(PropId::ParkLampOrnate, std::cos(a) * 6.5f, std::sin(a) * 6.5f, 0.0f);
        add(PropId::TrashBin,       std::cos(a) * 8.2f, std::sin(a) * 8.2f, a * 57.2958f);
    }

    // Street furniture, bus shelters, signs & hydrants along main avenue
    add(PropId::BusShelterV25, -14.0f, 12.0f, 0.0f);
    add(PropId::TrashBin,      -11.2f, 12.0f, 0.0f);
    add(PropId::RoadSignStop,   13.0f, 12.5f, 180.0f);
    add(PropId::RoadSignInfo,  -17.0f, 12.5f, 0.0f);
    add(PropId::FireHydrant,    10.5f, 10.5f, 0.0f);
    add(PropId::FireHydrant,   -24.0f, -18.0f, 90.0f);

    // Park & yard perimeter fences (metal near square, concrete near industrial edge)
    for (int i = -2; i <= 2; ++i) {
        add(PropId::FenceMetalPanel, i * 2.55f, 19.5f, 0.0f);
    }
    for (int i = 0; i < 3; ++i) {
        add(PropId::FenceConcrete, -44.0f, -16.0f - i * 3.15f, 90.0f);
    }

    // Industrial logistics yard (crates, container, pallets, barrels, generator, pallet jack)
    add(PropId::ShippingContainer, -48.0f, -24.0f, 0.0f);
    add(PropId::WoodenPallet,      -42.0f, -21.0f, 12.0f);
    add(PropId::WoodenCrate,       -42.0f, -21.0f, 12.0f, 0.92f);
    worldProps_.back().pos.y = (heightFn ? heightFn(-42.0f, -21.0f) : 0.0f) + 0.127f; // stack cleanly on pallet!
    worldProps_.back().restPos.y = worldProps_.back().pos.y;
    add(PropId::WoodenCrate,       -40.5f, -22.2f, -8.0f);
    add(PropId::OilBarrel,         -43.5f, -25.0f, 0.0f);
    add(PropId::OilBarrel,         -42.8f, -25.4f, 45.0f);
    add(PropId::GeneratorUnit,     -45.0f, -31.0f, 90.0f);
    add(PropId::ForkliftPalletJack,-40.5f, -20.2f, 25.0f);

    // Outside hospital yard: stretcher & emergency supply crate
    add(PropId::Stretcher,   -26.0f, -22.5f, 90.0f);
    add(PropId::WoodenCrate, -28.0f, -22.5f, 0.0f, 0.85f);

    // Region-specific extra accents
    if (mapId == "berdyansk") {
        add(PropId::ShippingContainer, 42.0f, 14.0f, 90.0f, 1.0f, Color{220, 185, 165, 255});
        add(PropId::ParkLampOrnate,    22.0f, 14.0f, 0.0f);
    } else if (mapId == "donetsk") {
        add(PropId::GeneratorUnit,     44.0f, -18.0f, 0.0f);
        add(PropId::OilBarrel,         41.5f, -18.0f, 0.0f);
        add(PropId::FenceConcrete,     46.0f, -14.0f, 90.0f);
    } else { // kharkiv
        add(PropId::BusShelterV25,     18.0f, -14.0f, 180.0f);
        add(PropId::RoadSignInfo,      21.5f, -14.0f, 180.0f);
        add(PropId::ParkLampOrnate,   -18.0f, -14.0f, 0.0f);
    }
}

void PropLibraryManager::UpdateProps(std::vector<PropInstance>& props, float dt, Vector3 playerPos,
                                     Vector3 camForward, const std::function<float(float, float)>& heightFn) {
    if (dt <= 0.0f) return;
    const float kSmooth = std::min(1.0f, dt * 8.0f);
    for (auto& p : props) {
        const float targetOpen = p.isOpen ? 1.0f : 0.0f;
        p.openAmt += (targetOpen - p.openAmt) * kSmooth;

        const float targetInsp = p.isInspecting ? 1.0f : 0.0f;
        p.inspectAmt += (targetInsp - p.inspectAmt) * kSmooth;

        if (p.isUsed || p.id == PropId::ParkFountain || p.id == PropId::EcgMonitor) {
            p.usePhase += dt * (p.id == PropId::EcgMonitor ? 4.2f : 2.5f);
        }

        if (p.isCarried) {
            float fl = std::sqrt(camForward.x * camForward.x + camForward.z * camForward.z);
            float fx = (fl > 1e-3f) ? camForward.x / fl : 0.0f;
            float fz = (fl > 1e-3f) ? camForward.z / fl : -1.0f;
            Vector3 target{playerPos.x + fx * 1.45f, playerPos.y - 0.35f, playerPos.z + fz * 1.45f};
            if (heightFn) {
                float gy = heightFn(target.x, target.z);
                target.y = std::max(gy + 0.15f, target.y);
            }
            p.pos.x += (target.x - p.pos.x) * std::min(1.0f, dt * 12.0f);
            p.pos.y += (target.y - p.pos.y) * std::min(1.0f, dt * 12.0f);
            p.pos.z += (target.z - p.pos.z) * std::min(1.0f, dt * 12.0f);
            p.yawDeg = std::atan2(fx, fz) * 57.2958f;
        } else if (p.isInspecting) {
            p.yawDeg += dt * 48.0f;
        } else {
            // Smoothly settle yaw back to rest yaw when inspection ends
            float diff = p.baseYawDeg - p.yawDeg;
            while (diff > 180.0f) diff -= 360.0f;
            while (diff < -180.0f) diff += 360.0f;
            if (std::fabs(diff) > 0.25f && p.inspectAmt < 0.05f) {
                p.yawDeg += diff * kSmooth;
            }
        }
    }
}

void PropLibraryManager::Update(float dt, Vector3 playerPos, Vector3 camForward,
                                const std::function<float(float, float)>& heightFn) {
    UpdateProps(worldProps_, dt, playerPos, camForward, heightFn);
}

void PropLibraryManager::RenderProps(const std::vector<PropInstance>& props, Vector3 camPos,
                                     float lightMul, bool isNight) const {
    if (props.empty()) return;

    // Build visible index list & sort by PropId to batch state switches
    static thread_local std::vector<size_t> visible;
    visible.clear();
    visible.reserve(props.size());

    for (size_t i = 0; i < props.size(); ++i) {
        const auto& p = props[i];
        const auto& meta = GetMeta(p.id);
        float dx = p.pos.x - camPos.x;
        float dz = p.pos.z - camPos.z;
        float maxD = meta.cullDist;
        if (dx * dx + dz * dz <= maxD * maxD) {
            visible.push_back(i);
        }
    }
    std::sort(visible.begin(), visible.end(), [&](size_t a, size_t b) {
        return static_cast<uint8_t>(props[a].id) < static_cast<uint8_t>(props[b].id);
    });

    int rendered = 0;
    for (size_t idx : visible) {
        const auto& p = props[idx];
        const size_t mid = static_cast<size_t>(p.id);
        const auto& meta = kPropMeta[mid];

        // Compute animated transform offset (inspect lift, open tilt/slide, active subtle hum)
        Vector3 drawPos = p.pos;
        float drawYaw = p.yawDeg;
        float drawScale = p.scale;

        if (p.inspectAmt > 0.001f) {
            drawPos.y += p.inspectAmt * 0.45f;
        }
        if (p.openAmt > 0.001f) {
            // Subtle open displacement/rotation cue for containers, cabinets, laptops, drawers
            drawYaw += p.openAmt * 18.0f;
            drawPos.y += std::sin(p.openAmt * 3.14159f) * 0.025f;
        }
        if (p.isUsed && p.id == PropId::GeneratorUnit) {
            drawPos.y += std::sin(p.usePhase * 18.0f) * 0.004f;
        }

        float effLight = lightMul;
        if ((p.isUsed || (isNight && p.id == PropId::ParkLampOrnate)) &&
            (meta.interactFlags & PROP_ACT_USE)) {
            effLight = std::max(effLight, 1.05f);
        }
        Color col = TintScale(p.tint, effLight);

        if (loaded_[mid]) {
            DrawModelEx(models_[mid], drawPos, {0.0f, 1.0f, 0.0f}, drawYaw,
                        {drawScale, drawScale, drawScale}, col);
        } else {
            // Safe fallback box if GLB was not loaded
            Vector3 c{drawPos.x, drawPos.y + meta.height * 0.5f * drawScale, drawPos.z};
            DrawCube(c, meta.halfExtents.x * 2.0f * drawScale, meta.height * drawScale,
                     meta.halfExtents.z * 2.0f * drawScale, col);
        }

        // Animated emissive visual feedback for active lamps / fountains / electronics
        if (isNight && (p.id == PropId::ParkLampOrnate || (p.id == PropId::FloorLamp && p.isUsed))) {
            float glowY = drawPos.y + (p.id == PropId::ParkLampOrnate ? 3.55f : 1.54f) * drawScale;
            DrawSphereEx({drawPos.x, glowY, drawPos.z}, 0.55f * drawScale, 6, 8, Color{255, 224, 140, 72});
        }
        if (p.id == PropId::ParkFountain) {
            float sprayH = 0.35f + 0.14f * std::sin(p.usePhase * 2.0f);
            DrawCylinder({drawPos.x, drawPos.y + 1.56f + sprayH * 0.5f, drawPos.z},
                         0.06f, 0.22f, sprayH, 8, Color{150, 215, 240, 145});
        }
        if (p.isUsed && p.id == PropId::RadioReceiver) {
            float pulse = 0.5f + 0.5f * std::sin(p.usePhase * 3.0f);
            DrawSphereEx({drawPos.x, drawPos.y + 0.42f, drawPos.z}, 0.06f + pulse * 0.05f, 4, 6,
                         Color{255, 210, 90, 95});
        }
        rendered++;
    }
    lastRenderedCount_ = rendered;
}

void PropLibraryManager::Render(Vector3 camPos, float lightMul, bool isNight) const {
    RenderProps(worldProps_, camPos, lightMul, isNight);
}

bool PropLibraryManager::ResolveCircleCollision(Vector3& pos, float radius) const {
    bool hit = false;
    for (const auto& p : worldProps_) {
        if (!p.collidable || p.isCarried) continue;
        const auto& meta = GetMeta(p.id);
        float hx = meta.halfExtents.x * p.scale;
        float hz = meta.halfExtents.z * p.scale;
        // Skip very flat/small items so player never snags on a mug or smartphone
        if (meta.height * p.scale < 0.35f || (hx < 0.14f && hz < 0.14f)) continue;

        float dx = pos.x - p.pos.x;
        float dz = pos.z - p.pos.z;
        float rad = std::min(hx, hz) + radius * 0.55f;
        // Fast bounding reject
        if (std::fabs(dx) > hx + radius || std::fabs(dz) > hz + radius) continue;

        // Rotate into local AABB space
        float yr = -p.yawDeg * 0.0174532925f;
        float cy = std::cos(yr), sy = std::sin(yr);
        float lx = dx * cy - dz * sy;
        float lz = dx * sy + dz * cy;
        float cx = std::clamp(lx, -hx, hx);
        float cz = std::clamp(lz, -hz, hz);
        float ex = lx - cx;
        float ez = lz - cz;
        float d2 = ex * ex + ez * ez;
        if (d2 < radius * radius) {
            float d = std::sqrt(d2);
            float push = radius - d;
            float nx = (d > 1e-4f) ? ex / d : 0.0f;
            float nz = (d > 1e-4f) ? ez / d : 1.0f;
            float wx = nx * cy + nz * sy;
            float wz = -nx * sy + nz * cy;
            pos.x += wx * push;
            pos.z += wz * push;
            (void)rad;
            hit = true;
        }
    }
    return hit;
}

int PropLibraryManager::FindNearestInteractable(const std::vector<PropInstance>& props,
                                                Vector3 playerPos, float maxDist) const {
    float bestD2 = maxDist * maxDist;
    int best = -1;
    for (int i = 0; i < static_cast<int>(props.size()); ++i) {
        const auto& p = props[i];
        if (GetMeta(p.id).interactFlags == PROP_ACT_NONE) continue;
        float dx = p.pos.x - playerPos.x;
        float dz = p.pos.z - playerPos.z;
        float dy = (p.pos.y + GetMeta(p.id).halfExtents.y) - playerPos.y;
        float d2 = dx * dx + dz * dz + dy * dy * 0.25f;
        if (d2 <= bestD2) {
            bestD2 = d2;
            best = i;
        }
    }
    return best;
}

bool PropLibraryManager::ToggleOpenNearest(std::vector<PropInstance>& props, Vector3 playerPos, float maxDist) {
    int idx = FindNearestInteractable(props, playerPos, maxDist);
    if (idx < 0) return false;
    if ((GetMeta(props[idx].id).interactFlags & PROP_ACT_OPEN) == 0) return false;
    props[idx].isOpen = !props[idx].isOpen;
    return true;
}

bool PropLibraryManager::ToggleInspectNearest(std::vector<PropInstance>& props, Vector3 playerPos, float maxDist) {
    int idx = FindNearestInteractable(props, playerPos, maxDist);
    if (idx < 0) return false;
    props[idx].isInspecting = !props[idx].isInspecting;
    return true;
}

bool PropLibraryManager::ToggleUseNearest(std::vector<PropInstance>& props, Vector3 playerPos, float maxDist) {
    int idx = FindNearestInteractable(props, playerPos, maxDist);
    if (idx < 0) return false;
    if ((GetMeta(props[idx].id).interactFlags & PROP_ACT_USE) == 0) return false;
    props[idx].isUsed = !props[idx].isUsed;
    return true;
}

bool PropLibraryManager::ToggleCarryNearest(std::vector<PropInstance>& props, Vector3 playerPos,
                                            float maxDist, const std::function<float(float, float)>& heightFn) {
    // Release if already carrying something in this list
    for (int i = 0; i < static_cast<int>(props.size()); ++i) {
        if (props[i].isCarried) {
            props[i].isCarried = false;
            props[i].isInspecting = false;
            if (heightFn) {
                SnapToHeight(props[i], heightFn(props[i].pos.x, props[i].pos.z));
            }
            props[i].restPos = props[i].pos;
            props[i].baseYawDeg = props[i].yawDeg;
            carriedIdx_ = -1;
            return true;
        }
    }
    int idx = FindNearestInteractable(props, playerPos, maxDist);
    if (idx < 0) return false;
    if ((GetMeta(props[idx].id).interactFlags & PROP_ACT_MOVE) == 0) return false;
    props[idx].isCarried = true;
    carriedIdx_ = idx;
    return true;
}

std::string PropLibraryManager::GetNearestPrompt(const std::vector<PropInstance>& props,
                                                 Vector3 playerPos, float maxDist) const {
    int idx = FindNearestInteractable(props, playerPos, maxDist);
    if (idx < 0) return {};
    const auto& p = props[idx];
    const auto& meta = GetMeta(p.id);
    std::string s = meta.displayName;
    if (p.isCarried) {
        s += " [G] Поставити";
        return s;
    }
    if (meta.interactFlags & PROP_ACT_OPEN) s += p.isOpen ? " [E] Закрити" : " [E] Відкрити";
    if (meta.interactFlags & PROP_ACT_USE)  s += p.isUsed ? " [R] Вимкнути" : " [R] Використати";
    if (meta.interactFlags & PROP_ACT_MOVE) s += " [G] Взяти";
    if (meta.interactFlags & PROP_ACT_INSPECT) s += p.isInspecting ? " [F] Сховати" : " [F] Оглянути";
    return s;
}

} // namespace lf::world
