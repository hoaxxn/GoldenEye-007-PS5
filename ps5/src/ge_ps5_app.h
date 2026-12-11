// GoldenEye 007 - PS5 port: the PC port's app (src/ge_app.h, unchanged) with
// what the PS5 needs instead. The app folder (the PS5 mounts it at /app0) holds
// everything, as a PC development build does beside its program:
//
//   <app>/eboot.bin            the game
//   <app>/assets/              the files from your own XBLA package (default.xex, ...)
//   <app>/userdata/            saves, caches, logs
//   <app>/ge.toml              settings (the in-game PC menu writes it)
#pragma once

#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/logging.h>

#include <rex/ps5_diag.h>
#include <rex/system/kernel_state.h>

#include "ge_app.h"

extern "C" int sceSystemServiceLoadExec(const char* path, char* const argv[]);
#include "ge_ps5_menu.h"

class GePs5App : public GeApp {
 public:
  using GeApp::GeApp;

  static std::unique_ptr<rex::ui::WindowedApp> Create(rex::ui::WindowedAppContext& ctx) {
    return std::unique_ptr<GePs5App>(new GePs5App(ctx, "ge", PPCImageConfig));
  }

  void OnConfigurePaths(rex::PathConfig& paths) override {
    PrepareWritableRoot();
    GeApp::OnConfigurePaths(paths);  // assets/ in the app; userdata/, ge.toml see ge_paths.h
    // No setup window: it picks a package and a saves folder with the mouse,
    // and the app folder already has the game.
    rex::cvar::SetFlagByName("ge_show_setup", "false");
    // The PS5's defaults (ge.toml is read after this, so a saved choice wins):
    // 16:9 for the TV, 1440p. Upscaling FSR, 4x texture filtering
    // and anti-aliasing off are the PC port's defaults already.
    SetDefault("ge_render_scale", "2");  // 1440p
    SetDefault("ge_screen_ratio", "16:9");
    // Logs: a few small ones, not one more each start for ever.
    SetDefault("log_max_file_size_mb", "2");
    SetDefault("log_max_files", "2");
    TrimLogs();
  }

  // Each start writes logs/ge_NNN.log (a loose app folder) and nothing ever
  // removed the old ones: keep the newest 4, so with this start's there are 5.
  static void TrimLogs() {
    namespace fs = std::filesystem;
    std::error_code ec;
    std::vector<fs::path> logs;
    for (const auto& e : fs::directory_iterator(ge::Ps5WritableRoot() / "logs", ec)) {
      const std::string name = e.path().filename().string();
      if (e.is_regular_file(ec) && name.starts_with("ge_") && name.ends_with(".log"))
        logs.push_back(e.path());
    }
    std::sort(logs.begin(), logs.end());  // ge_001 ... ge_123: zero-padded, so by age
    for (size_t i = 0; i + 4 < logs.size(); ++i) fs::remove(logs[i], ec);
  }

  // Changes a setting's default, so ge.toml (which keeps only what differs
  // from the default) also keeps a choice of the PC port's old default.
  static void SetDefault(const char* name, const char* value) {
    rex::cvar::SetFlagByName(name, value);
    if (auto* e = const_cast<rex::cvar::FlagEntry*>(rex::cvar::GetFlagInfo(name))) {
      e->default_value = e->getter();
      // Still a default: SetFlagByName marked it as set at run time, which
      // outranks ge.toml, so a saved choice (720p, 4:3, ...) was ignored.
      e->source = rex::cvar::Source::kDefault;
    }
  }

  // There is no command line on the PS5: the GPU plugin and the renderer are
  // set here. The classic renderer (the Xenos plugin, Vulkan on RADV): the
  // native one compiles the game's shaders with Microsoft's DXC at run time.
  void OnPreSetup(rex::RuntimeConfig& config) override {
    rex::cvar::SetFlagByName("gpu_native", "false");
    GeApp::OnPreSetup(config);
    if (config.gpu_plugin.empty()) config.gpu_plugin = "xenos";
    // SDL's dummy video driver on the PS5 is 1024x768: a fullscreen window
    // would take that 4:3 size. The game window keeps the PC port's 1280x720
    // (also the guest video mode); the presenter scales it to the TV.
    rex::cvar::SetFlagByName("fullscreen", "false");
    // The PC port's window size doesn't apply: the game's screen is 1280x720
    // (drawn at Render Scale times that) and scaled to the TV.
    rex::cvar::SetFlagByName("ge_window_width", "1280");
    rex::cvar::SetFlagByName("ge_window_height", "720");
    // Render Scale (the PS5 menu's Resolution): the classic renderer draws at
    // whole multiples only, so 1.5 (from a PC ge.toml) becomes 2.
    if (rex::cvar::GetFlagByName("ge_render_scale") == "1.5")
      rex::cvar::SetFlagByName("ge_render_scale", "2");
    // No mouse or keyboard: with mouse look on, the menus' crosshair followed
    // the (absent) mouse pointer to the top left corner.
    rex::cvar::SetFlagByName("ge_mouselook_enable", "false");
    rex::cvar::SetFlagByName("ge_keyboard_enable", "false");
    ge::ApplyRenderScale();
    REXLOG_INFO("PS5: GPU plugin {}, classic renderer", config.gpu_plugin);
  }

  void OnConfigureFonts(ImFontAtlas* atlas) override {
    GeApp::OnConfigureFonts(atlas);
    ge::ps5menu::AddFonts(atlas);
  }

  // The settings overlay (Options + touchpad), also opened by the main menu's
  // PC SETTINGS item instead of the PC port's mouse menu.
  void OnCreateDialogs(rex::ui::ImGuiDrawer* drawer) override {
    GeApp::OnCreateDialogs(drawer);
    ge::ps5menu::Hooks hooks;
    hooks.drawer = drawer;
    hooks.post_ui = [this](std::function<void()> fn) { app_context().CallInUIThreadDeferred(std::move(fn)); };
    hooks.pause_game = [this](bool pause) {
      auto* ks = runtime() ? runtime()->kernel_state() : nullptr;
      if (!ks || pause == game_paused_) return;
      ks->ToggleGuestPause();  // holds / releases every game thread
      game_paused_ = pause;
    };
    hooks.persist = [] { rex::cvar::SaveConfig(ge::ConfigPath()); };
    hooks.upscaling_changed = [this] {
      auto* gs = runtime() ? runtime()->graphics_system() : nullptr;
      if (auto* presenter = gs ? gs->presenter() : nullptr)
        presenter->ReloadGuestOutputPaintConfigFromCVarsFromUIThread();
    };
    hooks.quit = [] { ge::ExitGame("closing (PS5 menu Quit)"); };
    hooks.restart = [] {
      rex::cvar::SaveConfig(ge::ConfigPath());
      REXLOG_INFO("Game restarting (PS5 menu Restart Game)");
      rex::FlushLogging();
      char* args[] = {nullptr};
      sceSystemServiceLoadExec("/app0/eboot.bin", args);
      ge::ExitGame("closing (restart failed)");
    };
    // The title's Return to Arcade: there is no arcade on the PS5, so go back
    // to the home screen (the runtime's default starts the game again).
    rex::ps5diag::title_exit_hook = [] { ge::ExitGame("closing (Return to Arcade)"); };
    ge::ps5menu::Install(std::move(hooks));
    ge::SetPcSettingsOpener([this] { app_context().CallInUIThreadDeferred([] { ge::ps5menu::Open(); }); });
  }

  // The setup window needs a mouse; ge_show_setup is off (see above), so this
  // only starts the game.
  std::optional<rex::PathConfig> OnFinalizePaths(const rex::PathConfig& defaults,
                                                 std::function<void(rex::PathConfig)>) override {
    REXLOG_INFO("==== GoldenEye 007 PS5 port {} ====", GE_PS5_VERSION);
    REXLOG_INFO("PS5: game {}", defaults.game_data_root.string());
    return defaults;
  }
 private:
  // A read-only app (a mounted .ffpkg): saves, settings and the log go to
  // /data/GoldenEye007 (ge_paths.h), with a loose app folder's userdata/ and
  // ge.toml copied in the first time. A loose folder keeps them in itself.
  static void PrepareWritableRoot() {
    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path root = ge::Ps5WritableRoot(), app = "/app0";
    if (root == app) return;
    fs::create_directories(root / "logs", ec);
    if (!fs::exists(root / "ge.toml", ec) && fs::exists(app / "ge.toml", ec))
      fs::copy_file(app / "ge.toml", root / "ge.toml", ec);
    if (!fs::exists(ge::UserDataRoot(), ec) && fs::is_directory(app / "userdata", ec))
      fs::copy(app / "userdata", ge::UserDataRoot(), fs::copy_options::recursive, ec);
    fs::create_directories(ge::UserDataRoot(), ec);
    rex::cvar::SetFlagByName("log_file", (root / "logs" / "ge.log").string());
  }

  bool game_paused_ = false;
};
