# Headless-Prüfung der UI-Schicht (optional, läuft auch unter Linux).
#   cmake -S tests/snapshot -B build-snapshot -DIMGUI_DIR=<Pfad zu Dear ImGui 1.92+ docking> -DJSON_INCLUDE_DIR=<...> -DCGLTF_INCLUDE_DIR=<...>
#   cmake --build build-snapshot && ./build-snapshot/ui_snapshot assets snapshots
cmake_minimum_required(VERSION 3.20)
project(ui_snapshot CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(IMGUI_DIR "" CACHE PATH "Dear ImGui (docking, 1.92 oder neuer)")
set(JSON_INCLUDE_DIR "" CACHE PATH "Verzeichnis mit nlohmann/json.hpp")
set(CGLTF_INCLUDE_DIR "" CACHE PATH "Verzeichnis mit cgltf.h")
find_package(Freetype REQUIRED)
find_package(Threads REQUIRED)

set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../..)
file(GLOB UI_SOURCES ${ROOT}/src/ui/*.cpp ${ROOT}/src/ui/controls/*.cpp ${ROOT}/src/ui/screens/*.cpp)
add_executable(ui_snapshot
    main.cpp
    ${UI_SOURCES}
    ${ROOT}/src/core/Strings.cpp
    ${ROOT}/src/theme/Theme.cpp
    ${ROOT}/src/config/Config.cpp
    ${ROOT}/src/auth/Auth.cpp
    ${ROOT}/src/stub/StubProvider.cpp
    ${ROOT}/src/assets/Icons.cpp
    ${ROOT}/src/assets/Effects.cpp
    ${ROOT}/src/assets/Fonts.cpp
    ${ROOT}/src/assets/Model.cpp
    ${ROOT}/src/render/Scene.cpp
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/misc/freetype/imgui_freetype.cpp)
target_include_directories(ui_snapshot PRIVATE ${ROOT}/src ${IMGUI_DIR} ${IMGUI_DIR}/misc/freetype ${JSON_INCLUDE_DIR} ${CGLTF_INCLUDE_DIR})
target_compile_definitions(ui_snapshot PRIVATE IMGUI_ENABLE_FREETYPE)
target_compile_options(ui_snapshot PRIVATE -Wall -Wextra)
target_link_libraries(ui_snapshot PRIVATE Freetype::Freetype Threads::Threads)
