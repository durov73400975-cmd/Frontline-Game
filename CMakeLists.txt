cmake_minimum_required(VERSION 3.20)
project(LiniaFronta LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Sources are UTF-8: without this MSVC corrupts Cyrillic string literals
if(MSVC)
    add_compile_options(/utf-8)
endif()

option(BUILD_EXAMPLES "Build raylib examples" OFF)
option(BUILD_GAMES "Build raylib games" OFF)

include(FetchContent)

FetchContent_Declare(
    raylib
    GIT_REPOSITORY https://github.com/raysan5/raylib.git
    GIT_TAG 5.5
    GIT_SHALLOW TRUE
)
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_GAMES OFF CACHE BOOL "" FORCE)
if(ANDROID)
    set(PLATFORM "Android" CACHE STRING "" FORCE)
endif()
FetchContent_MakeAvailable(raylib)

FetchContent_Declare(
    json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG v3.11.3
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(json)

set(GAME_SOURCES
    src/audio.cpp
    src/bots.cpp
    src/character.cpp
    src/character_gltf.cpp
    src/config.cpp
    src/environment.cpp
    src/hud.cpp
    src/main.cpp
    src/lobby.cpp
    src/inventory_v29.cpp
    src/shop_v30.cpp
    src/character_editor_v31.cpp
    src/menu.cpp
    src/ui_font.cpp
    src/ui_system_v32.cpp
    src/network.cpp
    src/player.cpp
    src/profile.cpp
    src/renderer.cpp
    src/terrain.cpp
    src/regions.cpp
    src/regions_detail.cpp
    src/world_assets.cpp
    src/world_streaming.cpp
    src/civilian_traffic.cpp
    src/civilian_drive.cpp
    src/interiors.cpp
    src/prop_library.cpp
    src/async_streaming.cpp
    src/touch.cpp
    src/streets.cpp
    src/vehicles.cpp
    src/weapons.cpp
)

if(ANDROID)
    set(NDK_GLUE_DIR "${ANDROID_NDK}/sources/android/native_app_glue")
    add_library(${PROJECT_NAME} SHARED ${GAME_SOURCES} "${NDK_GLUE_DIR}/android_native_app_glue.c")
    target_link_options(${PROJECT_NAME} PRIVATE -Wl,-u,ANativeActivity_onCreate -Wl,--export-dynamic)
    target_link_libraries(${PROJECT_NAME} PRIVATE
        raylib
        nlohmann_json::nlohmann_json
        android
        log
        EGL
        GLESv2
        OpenSLES
        atomic
    )
    set_target_properties(${PROJECT_NAME} PROPERTIES OUTPUT_NAME "main")
else()
    add_executable(${PROJECT_NAME} ${GAME_SOURCES})
    target_link_libraries(${PROJECT_NAME} PRIVATE
        raylib
        nlohmann_json::nlohmann_json
    )
    if(EXISTS "${CMAKE_SOURCE_DIR}/assets")
        add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/assets"
            "$<TARGET_FILE_DIR:${PROJECT_NAME}>/assets"
        )
    endif()
endif()

target_include_directories(${PROJECT_NAME} PRIVATE src)
if(ANDROID)
    target_include_directories(${PROJECT_NAME} PRIVATE ${ANDROID_NDK}/sources/android/native_app_glue)
endif()
