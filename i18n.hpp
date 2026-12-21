#pragma once

namespace lf::core {

enum class Lang : int {
    UK = 0, // Українська
    EN = 1, // English
    RU = 2, // Русский
    PL = 3, // Polski
    DE = 4, // Deutsch
    FR = 5, // Français
    ES = 6  // Español
};

inline constexpr int kLangCount = 7;

inline const char* GetLanguageName(int lang) {
    switch (lang % kLangCount) {
        case 0: return "УКРАЇНСЬКА (UK)";
        case 1: return "ENGLISH (EN)";
        case 2: return "РУССКИЙ (RU)";
        case 3: return "POLSKI (PL)";
        case 4: return "DEUTSCH (DE)";
        case 5: return "FRANÇAIS (FR)";
        case 6: return "ESPAÑOL (ES)";
        default: return "УКРАЇНСЬКА (UK)";
    }
}

enum class Txt {
    Play,
    Resume,
    Mode,
    SelectMap,
    Shop,
    Inventory,
    Settings,
    Stats,
    ReturnLobby,
    Exit,
    Back,
    Language,
    Faction
};

inline const char* Tr(int lang, Txt key) {
    int l = lang % kLangCount;
    if (l < 0) l = 0;
    switch (key) {
        case Txt::Play: {
            static const char* t[7] = {"ПОЧАТИ БІЙ", "DEPLOY / PLAY", "НАЧАТЬ БОЙ", "ROZPOCZNIJ", "EINSATZ STARTEN", "JOUER", "JUGAR"};
            return t[l];
        }
        case Txt::Resume: {
            static const char* t[7] = {"ПРОДОВЖИТИ БІЙ", "RESUME BATTLE", "ПРОДОЛЖИТЬ БОЙ", "KONTYNUUJ", "FORTSETZEN", "REPRENDRE", "REANUDAR"};
            return t[l];
        }
        case Txt::Mode: {
            static const char* t[7] = {"РЕЖИМ", "MODE", "РЕЖИМ", "TRYB", "MODUS", "MODE", "MODO"};
            return t[l];
        }
        case Txt::SelectMap: {
            static const char* t[7] = {"ВИБІР КАРТИ", "SELECT MAP", "ВЫБОР КАРТЫ", "WYBIERZ MAPĘ", "KARTE WÄHLEN", "CHOISIR CARTE", "ELEGIR MAPA"};
            return t[l];
        }
        case Txt::Shop: {
            static const char* t[7] = {"МАГАЗИН ЗБРОЇ", "WEAPON SHOP", "МАГАЗИН ОРУЖИЯ", "SKLEP BRONI", "WAFFENSHOP", "BOUTIQUE", "TIENDA"};
            return t[l];
        }
        case Txt::Inventory: {
            static const char* t[7] = {"ІНВЕНТАР / СПОРЯДЖЕННЯ", "INVENTORY / LOADOUT", "ИНВЕНТАРЬ / СНАРЯЖЕНИЕ", "EKWIPUNEK", "INVENTAR", "INVENTAIRE", "INVENTARIO"};
            return t[l];
        }
        case Txt::Settings: {
            static const char* t[7] = {"НАЛАШТУВАННЯ", "SETTINGS", "НАСТРОЙКИ", "USTAWIENIA", "EINSTELLUNGEN", "PARAMÈTRES", "AJUSTES"};
            return t[l];
        }
        case Txt::Stats: {
            static const char* t[7] = {"СТАТИСТИКА Й НАГОРОДИ", "STATS & ACHIEVEMENTS", "СТАТИСТИКА И НАГРАДЫ", "STATYSTYKI", "STATISTIKEN", "STATISTIQUES", "ESTADÍSTICAS"};
            return t[l];
        }
        case Txt::ReturnLobby: {
            static const char* t[7] = {"ВИЙТИ В ЛОБІ", "RETURN TO LOBBY", "ВЫЙТИ В ЛОББИ", "POWRÓT DO LOBBY", "ZUR LOBBY", "RETOUR LOBBY", "VOLVER AL LOBBY"};
            return t[l];
        }
        case Txt::Exit: {
            static const char* t[7] = {"ВИХІД З ГРИ", "EXIT TO DESKTOP", "ВЫХОД ИЗ ИГРЫ", "WYJDŹ Z GRY", "BEENDEN", "QUITTER", "SALIR"};
            return t[l];
        }
        case Txt::Back: {
            static const char* t[7] = {"НАЗАД", "BACK", "НАЗАД", "WSTECZ", "ZURÜCK", "RETOUR", "ATRÁS"};
            return t[l];
        }
        case Txt::Language: {
            static const char* t[7] = {"МОВА", "LANGUAGE", "ЯЗЫК", "JĘZYK", "SPRACHE", "LANGUE", "IDIOMA"};
            return t[l];
        }
        case Txt::Faction: {
            static const char* t[7] = {"ФРАКЦІЯ", "FACTION", "ФРАКЦИЯ", "FRAKCJA", "FRAKTION", "FACTION", "FACCIÓN"};
            return t[l];
        }
    }
    return "";
}


inline const char* GetFactionShort(int faction) {
    switch (faction % 3) {
        case 0: return "ЗСУ";
        case 1: return "АТО";
        case 2: return "РФ";
        default: return "ЗСУ";
    }
}

inline const char* GetFactionName(int faction) {
    switch (faction % 3) {
        case 0: return "ЗСУ (AFU)";
        case 1: return "АТО (ATO 2014)";
        case 2: return "РФ (RF)";
        default: return "ЗСУ (AFU)";
    }
}

inline int GetEnemyFaction(int faction) {
    return (faction % 3 == 2) ? 0 : 2;
}

} // namespace lf::core
