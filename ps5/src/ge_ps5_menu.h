// GoldenEye 007 - PS5 port: the settings overlay (Options + touchpad), in the
// look of the PC port's briefing-folder menu, driven by the DualSense alone.
//
// Opening it pauses the game (its threads are held, the last picture stays on
// screen) and takes the controller from the game; closing it saves ge.toml
// and lets the game go on. It also does the PS5 button remapping (BUTTONS tab).
#pragma once

#include <functional>

struct ImFontAtlas;
namespace rex::ui {
class ImGuiDrawer;
}

namespace ge::ps5menu {

struct Hooks {
  rex::ui::ImGuiDrawer* drawer = nullptr;
  std::function<void(std::function<void()>)> post_ui;  // run on the UI thread
  std::function<void(bool)> pause_game;                // hold / release the game
  std::function<void()> persist;                       // write ge.toml
  std::function<void()> upscaling_changed;             // presenter re-reads its effect
  std::function<void()> quit;                          // close the game
  std::function<void()> restart;                       // save and start the game again
};

// The menu's fonts, from the app's OnConfigureFonts (bundled in <app>/fonts).
void AddFonts(ImFontAtlas* atlas);
// Starts watching the controller for Options + touchpad (and remapping it).
void Install(Hooks hooks);
// Opens the menu (UI thread), e.g. from the main menu's PC SETTINGS item.
void Open();

}  // namespace ge::ps5menu
