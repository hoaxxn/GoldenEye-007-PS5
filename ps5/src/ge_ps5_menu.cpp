// GoldenEye 007 - PS5 port: the settings overlay. See ge_ps5_menu.h.
//
// Controls: L1/R1 tab, up/down row, left/right value, Cross choose,
// Circle / Options / Options + touchpad close.
#include "ge_ps5_menu.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cfloat>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>

#include <imgui.h>

#include <rex/cvar.h>
#include <rex/graphics/graphics_system.h>
#include <rex/input/ps5/ps5_input_driver.h>
#include <rex/logging.h>
#include <rex/ui/imgui_dialog.h>

namespace pad = rex::input::ps5::pad;
using rex::input::ps5::PadState;

// --- Button remapping (BUTTONS tab) ------------------------------------------
// Each of the game's actions comes from a DualSense button, by default the one
// the PS5 runtime maps to its Xbox 360 button. Options (Start) stays put.
REXCVAR_DEFINE_STRING(ps5_bind_activate, "cross", "PS5", "DualSense button for Activate (A)");
REXCVAR_DEFINE_STRING(ps5_bind_gadgets, "circle", "PS5", "DualSense button for Cycle Gadgets (B)");
REXCVAR_DEFINE_STRING(ps5_bind_reload, "square", "PS5", "DualSense button for Reload (X)");
REXCVAR_DEFINE_STRING(ps5_bind_weapons, "triangle", "PS5", "DualSense button for Cycle Weapons (Y)");
REXCVAR_DEFINE_STRING(ps5_bind_precise, "l1", "PS5", "DualSense button for Precise Aim (LB)");
REXCVAR_DEFINE_STRING(ps5_bind_graphics, "r1", "PS5", "DualSense button for Toggle Graphics (RB)");
REXCVAR_DEFINE_STRING(ps5_bind_aim, "l2", "PS5", "DualSense button for Aim (LT)");
REXCVAR_DEFINE_STRING(ps5_bind_fire, "r2", "PS5", "DualSense button for Fire (RT)");
REXCVAR_DEFINE_STRING(ps5_bind_crouch, "l3", "PS5", "DualSense button for Crouch (L3)");
REXCVAR_DEFINE_STRING(ps5_bind_objectives, "touchpad", "PS5",
                      "DualSense button for Objectives / Scores (Back)");

REXCVAR_DEFINE_BOOL(ps5_vibration, true, "PS5", "DualSense vibration");
REXCVAR_DEFINE_DOUBLE(ps5_vibration_shots, 0.1, "PS5", "Vibration strength for your own shots")
    .range(0.0, 1.0);
REXCVAR_DEFINE_DOUBLE(ps5_vibration_hits, 1.0, "PS5", "Vibration strength for everything else (hits)")
    .range(0.0, 1.0);
REXCVAR_DEFINE_STRING(ps5_gyro, "off", "PS5",
                      "Gyro aiming: off, aim (while aiming with L2) or on (always)");
REXCVAR_DEFINE_DOUBLE(ps5_gyro_speed, 2.0, "PS5", "Gyro aiming speed").range(0.2, 4.0);
REXCVAR_DEFINE_BOOL(ps5_gyro_invert_y, false, "PS5", "Gyro aiming: invert up/down");

namespace ge::ps5menu {
namespace {

// The buttons an action can come from.
struct Source {
  const char* id;     // in ge.toml
  const char* label;  // in the menu
  uint32_t bit;
};
constexpr Source kSources[] = {
    {"cross", "CROSS", pad::kCross},       {"circle", "CIRCLE", pad::kCircle},
    {"square", "SQUARE", pad::kSquare},    {"triangle", "TRIANGLE", pad::kTriangle},
    {"l1", "L1", pad::kL1},                {"r1", "R1", pad::kR1},
    {"l2", "L2", pad::kL2},                {"r2", "R2", pad::kR2},
    {"l3", "L3", pad::kL3},                {"r3", "R3", pad::kR3},
    {"touchpad", "TOUCHPAD", pad::kTouchpad},
};
constexpr int kSourceCount = int(std::size(kSources));

struct Action {
  const char* label;
  const char* cvar;
  int native;  // the source the runtime maps to this action's Xbox button
};
constexpr Action kActions[] = {
    {"Activate", "ps5_bind_activate", 0},     {"Cycle Gadgets", "ps5_bind_gadgets", 1},
    {"Reload", "ps5_bind_reload", 2},         {"Cycle Weapons", "ps5_bind_weapons", 3},
    {"Precise Aim", "ps5_bind_precise", 4},   {"Toggle Graphics", "ps5_bind_graphics", 5},
    {"Aim", "ps5_bind_aim", 6},               {"Fire", "ps5_bind_fire", 7},
    {"Crouch", "ps5_bind_crouch", 8},         {"Objectives / Scores", "ps5_bind_objectives", 10},
};
constexpr int kActionCount = int(std::size(kActions));

std::array<std::atomic<int>, kActionCount> g_map;  // action -> source (read on game threads)
uint32_t g_remap_mask = 0;                         // the native bits of all actions

int SourceIndex(const std::string& id) {
  for (int i = 0; i < kSourceCount; ++i)
    if (id == kSources[i].id) return i;
  return -1;
}
void LoadMap() {
  g_remap_mask = 0;
  for (int a = 0; a < kActionCount; ++a) {
    const int s = SourceIndex(rex::cvar::GetFlagByName(kActions[a].cvar));
    g_map[a].store(s >= 0 ? s : kActions[a].native);
    g_remap_mask |= kSources[kActions[a].native].bit;
  }
}
bool Pressed(const PadState& p, int source) {
  const uint32_t bit = kSources[source].bit;
  if (bit == pad::kL2) return p.l2 > 64 || (p.buttons & bit);
  if (bit == pad::kR2) return p.r2 > 64 || (p.buttons & bit);
  return (p.buttons & bit) != 0;
}
void Remap(PadState& p) {
  bool identity = true;
  for (int a = 0; a < kActionCount; ++a) identity &= g_map[a].load() == kActions[a].native;
  if (identity) return;
  const PadState in = p;
  p.buttons = in.buttons & ~g_remap_mask;
  p.l2 = p.r2 = 0;
  for (int a = 0; a < kActionCount; ++a) {
    const int src = g_map[a].load();
    const uint32_t native = kSources[kActions[a].native].bit;
    const uint32_t src_bit = kSources[src].bit;
    if (native == pad::kL2 || native == pad::kR2) {  // the triggers are analog
      uint8_t v = src_bit == pad::kL2 ? in.l2 : src_bit == pad::kR2 ? in.r2 : 0;
      if (!v && Pressed(in, src)) v = 255;
      (native == pad::kL2 ? p.l2 : p.r2) = v;
      if (v > 64) p.buttons |= native;
    } else if (Pressed(in, src)) {
      p.buttons |= native;
    }
  }
}

// Gyro aiming: the DualSense's turn rate is added to the right stick, past the
// game's deadzone so small movements count. Read once a frame per pad.
std::atomic<int> g_gyro_mode{0};  // 0 off, 1 while aiming (L2), 2 always
std::atomic<float> g_gyro_speed{1.0f};
std::atomic<bool> g_gyro_invert{false};
std::atomic<float> g_deadzone{0.2f};
std::atomic<float> g_vib_shots{0.1f};
std::atomic<float> g_vib_hits{1.0f};
void LoadGyro() {
  const std::string m = rex::cvar::GetFlagByName("ps5_gyro");
  g_gyro_mode = m == "on" ? 2 : m == "aim" ? 1 : 0;
  g_gyro_speed = float(std::atof(rex::cvar::GetFlagByName("ps5_gyro_speed").c_str()));
  g_gyro_invert = rex::cvar::GetFlagByName("ps5_gyro_invert_y") == "true";
  g_deadzone = float(std::atof(rex::cvar::GetFlagByName("ge_pad_deadzone").c_str()));
  rex::input::ps5::SetVibrationEnabled(rex::cvar::GetFlagByName("ps5_vibration") == "true");
  g_vib_shots = float(std::atof(rex::cvar::GetFlagByName("ps5_vibration_shots").c_str()));
  g_vib_hits = float(std::atof(rex::cvar::GetFlagByName("ps5_vibration_hits").c_str()));
}
// The game only says how hard to shake, not why: while Fire (the game's R2,
// after Remap) is held it is taken as the player's own shots.
void VibrationFor(const PadState& p) {
  rex::input::ps5::SetVibrationScale(p.r2 > 64 ? g_vib_shots.load() : g_vib_hits.load());
}
// Frames left in which the motors' shake still reaches the gyro.
int g_shake_frames = 0;
void GyroAxis(uint8_t& stick, float rate) {
  // rad/s: a held pad's tremor; while the motors shake it, a wider band, so
  // the shake (it read as a slow turn, left or right) is not taken as aiming.
  const float kNoise = g_shake_frames > 0 ? 0.15f : 0.03f;
  if (std::fabs(rate) < kNoise) return;
  const float sign = rate > 0 ? 1.0f : -1.0f;
  const float dz = std::clamp(g_deadzone.load(), 0.0f, 0.5f) * 127.0f;
  // Past the game's stick deadzone, but eased in over the first 0.05 rad/s:
  // a jump straight to the deadzone made noise at the threshold step the aim.
  const float over = std::fabs(rate) - kNoise;
  const float push = dz * std::min(over / 0.05f, 1.0f) + over * g_gyro_speed.load() * 60.0f;
  const float v = float(stick) + sign * push;
  stick = uint8_t(std::clamp(v, 0.0f, 255.0f));
}
void Gyro(PadState& p) {
  const int mode = g_gyro_mode.load();
  // After Remap, so p holds the game's buttons: Aim is L2, Precise Aim L1,
  // whichever buttons the player put them on.
  const bool aiming = p.l2 > 64 || (p.buttons & pad::kL1);
  const float vib = rex::input::ps5::VibrationNow();
  // The sensor's own offset at rest (it read as a slow turn: the aim crept
  // up while only Aim was held): learnt while the pad is still and quiet.
  static float rest_x = 0, rest_y = 0;
  if (vib <= 0.02f && std::fabs(p.gyro_x - rest_x) < 0.08f && std::fabs(p.gyro_y - rest_y) < 0.08f) {
    rest_x = std::clamp(rest_x + (p.gyro_x - rest_x) * 0.02f, -0.1f, 0.1f);
    rest_y = std::clamp(rest_y + (p.gyro_y - rest_y) * 0.02f, -0.1f, 0.1f);
  }
  // While the motors run and a few frames after (about 0.15 s).
  if (vib > 0.02f) g_shake_frames = 9;
  else if (g_shake_frames > 0) --g_shake_frames;
  // For the log: what the gyro and the right stick read during a burst, so a
  // drift while firing can be told apart (gyro, stick or the game itself).
  static int burst_n = 0, bursts_logged = 0;
  static float sum_gx = 0, sum_gy = 0, sum_rx = 0, sum_ry = 0;
  if (vib > 0.02f) {
    ++burst_n;
    sum_gx += p.gyro_x - rest_x;
    sum_gy += p.gyro_y - rest_y;
    sum_rx += float(p.rx) - 128.0f;
    sum_ry += float(p.ry) - 128.0f;
  } else if (burst_n > 0) {
    if (burst_n >= 20 && bursts_logged < 30) {
      ++bursts_logged;
      REXLOG_INFO("PS5 gyro: burst {} frames, gyro {:+.3f}/{:+.3f} rad/s, stick {:+.1f}/{:+.1f}, "
                  "rest {:+.3f}/{:+.3f}, mode {}, aiming {}",
                  burst_n, sum_gx / burst_n, sum_gy / burst_n, sum_rx / burst_n, sum_ry / burst_n,
                  rest_x, rest_y, mode, aiming);
    }
    burst_n = 0;
    sum_gx = sum_gy = sum_rx = sum_ry = 0;
  }
  const float gx = p.gyro_x - rest_x, gy = p.gyro_y - rest_y;
  if (mode == 0 || (mode == 1 && !aiming)) return;
  GyroAxis(p.rx, -gy);  // turning the pad left (+y) looks left
  GyroAxis(p.ry, g_gyro_invert.load() ? gx : -gx);  // tilting it up looks up
}

// --- State shared with the game's threads ------------------------------------
Hooks g_hooks;
std::atomic<bool> g_open{false};
std::atomic<bool> g_combo_held{false};  // the opening combo, until let go
std::atomic<bool> g_swallow{false};     // after closing: until every button is up
std::atomic<bool> g_capturing{false};   // BUTTONS tab waits for a button

constexpr uint32_t kCombo = pad::kOptions | pad::kTouchpad;

bool Filter(PadState& p) {
  const uint32_t raw = p.buttons;
  if (g_open.load()) return true;
  if ((raw & kCombo) == kCombo) {
    if (!g_combo_held.exchange(true) && g_hooks.post_ui) g_hooks.post_ui([] { Open(); });
    return true;
  }
  if (g_combo_held.load()) {
    if (raw & kCombo) return true;
    g_combo_held.store(false);
  }
  if (g_swallow.load()) {
    if (raw != 0 || p.l2 > 64 || p.r2 > 64) return true;
    g_swallow.store(false);
  }
  Remap(p);
  VibrationFor(p);
  Gyro(p);
  return false;
}

// --- Fonts --------------------------------------------------------------------
ImFont* g_sans = nullptr;
ImFont* g_serif = nullptr;
ImFont* Sans() { return g_sans ? g_sans : ImGui::GetFont(); }
ImFont* Serif() { return g_serif ? g_serif : Sans(); }

// --- Settings rows --------------------------------------------------------------
std::string GetS(const char* n) { return rex::cvar::GetFlagByName(n); }
void SetS(const char* n, const std::string& v) { rex::cvar::SetFlagByName(n, v); }
float GetF(const char* n) { return float(std::atof(GetS(n).c_str())); }
bool GetB(const char* n) { return GetS(n) == "true"; }
std::string Fmt(float v) {
  char buf[32];
  std::snprintf(buf, sizeof(buf), "%.2f", v);
  return buf;
}

enum class Kind { Toggle, Slider, Choice, Bind, Action };
struct Choice {
  const char* label;
  const char* value;
};
struct Row {
  Kind kind;
  const char* label;
  const char* cvar = nullptr;
  float min = 0, max = 1, step = 0.05f;
  std::vector<Choice> choices;
  int action = -1;           // Bind: the action
  std::function<void()> run;  // Action
  const char* help = nullptr;
  bool restart = false;  // takes effect after a restart
};
// The values at start, for the rows that need a restart.
std::vector<std::pair<std::string, std::string>> g_boot;
bool NeedsRestart(const Row& r) {
  if (!r.cvar) return false;
  bool needs = r.restart;
  if (const auto* e = rex::cvar::GetFlagInfo(r.cvar))
    needs |= e->lifecycle == rex::cvar::Lifecycle::kRequiresRestart;
  if (!needs) return false;
  for (const auto& [name, value] : g_boot)
    if (name == r.cvar) return value != rex::cvar::GetFlagByName(r.cvar);
  return false;
}

Row Toggle(const char* label, const char* cvar, const char* help = nullptr) {
  Row r{Kind::Toggle, label, cvar};
  r.help = help;
  return r;
}
Row Slider(const char* label, const char* cvar, float min, float max, float step) {
  Row r{Kind::Slider, label, cvar};
  r.min = min;
  r.max = max;
  r.step = step;
  return r;
}
Row Restart(Row r) {
  r.restart = true;
  return r;
}
Row Pick(const char* label, const char* cvar, std::vector<Choice> choices, const char* help = nullptr) {
  Row r{Kind::Choice, label, cvar};
  r.choices = std::move(choices);
  r.help = help;
  return r;
}

struct Tab {
  const char* label;
  const char* title;
  std::vector<Row> rows;
};

std::vector<Tab> BuildTabs() {
  std::vector<Tab> tabs;
  tabs.push_back({"CONTROLS", "CONTROLS",
                  {Toggle("Modern Stick Look", "ge_pad_modern_look",
                          "The right stick turns the view directly; the speeds below apply to it."),
                   Pick("Response", "ge_pad_look_curve",
                        {{"Linear", "1"}, {"Smooth", "1.5"}, {"Fine Centre", "2"}}),
                   Slider("Look Speed", "ge_pad_look_sens", 0.25f, 3.0f, 0.05f),
                   Slider("Up/Down Speed", "ge_pad_look_sens_y", 0.25f, 1.5f, 0.05f),
                   Slider("Precise Aim Speed", "ge_pad_aim_sens", 0.1f, 1.5f, 0.05f),
                   Slider("Deadzone", "ge_pad_deadzone", 0.0f, 0.5f, 0.01f),
                   Slider("Outer Deadzone", "ge_pad_outer_deadzone", 0.0f, 0.3f, 0.01f),
                   Toggle("Weapon Sway", "ge_gun_sway"),
                   Toggle("Camera Bob", "ge_view_bob"),
                   Toggle("Show Crosshair", "ge_center_dot",
                          "A dot in the middle of the screen when not aiming.")}});
  tabs.push_back({"MOTION", "VIBRATION & GYRO",
                  {Toggle("Vibration", "ps5_vibration"),
                   Slider("Own Shots", "ps5_vibration_shots", 0.0f, 1.0f, 0.1f),
                   Slider("Getting Hit", "ps5_vibration_hits", 0.0f, 1.0f, 0.1f),
                   Pick("Gyro Aiming", "ps5_gyro", {{"OFF", "off"}, {"While Aiming", "aim"}, {"Always", "on"}},
                        "Turn and tilt the controller to aim. While Aiming: only while Aim (L2) or Precise Aim (L1) is held."),
                   Slider("Gyro Speed", "ps5_gyro_speed", 0.2f, 4.0f, 0.1f),
                   Toggle("Gyro Invert Up/Down", "ps5_gyro_invert_y")}});
  tabs.push_back({"VIDEO", "VIDEO",
                  {Restart(Pick("Resolution", "ge_render_scale",
                        {{"720p", "1"}, {"1440p", "2"}, {"4K", "3"}},
                        "The size the game draws at. Restart the game to apply.")),
                   Pick("Screen Ratio", "ge_screen_ratio", {{"16:9", "16:9"}, {"4:3", "4:3"}, {"21:9", "21:9"}}),
                   Pick("Upscaling", "ge_upscaling", {{"FSR", "on"}, {"OFF", "off"}}),
                   Pick("Texture Filtering", "anisotropic_override",
                        {{"Bilinear", "0"}, {"4x", "3"}, {"8x", "4"}, {"16x", "5"}}),
                   Pick("Anti-Aliasing", "swap_post_effect",
                        {{"OFF", "none"}, {"FXAA", "fxaa"}, {"FXAA Extreme", "fxaa_extreme"}}),
                   Pick("New Shaders", "vulkan_async_skip_incomplete_frames",
                        {{"Wait", "true"}, {"Keep Moving", "false"}},
                        "The first time a place is seen its shaders are built. Wait: short "
                        "hitches. Keep Moving: no hitch, some things appear a moment later."),
                   Toggle("Show FPS", "ge_show_fps")}});
  tabs.push_back({"PICTURE", "PICTURE",
                  {Toggle("Post-Processing", "postfx_enabled", "The settings below apply with this on."),
                   Slider("Brightness", "postfx_brightness", -1.0f, 1.0f, 0.02f),
                   Slider("Contrast", "postfx_contrast", 0.0f, 2.0f, 0.02f),
                   Slider("Saturation", "postfx_saturation", 0.0f, 2.0f, 0.02f),
                   Slider("Vibrance", "postfx_vibrance", -1.0f, 1.0f, 0.02f),
                   Slider("Temperature", "postfx_temperature", -1.0f, 1.0f, 0.02f),
                   Slider("Gamma", "postfx_gamma", 0.3f, 3.0f, 0.02f),
                   Slider("Vignette", "postfx_vignette", 0.0f, 1.0f, 0.02f),
                   Slider("Scanlines", "postfx_scanlines", 0.0f, 1.0f, 0.02f)}});
  Tab buttons{"BUTTONS", "BUTTONS", {}};
  for (int a = 0; a < kActionCount; ++a) {
    Row r{Kind::Bind, kActions[a].label};
    r.action = a;
    buttons.rows.push_back(r);
  }
  Row reset{Kind::Action, "Reset to Default"};
  reset.run = [] {
    for (const Action& a : kActions) SetS(a.cvar, kSources[a.native].id);
    LoadMap();
  };
  buttons.rows.push_back(reset);
  tabs.push_back(std::move(buttons));
  Row resume{Kind::Action, "Resume Game"};
  resume.run = [] {};  // closes the menu (see Choose)
  Row restart{Kind::Action, "Restart Game"};
  restart.help = "Saves the settings and starts the game again, for settings marked RESTART REQUIRED.";
  restart.run = [] {
    if (g_hooks.restart) g_hooks.restart();
  };
  Row quit{Kind::Action, "Quit Game"};
  quit.run = [] {
    if (g_hooks.quit) g_hooks.quit();
  };
  tabs.push_back({"EXTRAS", "EXTRAS",
                  {Toggle("Unlock Everything", "ge_unlock_all",
                          "Every mission and difficulty, 007 mode and all cheats, as completed."),
                   Toggle("N64 Glass and Cameras", "ge_n64_glass_hits",
                          "Bullets pass through door windows; a shot on a camera's lens destroys it."),
                   Toggle("Rigid Classic Heads", "ge_classic_heads_rigid",
                          "Classic graphics: guard heads move with the neck as on the N64."),
                   Toggle("Shared Bullet Holes", "ge_shared_holes",
                          "Bullet holes show in both graphics modes."),
                   resume, restart, quit}});
  return tabs;
}

std::string ValueText(const Row& r) {
  switch (r.kind) {
    case Kind::Toggle:
      return GetB(r.cvar) ? "ON" : "OFF";
    case Kind::Slider:
      return Fmt(GetF(r.cvar));
    case Kind::Choice: {
      const std::string cur = GetS(r.cvar);
      for (const Choice& c : r.choices)
        if (cur == c.value) return c.label;
      // A number cvar (the stick response): the nearest choice.
      const float f = float(std::atof(cur.c_str()));
      const Choice* best = &r.choices.front();
      for (const Choice& c : r.choices)
        if (std::fabs(std::atof(c.value) - f) < std::fabs(std::atof(best->value) - f)) best = &c;
      return best->label;
    }
    case Kind::Bind:
      return kSources[g_map[r.action].load()].label;
    case Kind::Action:
      return {};
  }
  return {};
}

// Left/right on a row (dir -1 / +1).
void Change(const Row& r, int dir) {
  switch (r.kind) {
    case Kind::Toggle:
      SetS(r.cvar, GetB(r.cvar) ? "false" : "true");
      break;
    case Kind::Slider: {
      float v = GetF(r.cvar) + dir * r.step;
      v = std::clamp(v, r.min, r.max);
      v = std::round(v / r.step) * r.step;
      SetS(r.cvar, std::to_string(v));
      break;
    }
    case Kind::Choice: {
      const std::string label = ValueText(r);
      int i = 0;
      for (int k = 0; k < int(r.choices.size()); ++k)
        if (label == r.choices[k].label) i = k;
      const int n = int(r.choices.size());
      i = (i + dir + n) % n;
      SetS(r.cvar, r.choices[i].value);
      if (std::string(r.cvar) == "ge_upscaling") {
        SetS("present_effect", GetS("ge_upscaling") == "off" ? "bilinear" : "fsr");
        if (g_hooks.upscaling_changed) g_hooks.upscaling_changed();
      }
      break;
    }
    default:
      break;
  }
  LoadGyro();
}

// --- The overlay ---------------------------------------------------------------
// Palette of the PC port's briefing folder (ge_menu.cpp).
constexpr ImU32 kFolder = IM_COL32(214, 201, 162, 255);
constexpr ImU32 kFolderEdge = IM_COL32(120, 108, 78, 255);
constexpr ImU32 kTab = IM_COL32(196, 184, 146, 255);
constexpr ImU32 kTabSel = IM_COL32(224, 213, 176, 255);
constexpr ImU32 kInk = IM_COL32(52, 44, 32, 255);
constexpr ImU32 kInkDim = IM_COL32(92, 82, 60, 255);
constexpr ImU32 kTitle = IM_COL32(40, 33, 24, 255);
constexpr ImU32 kReticle = IM_COL32(196, 36, 28, 255);
constexpr ImU32 kStamp = IM_COL32(176, 42, 34, 60);

// --- DualSense button icons -----------------------------------------------------
// Drawn with ImGui shapes (the idea of mkw-pit-stop's pad_icons.cpp, MIT): dark
// buttons with paper-coloured symbols, to sit on the folder.
enum Icon { kIcoCross, kIcoCircle, kIcoSquare, kIcoTriangle, kIcoL1, kIcoR1, kIcoL2, kIcoR2,
            kIcoL3, kIcoR3, kIcoTouchpad, kIcoOptions, kIcoDpadUD, kIcoDpadLR };
// kSources' order, so a source's index is its icon.
static_assert(kIcoTouchpad == 10, "icons follow kSources");

constexpr ImU32 kIconBody = IM_COL32(58, 50, 38, 255);
constexpr ImU32 kIconMark = IM_COL32(236, 228, 204, 255);

// Draws the icon centred at c, h high; returns its width.
float DrawIcon(ImDrawList* dl, ImFont* font, ImVec2 c, float h, int icon, ImU32 body = kIconBody) {
  const float r = h * 0.5f, k = h * 0.21f, t = h * 0.085f;
  auto label = [&](const char* txt, float size) {
    const ImVec2 ts = font->CalcTextSizeA(size, FLT_MAX, 0, txt);
    dl->AddText(font, size, {c.x - ts.x * 0.5f, c.y - ts.y * 0.5f}, kIconMark, txt);
  };
  switch (icon) {
    case kIcoCross: case kIcoCircle: case kIcoSquare: case kIcoTriangle:
      dl->AddCircleFilled(c, r, body);
      if (icon == kIcoCross) {
        dl->AddLine({c.x - k, c.y - k}, {c.x + k, c.y + k}, kIconMark, t);
        dl->AddLine({c.x - k, c.y + k}, {c.x + k, c.y - k}, kIconMark, t);
      } else if (icon == kIcoCircle) {
        dl->AddCircle(c, k * 1.05f, kIconMark, 0, t);
      } else if (icon == kIcoSquare) {
        dl->AddRect({c.x - k, c.y - k}, {c.x + k, c.y + k}, kIconMark, 0, 0, t);
      } else {
        dl->AddTriangle({c.x, c.y - k * 1.15f}, {c.x - k * 1.1f, c.y + k * 0.8f},
                        {c.x + k * 1.1f, c.y + k * 0.8f}, kIconMark, t);
      }
      return h;
    case kIcoL3: case kIcoR3:  // a stick: ring around the label
      dl->AddCircleFilled(c, r, body);
      dl->AddCircle(c, r * 0.78f, kIconMark, 0, h * 0.05f);
      label(icon == kIcoL3 ? "L3" : "R3", h * 0.40f);
      return h;
    case kIcoL1: case kIcoR1: case kIcoL2: case kIcoR2: {  // shoulder / trigger tabs
      const bool trig = icon == kIcoL2 || icon == kIcoR2;
      const float hw = h * 0.68f, top = trig ? h * 0.5f : h * 0.36f;
      dl->AddRectFilled({c.x - hw, c.y - top}, {c.x + hw, c.y + h * 0.36f}, body, h * 0.22f,
                        trig ? ImDrawFlags_RoundCornersTop : ImDrawFlags_RoundCornersAll);
      const char* names[] = {"L1", "R1", "L2", "R2"};
      label(names[icon - kIcoL1], h * 0.46f);
      return hw * 2;
    }
    case kIcoTouchpad: {
      const float hw = h * 0.95f, hh = h * 0.40f;
      dl->AddRectFilled({c.x - hw, c.y - hh}, {c.x + hw, c.y + hh}, body, h * 0.12f,
                        ImDrawFlags_RoundCornersBottom);
      dl->AddLine({c.x - hw * 0.6f, c.y + hh * 0.35f}, {c.x + hw * 0.6f, c.y + hh * 0.35f}, kIconMark,
                  h * 0.05f);
      return hw * 2;
    }
    case kIcoOptions: {  // a pill with three lines
      const float hw = h * 0.26f, hh = h * 0.42f;
      dl->AddRectFilled({c.x - hw, c.y - hh}, {c.x + hw, c.y + hh}, body, hw);
      for (int i = -1; i <= 1; ++i)
        dl->AddLine({c.x - hw * 0.5f, c.y + i * h * 0.13f}, {c.x + hw * 0.5f, c.y + i * h * 0.13f},
                    kIconMark, h * 0.05f);
      return hw * 2;
    }
    default: {  // the d-pad, arrows on the two directions used
      const float L = r, w = h * 0.17f, a = h * 0.12f, d = L * 0.62f;
      dl->AddRectFilled({c.x - L, c.y - w}, {c.x + L, c.y + w}, body, h * 0.04f);
      dl->AddRectFilled({c.x - w, c.y - L}, {c.x + w, c.y + L}, body, h * 0.04f);
      if (icon == kIcoDpadUD) {
        dl->AddTriangleFilled({c.x, c.y - d - a}, {c.x - a, c.y - d + a * 0.6f}, {c.x + a, c.y - d + a * 0.6f}, kIconMark);
        dl->AddTriangleFilled({c.x, c.y + d + a}, {c.x + a, c.y + d - a * 0.6f}, {c.x - a, c.y + d - a * 0.6f}, kIconMark);
      } else {
        dl->AddTriangleFilled({c.x - d - a, c.y}, {c.x - d + a * 0.6f, c.y + a}, {c.x - d + a * 0.6f, c.y - a}, kIconMark);
        dl->AddTriangleFilled({c.x + d + a, c.y}, {c.x + d - a * 0.6f, c.y - a}, {c.x + d - a * 0.6f, c.y + a}, kIconMark);
      }
      return h;
    }
  }
}

// A line of icons and words, from x at the text's top y: {icon, text} pairs, icon -1 for none.
struct HintPart { int icon; const char* text; };
void DrawHint(ImDrawList* dl, ImFont* font, float size, ImVec2 p, ImU32 col,
              std::initializer_list<HintPart> parts) {
  float x = p.x;
  const float h = size * 1.15f, gap = size * 0.3f;
  for (const HintPart& part : parts) {
    if (part.icon >= 0) {
      // Measure first with a throwaway: the icon's width depends on its kind.
      const float w = part.icon == kIcoTouchpad ? h * 1.9f
                      : (part.icon >= kIcoL1 && part.icon <= kIcoR2) ? h * 1.36f
                      : part.icon == kIcoOptions ? h * 0.52f : h;
      DrawIcon(dl, font, {x + w * 0.5f, p.y + size * 0.55f}, h, part.icon);
      x += w + gap;
    }
    if (part.text && *part.text) {
      dl->AddText(font, size, {x, p.y}, col, part.text);
      x += font->CalcTextSizeA(size, FLT_MAX, 0, part.text).x + gap * 2.5f;
    }
  }
}

uint64_t NowMs() {
  return uint64_t(std::chrono::duration_cast<std::chrono::milliseconds>(
                      std::chrono::steady_clock::now().time_since_epoch())
                      .count());
}

// Draws text turned by `angle` (radians) about `pivot` (as ge_menu.cpp does).
void AddTextRotated(ImDrawList* dl, ImFont* font, float size, ImVec2 pos, ImU32 col,
                    const char* text, float angle, ImVec2 pivot) {
  const int v0 = dl->VtxBuffer.Size;
  dl->AddText(font, size, pos, col, text);
  const float sn = std::sin(angle), cs = std::cos(angle);
  for (int i = v0; i < dl->VtxBuffer.Size; ++i) {
    ImDrawVert& v = dl->VtxBuffer[i];
    const float dx = v.pos.x - pivot.x, dy = v.pos.y - pivot.y;
    v.pos.x = pivot.x + dx * cs - dy * sn;
    v.pos.y = pivot.y + dx * sn + dy * cs;
  }
}

class Ps5Menu;
Ps5Menu* g_menu = nullptr;

class Ps5Menu : public rex::ui::ImGuiDialog {
 public:
  explicit Ps5Menu(rex::ui::ImGuiDrawer* drawer) : rex::ui::ImGuiDialog(drawer), tabs_(BuildTabs()) {
    PadState p;
    if (rex::input::ps5::ReadFirstPad(&p)) prev_ = Buttons(p);  // the opening combo is no press
  }

 protected:
  void OnClose() override {
    g_menu = nullptr;
    g_capturing.store(false);
    if (g_hooks.persist) g_hooks.persist();
    g_swallow.store(true);
    g_open.store(false);
    if (g_hooks.pause_game) g_hooks.pause_game(false);
    REXLOG_INFO("PS5 menu closed");
  }

  void OnDraw(ImGuiIO& io) override {
    HandleInput();
    if (closing_) {
      closing_ = false;
      Close();
      return;
    }
    Paint(io);
  }

 private:
  // DualSense buttons plus the left stick as a d-pad.
  static uint32_t Buttons(const PadState& p) {
    uint32_t b = p.buttons;
    if (p.ly < 64) b |= pad::kUp;
    if (p.ly > 192) b |= pad::kDown;
    if (p.lx < 64) b |= pad::kLeft;
    if (p.lx > 192) b |= pad::kRight;
    if (p.l2 > 64) b |= pad::kL2;
    if (p.r2 > 64) b |= pad::kR2;
    return b;
  }

  void HandleInput() {
    PadState p;
    if (!rex::input::ps5::ReadFirstPad(&p)) return;
    const uint32_t now_b = Buttons(p);
    const uint32_t pressed = now_b & ~prev_;
    prev_ = now_b;
    const uint64_t now = NowMs();

    if (g_capturing.load()) {  // BUTTONS: the next button pressed
      if (pressed & pad::kOptions) {
        g_capturing.store(false);
        return;
      }
      for (int s = 0; s < kSourceCount; ++s) {
        if (!(pressed & kSources[s].bit)) continue;
        const Row& r = tabs_[tab_].rows[row_];
        SetS(kActions[r.action].cvar, kSources[s].id);
        LoadMap();
        g_capturing.store(false);
        break;
      }
      return;
    }

    if ((pressed & pad::kCircle) || (pressed & pad::kOptions) || (pressed & pad::kTouchpad)) {
      closing_ = true;
      return;
    }
    const int ntabs = int(tabs_.size());
    if (pressed & pad::kR1) tab_ = (tab_ + 1) % ntabs, row_ = 0;
    if (pressed & pad::kL1) tab_ = (tab_ + ntabs - 1) % ntabs, row_ = 0;

    // Directions repeat while held.
    auto dir_pressed = [&](uint32_t bit, int idx) {
      if (pressed & bit) {
        repeat_at_[idx] = now + 380;
        return true;
      }
      if ((now_b & bit) && now >= repeat_at_[idx]) {
        repeat_at_[idx] = now + 70;
        return true;
      }
      return false;
    };
    const std::vector<Row>& rows = tabs_[tab_].rows;
    const int nrows = int(rows.size());
    if (dir_pressed(pad::kUp, 0)) row_ = (row_ + nrows - 1) % nrows;
    if (dir_pressed(pad::kDown, 1)) row_ = (row_ + 1) % nrows;
    const Row& r = rows[row_];
    if (dir_pressed(pad::kLeft, 2)) Change(r, -1);
    if (dir_pressed(pad::kRight, 3)) Change(r, +1);
    if (pressed & pad::kCross) Choose(r);
  }

  void Choose(const Row& r) {
    switch (r.kind) {
      case Kind::Toggle:
      case Kind::Choice:
        Change(r, +1);
        break;
      case Kind::Bind:
        g_capturing.store(true);
        break;
      case Kind::Action:
        r.run();
        if (std::string(r.label) == "Resume Game") closing_ = true;
        break;
      default:
        break;
    }
  }

  void Paint(ImGuiIO& io) {
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    const ImVec2 ds = io.DisplaySize;
    const float s = ds.y / 720.0f;  // laid out for 1280x720
    dl->AddRectFilled({0, 0}, ds, IM_COL32(0, 0, 0, 150));

    // The folder, with its tabs down the right edge.
    const float fw = 760 * s, fh = 600 * s;
    const ImVec2 f0{(ds.x - fw) * 0.5f - 30 * s, (ds.y - fh) * 0.5f};
    const ImVec2 f1{f0.x + fw, f0.y + fh};
    const int ntabs = int(tabs_.size());
    const float tw = 56 * s, th = fh / ntabs;
    for (int t = 0; t < ntabs; ++t) {
      const bool sel = t == tab_;
      const ImVec2 a{f1.x - 6 * s, f0.y + t * th + 4 * s};
      const ImVec2 b{f1.x + tw - (sel ? 0 : 8 * s), f0.y + (t + 1) * th - 4 * s};
      dl->AddRectFilled(a, b, sel ? kTabSel : kTab, 8 * s, ImDrawFlags_RoundCornersRight);
      dl->AddRect(a, b, kFolderEdge, 8 * s, ImDrawFlags_RoundCornersRight, 2 * s);
      // The label, turned to read down the tab (as on the PC port's folder).
      const char* label = tabs_[t].label;
      float ls = 19 * s;
      ImVec2 sz = Sans()->CalcTextSizeA(ls, FLT_MAX, 0, label);
      if (sz.x > th - 18 * s) {  // fit the tab
        ls *= (th - 18 * s) / sz.x;
        sz = Sans()->CalcTextSizeA(ls, FLT_MAX, 0, label);
      }
      const ImVec2 centre{(a.x + b.x) * 0.5f + 2 * s, (a.y + b.y) * 0.5f};
      AddTextRotated(dl, Sans(), ls, {centre.x - sz.x * 0.5f, centre.y - sz.y * 0.5f},
                     sel ? kTitle : kInkDim, label, 1.5707963f, centre);
    }
    dl->AddRectFilled(f0, f1, kFolder, 6 * s);
    dl->AddRect(f0, f1, kFolderEdge, 6 * s, 0, 3 * s);

    // Stamp and heading.
    const char* stamp = "CLASSIFIED";
    const float ss = 64 * s;
    const ImVec2 st = Serif()->CalcTextSizeA(ss, FLT_MAX, 0, stamp);
    dl->AddText(Serif(), ss, {f1.x - st.x - 30 * s, f1.y - st.y - 24 * s}, kStamp, stamp);
    const Tab& tab = tabs_[tab_];
    dl->AddText(Serif(), 44 * s, {f0.x + 40 * s, f0.y + 26 * s}, kTitle, tab.title);
    dl->AddLine({f0.x + 40 * s, f0.y + 82 * s}, {f1.x - 40 * s, f0.y + 82 * s}, kInkDim, 2 * s);

    // Rows.
    const float rs = 25 * s, rh = 40 * s;
    const float label_x = f0.x + 70 * s, value_x = f0.x + fw * 0.60f;
    float y = f0.y + 100 * s;
    for (int i = 0; i < int(tab.rows.size()); ++i, y += rh) {
      const Row& r = tab.rows[i];
      const bool sel = i == row_;
      if (sel) {  // the red reticle
        const ImVec2 c{f0.x + 44 * s, y + rs * 0.55f};
        dl->AddCircle(c, 10 * s, kReticle, 0, 2.5f * s);
        dl->AddLine({c.x - 15 * s, c.y}, {c.x + 15 * s, c.y}, kReticle, 2 * s);
        dl->AddLine({c.x, c.y - 15 * s}, {c.x, c.y + 15 * s}, kReticle, 2 * s);
      }
      dl->AddText(Sans(), rs, {label_x, y}, sel ? kTitle : kInk, r.label);
      std::string v = ValueText(r);
      if (r.kind == Kind::Bind && sel && g_capturing.load()) v = "PRESS A BUTTON...";
      if (r.kind == Kind::Slider) {  // a bar under the number
        const float bw = 150 * s, frac = (GetF(r.cvar) - r.min) / (r.max - r.min);
        const ImVec2 b0{value_x + 90 * s, y + rs * 0.45f};
        dl->AddRectFilled(b0, {b0.x + bw, b0.y + 6 * s}, kTab);
        dl->AddRectFilled(b0, {b0.x + bw * std::clamp(frac, 0.0f, 1.0f), b0.y + 6 * s}, kReticle);
      }
      if (r.kind == Kind::Bind && !(sel && g_capturing.load())) {
        const float ih = rs * 1.15f;
        const int src = g_map[r.action].load();
        const float w = src == kIcoTouchpad ? ih * 1.9f
                        : (src >= kIcoL1 && src <= kIcoR2) ? ih * 1.36f : ih;
        DrawIcon(dl, Sans(), {value_x + w * 0.5f, y + rs * 0.6f}, ih, src,
                 sel ? kReticle : kIconBody);
        dl->AddText(Sans(), rs * 0.8f, {value_x + w + 16 * s, y + rs * 0.12f}, sel ? kReticle : kInkDim,
                    v.c_str());
      } else if (!v.empty()) {
        const std::string shown = r.kind == Kind::Bind || r.kind == Kind::Slider ? v : "< " + v + " >";
        dl->AddText(Sans(), rs, {value_x, y}, sel ? kReticle : kInk, shown.c_str());
        if (NeedsRestart(r)) {
          const float vw = Sans()->CalcTextSizeA(rs, FLT_MAX, 0, shown.c_str()).x;
          dl->AddText(Sans(), rs * 0.62f, {value_x + vw + 14 * s, y + rs * 0.3f}, kReticle,
                      "RESTART REQUIRED");
        }
      }
    }

    // Help for the row, and the buttons.
    const Row& r = tab.rows[row_];
    if (r.help)
      dl->AddText(Sans(), 18 * s, {f0.x + 40 * s, f1.y - 78 * s}, kInkDim, r.help);
    const ImVec2 hp{f0.x + 40 * s, f1.y - 48 * s};
    if (g_capturing.load())
      DrawHint(dl, Sans(), 18 * s, hp, kInkDim,
               {{-1, "Press the button for this action"}, {kIcoOptions, "cancel"}});
    else
      DrawHint(dl, Sans(), 18 * s, hp, kInkDim,
               {{kIcoL1, ""}, {kIcoR1, "page"}, {kIcoDpadUD, "choose"}, {kIcoDpadLR, "change"},
                {kIcoCross, "select"}, {kIcoCircle, "close"}});
  }

  std::vector<Tab> tabs_;
  int tab_ = 0;
  int row_ = 0;
  uint32_t prev_ = 0;
  uint64_t repeat_at_[4] = {};
  bool closing_ = false;
};

}  // namespace

void AddFonts(ImFontAtlas* atlas) {
  ImFontConfig config;
  config.OversampleH = 2;
  config.OversampleV = 2;
  g_sans = atlas->AddFontFromFileTTF("/app0/fonts/DejaVuSans-Bold.ttf", 40.0f, &config);
  g_serif = atlas->AddFontFromFileTTF("/app0/fonts/DejaVuSerif-Bold.ttf", 56.0f, &config);
  if (!g_sans || !g_serif) REXLOG_WARN("PS5 menu: fonts not found in /app0/fonts, using the SDK font");
}

// The loading screen while the stored shaders are compiled at start (the
// runtime does that before the game runs: no stutter for what was seen before).
class PreloadScreen : public rex::ui::ImGuiDialog {
 public:
  explicit PreloadScreen(rex::ui::ImGuiDrawer* drawer) : rex::ui::ImGuiDialog(drawer) {}

 protected:
  void OnDraw(ImGuiIO& io) override {
    const auto p = rex::graphics::GetShaderPreloadProgress();
    if (p.active) seen_ = true;
    if ((seen_ && !p.active) || (!seen_ && ++idle_frames_ > 1200)) {
      Close();
      return;
    }
    if (!p.active) return;
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    const ImVec2 ds = io.DisplaySize;
    const float s = ds.y / 1080.0f;
    dl->AddRectFilled({0, 0}, ds, IM_COL32(10, 9, 7, 255));
    const ImVec2 c{ds.x * 0.5f, ds.y * 0.5f};
    const ImVec2 f0{c.x - 360 * s, c.y - 120 * s}, f1{c.x + 360 * s, c.y + 120 * s};
    dl->AddRectFilled({f0.x + 10 * s, f0.y + 12 * s}, {f1.x + 10 * s, f1.y + 12 * s}, IM_COL32(0, 0, 0, 120), 6 * s);
    dl->AddRectFilled(f0, f1, kFolder, 6 * s);
    dl->AddRect(f0, f1, kFolderEdge, 6 * s, 0, 2 * s);
    dl->AddText(Serif(), 44 * s, {f0.x + 40 * s, f0.y + 26 * s}, kTitle, "GOLDENEYE 007");
    char line[96];
    if (p.total)
      std::snprintf(line, sizeof(line), "Preparing shaders  %u / %u", p.done, p.total);
    else
      std::snprintf(line, sizeof(line), "Preparing shaders...");
    dl->AddText(Sans(), 24 * s, {f0.x + 40 * s, f0.y + 100 * s}, kInk, line);
    const ImVec2 b0{f0.x + 40 * s, f0.y + 150 * s}, b1{f1.x - 40 * s, f0.y + 162 * s};
    dl->AddRectFilled(b0, b1, kTab);
    const float frac = p.total ? float(p.done) / float(p.total) : 0.0f;
    dl->AddRectFilled(b0, {b0.x + (b1.x - b0.x) * std::clamp(frac, 0.0f, 1.0f), b1.y}, kReticle);
    dl->AddText(Sans(), 17 * s, {f0.x + 40 * s, f0.y + 184 * s}, kInkDim,
                "Only what you have seen before. New places compile once, then are kept.");
  }

 private:
  bool seen_ = false;
  int idle_frames_ = 0;
};

void Install(Hooks hooks) {
  g_hooks = std::move(hooks);
  LoadMap();
  LoadGyro();
  for (const Tab& tab : BuildTabs())  // every row's value at start (see NeedsRestart)
    for (const Row& r : tab.rows)
      if (r.cvar) g_boot.emplace_back(r.cvar, rex::cvar::GetFlagByName(r.cvar));
  rex::input::ps5::SetPadFilter(Filter);
  if (g_hooks.drawer) new PreloadScreen(g_hooks.drawer);  // deletes itself when done
}

void Open() {
  if (g_menu || !g_hooks.drawer) return;
  g_open.store(true);
  if (g_hooks.pause_game) g_hooks.pause_game(true);
  g_menu = new Ps5Menu(g_hooks.drawer);
  REXLOG_INFO("PS5 menu opened");
}

}  // namespace ge::ps5menu
