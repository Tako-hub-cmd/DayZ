#pragma once
#include <memory>
#include <string>

#include "assets/Model.h"
#include "config/Config.h"
#include "platform/Window.h"
#include "render/IRenderer.h"
#include "stub/StubProvider.h"
#include "ui/AppState.h"
#include "ui/Ui.h"
#include "ui/screens/Screens.h"

namespace app {

// Verdrahtet die Schichten: Fenster, Renderer, Theme, UI und Stub-Datenprovider.
class App final : public ui::Services {
public:
    int run();

    // ui::Services
    std::string openJsonDialog() override;
    std::string saveJsonDialog(const std::string& suggestedName) override;
    const char* adapterName() const override;
    bool softwareRenderer() const override;
    int activeBackend() const override;
    float frameMs() const override { return frameMs_; }
    float monitorScale() const override { return window_.dpiScale(); }
    void prefsChanged() override { prefsDirty_ = true; }
    void reloadTheme() override { themeDirty_ = true; }

private:
    bool init();
    void shutdown();
    void frame();
    bool createRenderer(render::Backend backend);
    void applyPrefs();
    void applyTheme();
    void applyScale();
    float effectiveScale() const;
    void log(const std::string& line);
    void fatal(core::S message, const std::string& detail);

    platform::Window window_;
    platform::FrameLimiter limiter_;
    std::unique_ptr<render::IRenderer> renderer_;
    assets::ModelData model_;
    stub::StubProvider provider_;
    std::unique_ptr<cfg::SlotStore> slots_;
    ui::Ui ui_;
    ui::AppState state_;
    ui::Shell shell_;

    std::string configDir_, assetDir_, iniPath_, prefsPath_;
    double lastTime_ = 0;
    float frameMs_ = 0, scale_ = 0;
    bool prefsDirty_ = false, themeDirty_ = false, scaleDirty_ = false, inFrame_ = false, imguiReady_ = false;
};

}  // namespace app
