#include "character_editor_v31.hpp"
#include "ui_font.hpp"
#include "ui_system_v32.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <nlohmann/json.hpp>

#include "raymath.h"
#include "rlgl.h"

namespace lf::appearance {

using json = nlohmann::json;

namespace {

constexpr Color kBgPanel   {10, 16, 24, 246};
constexpr Color kBgCard    {16, 24, 34, 240};
constexpr Color kBtnHover  {34, 50, 66, 248};
constexpr Color kGold      {245, 198, 86, 255};
constexpr Color kGoldDim   {168, 132, 54, 210};
constexpr Color kCyan      {88, 198, 232, 255};
constexpr Color kGreen     {86, 214, 128, 255};
constexpr Color kMuted     {154, 168, 178, 230};

constexpr Color kHairColors[6] = {
    {28, 24, 22, 255},   // Чорний
    {74, 48, 30, 255},   // Темно-русявий
    {138, 98, 56, 255},  // Русявий
    {178, 142, 78, 255}, // Світлий
    {124, 56, 34, 255},  // Рудий
    {146, 150, 156, 255} // Сивий
};

constexpr Color kSkinTones[5] = {
    {236, 206, 182, 255},
    {222, 186, 156, 255},
    {198, 156, 122, 255},
    {162, 118, 86, 255},
    {112, 78, 54, 255}
};

constexpr Color kEyeColors[4] = {
    {76, 128, 168, 255},
    {84, 126, 78, 255},
    {96, 66, 42, 255},
    {118, 126, 134, 255}
};

bool DrawEdBtn(Rectangle r, const char* txt, Color base, Color hov, Color border, int fontSize = 14) {
    bool hover = CheckCollisionPointRec(lf::ui::UiSystemV32::GetMousePos(), r);
    DrawRectangleRounded(r, 0.16f, 8, hover ? hov : base);
    DrawRectangleRoundedLinesEx(r, 0.16f, 8, 1.4f, hover ? border : Fade(border, 0.6f));
    int tw = lf::ui::MeasureTextU(txt, fontSize);
    lf::ui::DrawTextU(txt, static_cast<int>(r.x + (r.width - tw) * 0.5f),
                      static_cast<int>(r.y + (r.height - fontSize) * 0.5f), fontSize, RAYWHITE);
    return hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

void DrawBoxMat(Vector3 c, Vector3 s, Color col, bool glossy = false) {
    DrawCubeV(c, s, col);
    Color wire = glossy ? Color{255, 255, 255, 65} : Color{18, 22, 26, 95};
    DrawCubeWires(c, s.x, s.y, s.z, wire);
}

} // namespace

CharacterEditorV31::CharacterEditorV31() {
    for (int i = 0; i < kPresetCount; ++i) {
        presets_[i].presetName = "Комплект " + std::to_string(i + 1);
        presets_[i].faceModel = i % 5;
        presets_[i].hairStyle = (i + 1) % 6;
        presets_[i].topClothing = i;
        presets_[i].bottomClothing = i % 5;
        presets_[i].headgear = (i == 0) ? 4 : (i % 6);
        presets_[i].outfitKit = i;
    }
    current_ = presets_[0];
    if (!LoadFromFile()) {
        SaveToFile();
    }
}

void CharacterEditorV31::OnOpen() {
    openAnim_ = 0.0f;
    tabAnim_ = 0.0f;
    notice_.clear();
}

void CharacterEditorV31::ApplyKitPreset(int kitIdx) {
    current_.outfitKit = std::clamp(kitIdx, 0, 5);
    switch (current_.outfitKit) {
        case 0: // Цивільний
            current_.topClothing = 0; current_.bottomClothing = 0; current_.headgear = 1; current_.eyewear = 0; current_.gloves = 0; current_.footwear = 0;
            break;
        case 1: // Олива Піксель
            current_.topClothing = 6; current_.bottomClothing = 3; current_.headgear = 4; current_.eyewear = 3; current_.gloves = 2; current_.footwear = 1;
            break;
        case 2: // Міський патруль
            current_.topClothing = 2; current_.bottomClothing = 2; current_.headgear = 5; current_.eyewear = 2; current_.gloves = 1; current_.footwear = 1;
            break;
        case 3: // Пустеля Tan
            current_.topClothing = 3; current_.bottomClothing = 2; current_.headgear = 3; current_.eyewear = 3; current_.gloves = 2; current_.footwear = 2;
            break;
        case 4: // Нічні операції
            current_.topClothing = 6; current_.bottomClothing = 4; current_.headgear = 4; current_.eyewear = 4; current_.gloves = 2; current_.footwear = 1;
            break;
        case 5: // Медик / Рятувальник
            current_.topClothing = 7; current_.bottomClothing = 1; current_.headgear = 2; current_.eyewear = 1; current_.gloves = 1; current_.footwear = 3;
            break;
    }
}

void CharacterEditorV31::SyncToProfile(lf::core::PlayerProfile& profile) const {
    static constexpr const char* kHelmIds[6] = {"none", "cap_civ", "beanie", "boonie", "fast_highcut", "mich_olive"};
    static constexpr const char* kEyeIds[5]  = {"none", "glasses", "aviators", "tac_goggles", "night_ops_nvg"};
    static constexpr const char* kGlvIds[4]  = {"none", "leather_gloves", "tactical_gloves", "fingerless"};
    static constexpr const char* kTopIds[8]  = {"hoodie", "denim_jacket", "leather_jacket", "parka", "flannel", "tshirt", "combat_jacket", "medic_coat"};
    profile.customHelmetId = kHelmIds[std::clamp(current_.headgear, 0, 5)];
    profile.customGogglesId = kEyeIds[std::clamp(current_.eyewear, 0, 4)];
    profile.customGlovesId = kGlvIds[std::clamp(current_.gloves, 0, 3)];
    profile.customVestId = kTopIds[std::clamp(current_.topClothing, 0, 7)];
    profile.gearPreset = std::clamp(current_.outfitKit, 0, 5);
}

void CharacterEditorV31::ApplyPreset(int idx, lf::core::PlayerProfile& profile) {
    if (idx < 0 || idx >= kPresetCount) return;
    activePresetIdx_ = idx;
    current_ = presets_[idx];
    SyncToProfile(profile);
    SaveToFile();
    notice_ = "Завантажено: " + current_.presetName;
}

void CharacterEditorV31::SaveCurrentToPreset(int idx, lf::core::PlayerProfile& profile) {
    if (idx < 0 || idx >= kPresetCount) return;
    activePresetIdx_ = idx;
    current_.presetName = "Комплект " + std::to_string(idx + 1);
    presets_[idx] = current_;
    SyncToProfile(profile);
    SaveToFile();
    notice_ = "Збережено в «" + current_.presetName + "»!";
}

bool CharacterEditorV31::SaveToFile(const std::string& path) const {
    try {
        auto enc = [](const AppearanceLoadout& l) -> json {
            return {
                {"name", l.presetName}, {"face", l.faceModel}, {"hair", l.hairStyle},
                {"hairCol", l.hairColor}, {"skin", l.skinTone}, {"eye", l.eyeColor},
                {"beard", l.facialHair}, {"height", l.heightScale},
                {"top", l.topClothing}, {"bottom", l.bottomClothing},
                {"head", l.headgear}, {"eyewear", l.eyewear},
                {"gloves", l.gloves}, {"footwear", l.footwear}, {"kit", l.outfitKit}
            };
        };
        json j;
        j["version"] = 31;
        j["activePreset"] = activePresetIdx_;
        j["current"] = enc(current_);
        j["presets"] = json::array();
        for (const auto& p : presets_) j["presets"].push_back(enc(p));
        std::ofstream out(path);
        if (!out.is_open()) return false;
        out << j.dump(2);
        return true;
    } catch (...) {
        return false;
    }
}

bool CharacterEditorV31::LoadFromFile(const std::string& path) {
    std::ifstream in(path);
    if (!in.is_open()) return false;
    try {
        auto dec = [](const json& o, AppearanceLoadout& l) {
            l.presetName = o.value("name", l.presetName);
            l.faceModel = std::clamp(o.value("face", l.faceModel), 0, 4);
            l.hairStyle = std::clamp(o.value("hair", l.hairStyle), 0, 5);
            l.hairColor = std::clamp(o.value("hairCol", l.hairColor), 0, 5);
            l.skinTone = std::clamp(o.value("skin", l.skinTone), 0, 4);
            l.eyeColor = std::clamp(o.value("eye", l.eyeColor), 0, 3);
            l.facialHair = std::clamp(o.value("beard", l.facialHair), 0, 3);
            l.heightScale = std::clamp(o.value("height", l.heightScale), 0.94f, 1.06f);
            l.topClothing = std::clamp(o.value("top", l.topClothing), 0, 7);
            l.bottomClothing = std::clamp(o.value("bottom", l.bottomClothing), 0, 4);
            l.headgear = std::clamp(o.value("head", l.headgear), 0, 5);
            l.eyewear = std::clamp(o.value("eyewear", l.eyewear), 0, 4);
            l.gloves = std::clamp(o.value("gloves", l.gloves), 0, 3);
            l.footwear = std::clamp(o.value("footwear", l.footwear), 0, 3);
            l.outfitKit = std::clamp(o.value("kit", l.outfitKit), 0, 5);
        };
        json j;
        in >> j;
        activePresetIdx_ = std::clamp(j.value("activePreset", 0), 0, kPresetCount - 1);
        if (j.contains("current")) dec(j["current"], current_);
        if (j.contains("presets") && j["presets"].is_array()) {
            for (int i = 0; i < kPresetCount && i < static_cast<int>(j["presets"].size()); ++i) {
                dec(j["presets"][i], presets_[i]);
            }
        }
        return true;
    } catch (...) {
        return false;
    }
}

void CharacterEditorV31::RenderCharacter3D(const AppearanceLoadout& l, Vector3 origin, float yawDeg, float timeSec, PreviewAnim anim) const {
    const float sc = l.heightScale;
    const float breath = std::sin(timeSec * 2.1f) * 0.018f;
    const float headTurn = (anim == PreviewAnim::LookAround) ? std::sin(timeSec * 1.4f) * 26.0f : 0.0f;
    const float walkSwing = (anim == PreviewAnim::WalkCycle) ? std::sin(timeSec * 5.2f) * 0.14f : 0.0f;
    const float saluteLift = (anim == PreviewAnim::Salute) ? 0.34f : ((anim == PreviewAnim::ReadyStance) ? 0.16f : 0.0f);

    Color skin = kSkinTones[std::clamp(l.skinTone, 0, 4)];
    Color hair = kHairColors[std::clamp(l.hairColor, 0, 5)];
    Color eye  = kEyeColors[std::clamp(l.eyeColor, 0, 3)];

    static constexpr Color kTopCols[8] = {
        {64,74,88,255},   // Hoodie (slate fleece)
        {52,78,118,255},  // Denim jacket
        {42,36,34,255},   // Leather jacket
        {78,88,68,255},   // Parka
        {138,52,44,255},  // Flannel
        {178,176,168,255},// T-shirt
        {76,88,64,255},   // Tactical jacket
        {192,62,56,255}   // Medic coat
    };
    static constexpr Color kBotCols[5] = {
        {46,66,98,255}, {92,98,74,255}, {148,132,102,255}, {72,84,62,255}, {44,48,54,255}
    };
    static constexpr Color kBootCols[4] = {
        {214,216,220,255}, {36,38,40,255}, {162,134,92,255}, {58,52,48,255}
    };
    static constexpr Color kGloveCols[4] = {
        {222,186,156,255}, {48,38,32,255}, {76,82,66,255}, {56,58,54,255}
    };

    Color topCol = kTopCols[std::clamp(l.topClothing, 0, 7)];
    Color botCol = kBotCols[std::clamp(l.bottomClothing, 0, 4)];
    Color bootCol = kBootCols[std::clamp(l.footwear, 0, 3)];
    Color gloveCol = (l.gloves == 0) ? skin : kGloveCols[std::clamp(l.gloves, 0, 3)];

    rlPushMatrix();
    rlTranslatef(origin.x, origin.y, origin.z);
    rlRotatef(yawDeg, 0, 1, 0);
    rlScalef(sc, sc, sc);

    // Pedestal
    DrawCylinder({0, -0.04f, 0}, 0.68f, 0.74f, 0.08f, 20, Color{28, 38, 48, 235});

    // Legs & distinct Footwear
    DrawBoxMat({-0.13f, 0.44f, walkSwing}, {0.19f, 0.74f, 0.21f}, botCol);
    DrawBoxMat({ 0.13f, 0.44f, -walkSwing}, {0.19f, 0.74f, 0.21f}, botCol);
    float bootH = (l.footwear == 0) ? 0.11f : ((l.footwear == 3) ? 0.20f : 0.16f);
    DrawBoxMat({-0.13f, bootH * 0.5f, walkSwing + 0.05f}, {0.20f, bootH, 0.30f}, bootCol, l.footwear == 1);
    DrawBoxMat({ 0.13f, bootH * 0.5f, -walkSwing + 0.05f}, {0.20f, bootH, 0.30f}, bootCol, l.footwear == 1);

    // Torso (distinct silhouette per top clothing)
    float torsoW = (l.topClothing == 3 || l.topClothing == 6 || l.topClothing == 7) ? 0.50f : ((l.topClothing == 5) ? 0.42f : 0.46f);
    DrawBoxMat({0, 1.12f + breath, 0}, {torsoW, 0.62f, 0.26f}, topCol, l.topClothing == 2);
    if (l.topClothing == 0) {
        // Hoodie collar + front pocket
        DrawBoxMat({0, 1.40f + breath, -0.08f}, {0.34f, 0.14f, 0.18f}, topCol);
        DrawBoxMat({0, 0.96f + breath, 0.14f}, {0.28f, 0.15f, 0.04f}, Color{48,58,72,255});
    } else if (l.topClothing == 4) {
        // Flannel chest accent stripes
        DrawBoxMat({0, 1.12f + breath, 0.135f}, {0.46f, 0.08f, 0.02f}, Color{44,30,28,255});
        DrawBoxMat({0, 0.98f + breath, 0.135f}, {0.46f, 0.06f, 0.02f}, Color{44,30,28,255});
    } else if (l.topClothing == 6) {
        // Tactical jacket plate / MOLLE rig
        DrawBoxMat({0, 1.14f + breath, 0.15f}, {0.36f, 0.34f, 0.06f}, Color{56,64,48,255});
    } else if (l.topClothing == 7) {
        // Medic cross badge
        DrawBoxMat({0, 1.18f + breath, 0.145f}, {0.06f, 0.22f, 0.02f}, WHITE);
        DrawBoxMat({0, 1.18f + breath, 0.145f}, {0.22f, 0.06f, 0.02f}, WHITE);
    }

    // Arms & Gloves
    float lArmZ = -walkSwing * 0.8f;
    float rArmY = 1.10f + breath + saluteLift;
    float rArmZ = (anim == PreviewAnim::Salute) ? 0.18f : walkSwing * 0.8f;
    DrawBoxMat({-(torsoW * 0.5f + 0.08f), 1.10f + breath, lArmZ}, {0.14f, 0.56f, 0.16f}, topCol, l.topClothing == 2);
    DrawBoxMat({ (torsoW * 0.5f + 0.08f), rArmY, rArmZ}, {0.14f, 0.56f, 0.16f}, topCol, l.topClothing == 2);
    DrawBoxMat({-(torsoW * 0.5f + 0.08f), 0.78f + breath, lArmZ}, {0.12f, 0.13f, 0.13f}, gloveCol);
    DrawBoxMat({ (torsoW * 0.5f + 0.08f), rArmY - 0.32f, rArmZ}, {0.12f, 0.13f, 0.13f}, gloveCol);

    // Head with distinct face model geometry & hairstyle
    rlPushMatrix();
    rlTranslatef(0, 1.56f + breath, 0);
    rlRotatef(headTurn, 0, 1, 0);
    float faceW = (l.faceModel == 1) ? 0.29f : ((l.faceModel == 2) ? 0.24f : 0.26f);
    float faceH = (l.faceModel == 3) ? 0.31f : 0.28f;
    DrawBoxMat({0, 0, 0}, {faceW, faceH, 0.26f}, skin);
    // Eyes
    DrawBoxMat({-0.06f, 0.02f, 0.135f}, {0.045f, 0.032f, 0.02f}, eye);
    DrawBoxMat({ 0.06f, 0.02f, 0.135f}, {0.045f, 0.032f, 0.02f}, eye);
    // Jaw / nose accent variation
    if (l.faceModel == 4) DrawBoxMat({0, -0.09f, 0.12f}, {0.18f, 0.08f, 0.06f}, skin);
    DrawBoxMat({0, -0.02f, 0.14f}, {0.035f, 0.065f, 0.04f}, skin);
    // Facial hair
    if (l.facialHair == 1) DrawBoxMat({0, -0.09f, 0.13f}, {faceW * 0.85f, 0.07f, 0.025f}, Fade(hair, 0.72f));
    else if (l.facialHair == 2) DrawBoxMat({0, -0.11f, 0.125f}, {faceW * 0.90f, 0.12f, 0.055f}, hair);
    else if (l.facialHair == 3) DrawBoxMat({0, -0.065f, 0.138f}, {0.14f, 0.032f, 0.03f}, hair);

    // Distinct 3D Hairstyles (hidden under full helmets/beanies)
    if (l.headgear != 2 && l.headgear != 4 && l.headgear != 5) {
        if (l.hairStyle == 0) DrawBoxMat({0, 0.13f, -0.01f}, {faceW * 1.02f, 0.05f, 0.27f}, hair); // Buzz
        else if (l.hairStyle == 1) DrawBoxMat({0, 0.145f, 0.0f}, {faceW * 1.06f, 0.08f, 0.28f}, hair); // Crew
        else if (l.hairStyle == 2) { DrawBoxMat({0, 0.15f, -0.01f}, {faceW * 1.08f, 0.09f, 0.29f}, hair); DrawBoxMat({0.06f, 0.14f, 0.11f}, {0.14f, 0.06f, 0.09f}, hair); } // Side-part
        else if (l.hairStyle == 3) { DrawBoxMat({0, 0.15f, -0.02f}, {faceW * 1.14f, 0.11f, 0.30f}, hair); DrawBoxMat({0, 0.04f, -0.13f}, {faceW * 1.12f, 0.20f, 0.08f}, hair); } // Medium
        else if (l.hairStyle == 4) { DrawBoxMat({0, 0.16f, -0.04f}, {faceW * 1.08f, 0.10f, 0.32f}, hair); } // Swept back
        else { DrawSphereEx({0, 0.14f, 0}, 0.16f, 8, 10, hair); } // Curly volume
    }

    // Headgear
    if (l.headgear == 1) { // Cap
        DrawBoxMat({0, 0.13f, 0.0f}, {0.29f, 0.11f, 0.28f}, Color{44,54,68,255});
        DrawBoxMat({0, 0.09f, 0.17f}, {0.26f, 0.025f, 0.16f}, Color{36,44,56,255});
    } else if (l.headgear == 2) { // Beanie
        DrawSphereEx({0, 0.10f, 0}, 0.175f, 8, 10, Color{58,64,72,255});
    } else if (l.headgear == 3) { // Boonie hat
        DrawCylinder({0, 0.10f, 0}, 0.28f, 0.28f, 0.03f, 14, Color{148,132,94,255});
        DrawBoxMat({0, 0.16f, 0}, {0.28f, 0.12f, 0.28f}, Color{138,122,86,255});
    } else if (l.headgear == 4) { // FAST Helmet
        DrawSphereEx({0, 0.10f, 0}, 0.185f, 10, 12, Color{72,84,64,255});
        DrawBoxMat({0, 0.10f, 0.16f}, {0.10f, 0.07f, 0.06f}, kGold);
    } else if (l.headgear == 5) { // MICH-2000
        DrawSphereEx({0, 0.09f, -0.01f}, 0.195f, 10, 12, Color{58,68,74,255});
    }

    // Eyewear
    if (l.eyewear == 1) { // Glasses
        DrawBoxMat({-0.06f, 0.02f, 0.15f}, {0.08f, 0.05f, 0.02f}, Color{24,28,34,210}, true);
        DrawBoxMat({ 0.06f, 0.02f, 0.15f}, {0.08f, 0.05f, 0.02f}, Color{24,28,34,210}, true);
    } else if (l.eyewear == 2) { // Aviators
        DrawBoxMat({-0.06f, 0.02f, 0.15f}, {0.09f, 0.06f, 0.02f}, Color{36,52,64,230}, true);
        DrawBoxMat({ 0.06f, 0.02f, 0.15f}, {0.09f, 0.06f, 0.02f}, Color{36,52,64,230}, true);
    } else if (l.eyewear == 3) { // Tac Goggles
        DrawBoxMat({0, 0.04f, 0.155f}, {0.26f, 0.09f, 0.06f}, Color{46,56,64,240}, true);
    } else if (l.eyewear == 4) { // Dual NVG
        DrawCylinderEx({-0.06f, 0.06f, 0.14f}, {-0.06f, 0.06f, 0.28f}, 0.04f, 0.036f, 8, Color{34,42,46,255});
        DrawCylinderEx({ 0.06f, 0.06f, 0.14f}, { 0.06f, 0.06f, 0.28f}, 0.04f, 0.036f, 8, Color{34,42,46,255});
        DrawSphere({-0.06f, 0.06f, 0.28f}, 0.028f, Color{88,245,172,255});
        DrawSphere({ 0.06f, 0.06f, 0.28f}, 0.028f, Color{88,245,172,255});
    }
    rlPopMatrix();

    rlPopMatrix();
}

void CharacterEditorV31::DrawMiniSummary(int x, int y, int w, int h) const {
    DrawRectangleRounded({static_cast<float>(x), static_cast<float>(y), static_cast<float>(w), static_cast<float>(h)}, 0.10f, 6, kBgCard);
    DrawRectangleRoundedLinesEx({static_cast<float>(x), static_cast<float>(y), static_cast<float>(w), static_cast<float>(h)}, 0.10f, 6, 1.0f, Fade(kCyan, 0.55f));
    lf::ui::DrawTextU(TextFormat("ОБРАЗ: %s  •  %s", current_.presetName.c_str(), GetOutfitKitName(current_.outfitKit)), x + 12, y + 8, 12, kGold);
    lf::ui::DrawTextU(TextFormat("%s | %s | %s", GetTopName(current_.topClothing), GetHeadgearName(current_.headgear), GetFootwearName(current_.footwear)), x + 12, y + 26, 11, kMuted);
}

void CharacterEditorV31::Draw(int viewW, int viewH,
                              lf::core::PlayerProfile& profile,
                              bool& outRequestBack,
                              bool& outProfileChanged) {
    outRequestBack = false;
    outProfileChanged = false;

    const float dt = std::min(0.05f, GetFrameTime());
    openAnim_ = std::min(1.0f, openAnim_ + dt * 6.0f);
    tabAnim_ = std::min(1.0f, tabAnim_ + dt * 7.0f);
    const float ease = 1.0f - (1.0f - openAnim_) * (1.0f - openAnim_);

    const int panelW = std::min(1220, viewW - 36);
    const int panelH = std::min(620, viewH - 86);
    const int px = (viewW - panelW) / 2;
    const int py = std::max(68, (viewH - panelH) / 2);

    rlPushMatrix();
    rlTranslatef(0.0f, (1.0f - ease) * 24.0f, 0.0f);

    DrawRectangleRounded({static_cast<float>(px), static_cast<float>(py), static_cast<float>(panelW), static_cast<float>(panelH)}, 0.02f, 8, kBgPanel);
    DrawRectangleRoundedLinesEx({static_cast<float>(px), static_cast<float>(py), static_cast<float>(panelW), static_cast<float>(panelH)}, 0.02f, 8, 1.5f, kGoldDim);

    lf::ui::DrawTextU("РЕДАКТОР ПЕРСОНАЖА  //  ЗОВНІШНІСТЬ v31", px + 22, py + 14, 23, kGold);
    lf::ui::DrawTextU(TextFormat("Активний набір: %s  •  Обличчя: %s  •  Стиль: %s",
                                 current_.presetName.c_str(), GetFaceName(current_.faceModel), GetOutfitKitName(current_.outfitKit)),
                      px + 22, py + 42, 12, kCyan);

    if (DrawEdBtn({static_cast<float>(px + panelW - 126), static_cast<float>(py + 14), 104, 34}, "НАЗАД", kBgCard, kBtnHover, kGold, 14)) {
        SyncToProfile(profile);
        SaveToFile();
        outProfileChanged = true;
        outRequestBack = true;
    }

    // Left interactive 3D Character Viewport
    Rectangle vp{static_cast<float>(px + 20), static_cast<float>(py + 70), 430.0f, static_cast<float>(panelH - 142)};
    Vector2 mp = lf::ui::UiSystemV32::GetMousePos();
    if (CheckCollisionPointRec(mp, vp)) {
        float wheel = GetMouseWheelMove();
        if (std::fabs(wheel) > 0.01f) camZoom_ = std::clamp(camZoom_ - wheel * 0.28f, 2.2f, 5.4f);
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) { dragging_ = true; lastMouse_ = mp; }
    }
    if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) dragging_ = false;
    if (dragging_) {
        camYaw_ += (mp.x - lastMouse_.x) * 0.8f;
        camPitch_ = std::clamp(camPitch_ + (mp.y - lastMouse_.y) * 0.4f, -15.0f, 38.0f);
        lastMouse_ = mp;
    } else if (anim_ == PreviewAnim::Idle) {
        camYaw_ += dt * 10.0f;
    }

    DrawRectangleRounded(vp, 0.04f, 8, Color{12, 18, 26, 250});
    DrawRectangleRoundedLinesEx(vp, 0.04f, 8, 1.5f, Fade(kCyan, 0.65f));
    const float yr = camYaw_ * DEG2RAD;
    const float pr = camPitch_ * DEG2RAD;
    Camera3D cam{};
    cam.position = {std::cos(pr) * std::sin(yr) * camZoom_, 1.05f + std::sin(pr) * camZoom_, std::cos(pr) * std::cos(yr) * camZoom_};
    cam.target = {0.0f, 0.96f, 0.0f};
    cam.up = {0.0f, 1.0f, 0.0f};
    cam.fovy = 36.0f;
    cam.projection = CAMERA_PERSPECTIVE;
    BeginScissorMode(static_cast<int>(vp.x), static_cast<int>(vp.y), static_cast<int>(vp.width), static_cast<int>(vp.height));
    BeginMode3D(cam);
    RenderCharacter3D(current_, {0, 0, 0}, 0.0f, static_cast<float>(GetTime()), anim_);
    EndMode3D();
    EndScissorMode();
    lf::ui::DrawTextU("Тягніть для обертання  •  Колесо миші: масштаб", static_cast<int>(vp.x + 14), static_cast<int>(vp.y + 10), 11, kCyan);

    // Animation & zoom bar below 3D viewport
    float ay = vp.y + vp.height + 10.0f;
    if (DrawEdBtn({vp.x, ay, 240, 36}, TextFormat("Анімація: %s", GetAnimName(anim_)), kBgCard, kBtnHover, kCyan, 13)) {
        anim_ = static_cast<PreviewAnim>((static_cast<int>(anim_) + 1) % static_cast<int>(PreviewAnim::Count));
    }
    if (DrawEdBtn({vp.x + 250, ay, 84, 36}, "−", kBgCard, kBtnHover, kGold, 18)) camZoom_ = std::min(5.4f, camZoom_ + 0.35f);
    if (DrawEdBtn({vp.x + 344, ay, 86, 36}, "+", kBgCard, kBtnHover, kGold, 18)) camZoom_ = std::max(2.2f, camZoom_ - 0.35f);

    // Right column: 4 Category Tabs + Options
    const float rx = vp.x + vp.width + 22.0f;
    const float rw = static_cast<float>(panelW) - (rx - px) - 20.0f;
    static constexpr const char* kTabs[4] = {"ОБЛИЧЧЯ / ВОЛОССЯ", "ЦИВІЛЬНИЙ ОДЯГ", "ФОРМА / СПОРЯД.", "КОМПЛЕКТИ"};
    const float tw = (rw - 18.0f) / 4.0f;
    for (int i = 0; i < 4; ++i) {
        bool sel = (activeTab_ == i);
        if (DrawEdBtn({rx + i * (tw + 6), static_cast<float>(py + 70), tw, 36}, kTabs[i],
                      sel ? Color{118, 84, 28, 248} : kBgCard, kBtnHover,
                      sel ? kGold : Color{72, 92, 108, 170}, 12)) {
            activeTab_ = i;
            tabAnim_ = 0.0f;
        }
    }

    auto cycleRow = [&](float& yRef, const char* lbl, const char* val) -> bool {
        DrawRectangle(static_cast<int>(rx), static_cast<int>(yRef), static_cast<int>(rw), 42, kBgCard);
        DrawRectangleLines(static_cast<int>(rx), static_cast<int>(yRef), static_cast<int>(rw), 42, Color{68, 88, 104, 165});
        lf::ui::DrawTextU(lbl, static_cast<int>(rx + 14), static_cast<int>(yRef + 13), 15, RAYWHITE);
        bool hit = DrawEdBtn({rx + rw - 240, yRef + 5, 228, 32}, val, Color{24, 34, 44, 245}, kBtnHover, kCyan, 14);
        yRef += 50.0f;
        return hit;
    };

    float y = static_cast<float>(py + 122);
    if (activeTab_ == 0) {
        if (cycleRow(y, "Модель обличчя", GetFaceName(current_.faceModel))) current_.faceModel = (current_.faceModel + 1) % 5;
        if (cycleRow(y, "Зачіска", GetHairStyleName(current_.hairStyle))) current_.hairStyle = (current_.hairStyle + 1) % 6;
        if (cycleRow(y, "Колір волосся", GetHairColorName(current_.hairColor))) current_.hairColor = (current_.hairColor + 1) % 6;
        if (cycleRow(y, "Відтінок шкіри", GetSkinToneName(current_.skinTone))) current_.skinTone = (current_.skinTone + 1) % 5;
        static constexpr const char* kEyeNames[4] = {"Блакитні", "Зелені", "Карі", "Сірі"};
        if (cycleRow(y, "Колір очей", kEyeNames[current_.eyeColor % 4])) current_.eyeColor = (current_.eyeColor + 1) % 4;
        static constexpr const char* kBeardNames[4] = {"Немає", "Щетина", "Коротка борода", "Вуса"};
        if (cycleRow(y, "Борода / Щетина", kBeardNames[current_.facialHair % 4])) current_.facialHair = (current_.facialHair + 1) % 4;
        if (cycleRow(y, "Зріст персонажа", TextFormat("%.0f%%", current_.heightScale * 100.0f))) {
            current_.heightScale += 0.03f;
            if (current_.heightScale > 1.07f) current_.heightScale = 0.94f;
        }
    } else if (activeTab_ == 1) {
        if (cycleRow(y, "Верхній одяг", GetTopName(current_.topClothing))) current_.topClothing = (current_.topClothing + 1) % 8;
        if (cycleRow(y, "Штани", GetBottomName(current_.bottomClothing))) current_.bottomClothing = (current_.bottomClothing + 1) % 5;
        if (cycleRow(y, "Рукавиці", GetGlovesName(current_.gloves))) current_.gloves = (current_.gloves + 1) % 4;
        if (cycleRow(y, "Взуття", GetFootwearName(current_.footwear))) current_.footwear = (current_.footwear + 1) % 4;
    } else if (activeTab_ == 2) {
        if (cycleRow(y, "Готовий комплект форми", GetOutfitKitName(current_.outfitKit))) ApplyKitPreset((current_.outfitKit + 1) % 6);
        if (cycleRow(y, "Головний убір", GetHeadgearName(current_.headgear))) current_.headgear = (current_.headgear + 1) % 6;
        if (cycleRow(y, "Окуляри / ПНБ", GetEyewearName(current_.eyewear))) current_.eyewear = (current_.eyewear + 1) % 5;
        if (cycleRow(y, "Рукавиці", GetGlovesName(current_.gloves))) current_.gloves = (current_.gloves + 1) % 4;
        if (cycleRow(y, "Взуття", GetFootwearName(current_.footwear))) current_.footwear = (current_.footwear + 1) % 4;
    } else {
        for (int pi = 0; pi < kPresetCount; ++pi) {
            DrawRectangle(static_cast<int>(rx), static_cast<int>(y), static_cast<int>(rw), 54,
                          (activePresetIdx_ == pi) ? Color{34, 48, 42, 245} : kBgCard);
            DrawRectangleLines(static_cast<int>(rx), static_cast<int>(y), static_cast<int>(rw), 54,
                               (activePresetIdx_ == pi) ? kGold : Color{68, 88, 104, 165});
            lf::ui::DrawTextU(presets_[pi].presetName.c_str(), static_cast<int>(rx + 14), static_cast<int>(y + 10), 15, kGold);
            lf::ui::DrawTextU(TextFormat("%s • %s", GetOutfitKitName(presets_[pi].outfitKit), GetTopName(presets_[pi].topClothing)),
                              static_cast<int>(rx + 14), static_cast<int>(y + 30), 12, kMuted);
            if (DrawEdBtn({rx + rw - 246, y + 10, 114, 34}, "ЗАВАНТАЖ.", kBgPanel, kBtnHover, kCyan, 12)) {
                ApplyPreset(pi, profile);
                outProfileChanged = true;
            }
            if (DrawEdBtn({rx + rw - 122, y + 10, 112, 34}, "ЗБЕРЕГТИ", Color{32, 82, 48, 245}, Color{44, 118, 68, 255}, kGreen, 12)) {
                SaveCurrentToPreset(pi, profile);
                outProfileChanged = true;
            }
            y += 64.0f;
        }
    }

    // Bottom action bar
    if (!notice_.empty()) {
        lf::ui::DrawTextU(notice_.c_str(), static_cast<int>(rx), py + panelH - 42, 13, kGreen);
    }
    if (DrawEdBtn({rx + rw - 220, static_cast<float>(py + panelH - 56), 220, 42}, "ЗБЕРЕГТИ ОБРАЗ",
                  Color{118, 84, 28, 248}, Color{168, 118, 38, 255}, kGold, 15)) {
        SaveCurrentToPreset(activePresetIdx_, profile);
        outProfileChanged = true;
    }

    rlPopMatrix();
}

const char* CharacterEditorV31::GetFaceName(int idx) {
    static constexpr const char* k[5] = {"Класичне", "Широка щелепа", "Овальне", "Видовжене", "Рельєфне"};
    return k[std::clamp(idx, 0, 4)];
}
const char* CharacterEditorV31::GetHairStyleName(int idx) {
    static constexpr const char* k[6] = {"Їжачок", "Армійський короткий", "Косий проділ", "Середня довжина", "Зачесане назад", "Хвилясте"};
    return k[std::clamp(idx, 0, 5)];
}
const char* CharacterEditorV31::GetHairColorName(int idx) {
    static constexpr const char* k[6] = {"Чорний", "Темно-русявий", "Русявий", "Світлий", "Рудий", "Сивий"};
    return k[std::clamp(idx, 0, 5)];
}
const char* CharacterEditorV31::GetSkinToneName(int idx) {
    static constexpr const char* k[5] = {"Світлий", "Природний", "Засмаглий", "Оливковий", "Темний"};
    return k[std::clamp(idx, 0, 4)];
}
const char* CharacterEditorV31::GetTopName(int idx) {
    static constexpr const char* k[8] = {"Худі (фліс)", "Джинсова куртка", "Шкіряна куртка", "Парка", "Фланелева сорочка", "Футболка", "Тактична куртка", "Куртка медика"};
    return k[std::clamp(idx, 0, 7)];
}
const char* CharacterEditorV31::GetBottomName(int idx) {
    static constexpr const char* k[5] = {"Джинси", "Карго-штани", "Чіноси", "Піксельні штани", "Зимові штани"};
    return k[std::clamp(idx, 0, 4)];
}
const char* CharacterEditorV31::GetHeadgearName(int idx) {
    static constexpr const char* k[6] = {"Без убору", "Кепка", "Шапка-біні", "Панама", "Шолом FAST", "Шолом MICH-2000"};
    return k[std::clamp(idx, 0, 5)];
}
const char* CharacterEditorV31::GetEyewearName(int idx) {
    static constexpr const char* k[5] = {"Немає", "Окуляри", "Авіатори", "Тактичні окуляри", "ПНБ Night Ops"};
    return k[std::clamp(idx, 0, 4)];
}
const char* CharacterEditorV31::GetGlovesName(int idx) {
    static constexpr const char* k[4] = {"Без рукавиць", "Шкіряні", "Тактичні", "Без пальців"};
    return k[std::clamp(idx, 0, 3)];
}
const char* CharacterEditorV31::GetFootwearName(int idx) {
    static constexpr const char* k[4] = {"Кросівки", "Берці чорні", "Берці Desert Tan", "Зимові черевики"};
    return k[std::clamp(idx, 0, 3)];
}
const char* CharacterEditorV31::GetOutfitKitName(int idx) {
    static constexpr const char* k[6] = {"Цивільний", "Олива Піксель", "Міський патруль", "Пустеля Tan", "Нічні операції", "Медик / Рятувальник"};
    return k[std::clamp(idx, 0, 5)];
}
const char* CharacterEditorV31::GetAnimName(PreviewAnim a) {
    switch (a) {
        case PreviewAnim::Idle:        return "Спокій";
        case PreviewAnim::LookAround:  return "Огляд";
        case PreviewAnim::Salute:      return "Вітання";
        case PreviewAnim::ReadyStance: return "Готовність";
        case PreviewAnim::WalkCycle:   return "Крок";
        default:                       return "Спокій";
    }
}

} // namespace lf::appearance
