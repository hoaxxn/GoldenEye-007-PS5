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
#include <string>
#include <vector>

#include <imgui.h>

#include <rex/cvar.h>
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
};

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
  tabs.push_back({"VIDEO", "VIDEO",
                  {Pick("Screen Ratio", "ge_screen_ratio", {{"16:9", "16:9"}, {"4:3", "4:3"}, {"21:9", "21:9"}}),
                   Pick("Upscaling", "ge_upscaling", {{"FSR", "on"}, {"OFF", "off"}}),
                   Pick("Texture Filtering", "anisotropic_override",
                        {{"Bilinear", "0"}, {"4x", "3"}, {"8x", "4"}, {"16x", "5"}}),
                   Pick("Anti-Aliasing", "swap_post_effect",
                        {{"OFF", "none"}, {"FXAA", "fxaa"}, {"FXAA Extreme", "fxaa_extreme"}}),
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
  Row quit{Kind::Action, "Quit Game"};
  quit.run = [] {
    if (g_hooks.quit) g_hooks.quit();
  };
  tabs.push_back({"SYSTEM", "SYSTEM", {resume, quit}});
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

uint64_t NowMs() {
  return uint64_t(std::chrono::duration_cast<std::chrono::milliseconds>(
                      std::chrono::steady_clock::now().time_since_epoch())
                      .count());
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
      // The label, one letter under the other.
      const char* label = tabs_[t].label;
      const float ls = 17 * s;
      const int n = int(std::strlen(label));
      float y = (a.y + b.y) * 0.5f - n * ls * 0.5f;
      for (int i = 0; i < n; ++i, y += ls) {
        const char ch[2] = {label[i], 0};
        const ImVec2 sz = Sans()->CalcTextSizeA(ls, FLT_MAX, 0, ch);
        dl->AddText(Sans(), ls, {(a.x + b.x) * 0.5f - sz.x * 0.5f, y}, sel ? kTitle : kInkDim, ch);
      }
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
      if (!v.empty()) {
        const std::string shown = r.kind == Kind::Bind || r.kind == Kind::Slider ? v : "< " + v + " >";
        dl->AddText(Sans(), rs, {value_x, y}, sel ? kReticle : kInk, shown.c_str());
      }
    }

    // Help for the row, and the buttons.
    const Row& r = tab.rows[row_];
    if (r.help)
      dl->AddText(Sans(), 18 * s, {f0.x + 40 * s, f1.y - 78 * s}, kInkDim, r.help);
    const char* hint = g_capturing.load() ? "Press the button for this action  -  OPTIONS cancel"
                                          : "L1/R1 page   UP/DOWN choose   LEFT/RIGHT change   "
                                            "CROSS select   CIRCLE close";
    dl->AddText(Sans(), 18 * s, {f0.x + 40 * s, f1.y - 46 * s}, kInkDim, hint);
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

void Install(Hooks hooks) {
  g_hooks = std::move(hooks);
  LoadMap();
  rex::input::ps5::SetPadFilter(Filter);
}

void Open() {
  if (g_menu || !g_hooks.drawer) return;
  g_open.store(true);
  if (g_hooks.pause_game) g_hooks.pause_game(true);
  g_menu = new Ps5Menu(g_hooks.drawer);
  REXLOG_INFO("PS5 menu opened");
}

}  // namespace ge::ps5menu
