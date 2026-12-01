cmake_minimum_required(VERSION 3.28)

project(AnalyseOverlay VERSION 0.9.3 LANGUAGES CXX RC)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT WIN32)
    message(FATAL_ERROR "Dieses Projekt baut nur für Windows x64.")
endif()

# Statische Laufzeit (/MT) und Link-Time-Code-Generation im Release.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)

find_package(imgui CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)
find_path(CGLTF_INCLUDE_DIR NAMES cgltf.h REQUIRED)

add_executable(AnalyseOverlay WIN32
    src/main.cpp
    src/app/App.cpp
    src/core/Strings.cpp
    src/theme/Theme.cpp
    src/config/Config.cpp
    src/auth/Auth.cpp
    src/stub/StubProvider.cpp
    src/assets/Icons.cpp
    src/assets/Effects.cpp
    src/assets/Fonts.cpp
    src/assets/Model.cpp
    src/platform/Window.cpp
    src/platform/Net.cpp
    src/render/Scene.cpp
    src/render/Composition.cpp
    src/render/RendererFactory.cpp
    src/render/Dx11Renderer.cpp
    src/render/Dx12Renderer.cpp
    src/ui/Ui.cpp
    src/ui/TextEdit.cpp
    src/ui/Layout.cpp
    src/ui/Options.cpp
    src/ui/Particles.cpp
    src/ui/controls/Toggle.cpp
    src/ui/controls/Button.cpp
    src/ui/controls/Slider.cpp
    src/ui/controls/TextField.cpp
    src/ui/controls/Dropdown.cpp
    src/ui/controls/ColorField.cpp
    src/ui/controls/Containers.cpp
    src/ui/controls/LangSwitch.cpp
    src/ui/screens/Shell.cpp
    src/ui/screens/Login.cpp
    src/ui/screens/PreviewPanel.cpp
    src/ui/screens/AimTab.cpp
    src/ui/screens/MiscTab.cpp
    src/ui/screens/ConfigTab.cpp
    res/app.manifest
    res/app.rc
)

# Adresse des Anmeldedienstes (Cloudflare Worker). Muss dessen PUBLIC_ORIGIN entsprechen; Secrets liegen nur dort.
set(AUTH_ORIGIN "https://cherno-hub.com" CACHE STRING "Origin des Anmeldedienstes, ohne Schrägstrich am Ende")

target_include_directories(AnalyseOverlay PRIVATE src ${CGLTF_INCLUDE_DIR})
target_compile_definitions(AnalyseOverlay PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS AUTH_ORIGIN="${AUTH_ORIGIN}")
target_link_libraries(AnalyseOverlay PRIVATE imgui::imgui nlohmann_json::nlohmann_json d3d11 d3d12 dxgi dxguid d3dcompiler dcomp dwmapi shell32 ole32 uuid winhttp)

if(MSVC)
    target_compile_options(AnalyseOverlay PRIVATE /W4 /permissive- /utf-8 /fp:fast /Zi $<$<CONFIG:Release>:/O2>)
    # PDB auch im Release, mit LTCG.
    target_link_options(AnalyseOverlay PRIVATE /DEBUG $<$<CONFIG:Release>:/LTCG /OPT:REF /OPT:ICF>)
else()
    target_compile_options(AnalyseOverlay PRIVATE -Wall -Wextra -municode)
    target_link_options(AnalyseOverlay PRIVATE -municode -static)
endif()

# Assets neben die ausführbare Datei kopieren: Theme-JSON, Schriften, Modell, Beispielkonfigurationen.
add_custom_command(TARGET AnalyseOverlay POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different ${CMAKE_SOURCE_DIR}/assets $<TARGET_FILE_DIR:AnalyseOverlay>/assets
    VERBATIM)
