# Линия фронта (C++ Port — Етап 0)

Кросплатформний каркас на **C++20 + CMake + raylib** для поступового перенесення браузерної гри (`index.html`) у нативний застосунок для **ПК (Windows/Linux)** та **Android**.

## Структура проєкту

```text
linia-fronta-cpp/
├── .github/workflows/
│   ├── build-pc.yml        # Автоматична збірка Windows .exe та Linux
│   └── build-android.yml   # Автоматична збірка Android libmain.so (arm64-v8a)
├── assets/                 # Текстури, звуки, моделі, конфіги
├── src/
│   ├── main.cpp            # Точка входу та ігровий цикл
│   ├── core/config.*       # Конфігурація та збереження в JSON
│   ├── world/terrain.*     # Карти та висоти (Етап 1)
│   ├── gameplay/player.*   # Контролер гравця / камера
│   ├── render/renderer.*   # 3D-рендер сцени
│   ├── ui/hud.*            # Приціл та інтерфейс
│   └── net/network.hpp     # Заглушка мережі (Етап 7)
├── CMakeLists.txt
└── .gitignore
```

## Локальна збірка на ПК (Windows / Linux)

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
```

Запуск на Windows: `build\Release\LiniaFronta.exe`
Запуск на Linux: `./build/LiniaFronta`

## Керування на Етапі 0
- `TAB` або `L` — заблокувати/розблокувати курсор миші
- `WASD` — пересування
- `Shift` — біг

## Наступні етапи
- **Етап 1:** Перенесення висот `villageHT`, колізій та фізики гравця (присідання, лежачи, стрибок, стаміна).
- **Етап 2:** Зброя, балістика, влучання, зони ураження.
- **Етап 3:** Боти (AI), режими та економіка.
- **Етап 4–7:** Будівлі/руйнування, транспорт і дрони, звук/UI/сенсорне керування, мережа.
