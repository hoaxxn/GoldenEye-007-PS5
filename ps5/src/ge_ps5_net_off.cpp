// GoldenEye 007 - PS5 port: networking is off for now. This stands in for
// src/ge_lan_adapters_posix.cpp: no LAN adapters are listed, so the game finds
// no network for System Link, and Online Settings shows no LAN address.
// (Online play is off in every build; Check for Updates is off on the PS5,
// see src/ge_update_posix.h.) LAN multiplayer may follow later.
#include <cstdint>
#include <string>
#include <vector>

#include "ge_lan_adapters.h"

namespace ge {

std::vector<LanAdapter> ListLanAdapters() { return {}; }

std::string FormatIPv4(uint32_t a) {
  return std::to_string(a >> 24) + "." + std::to_string((a >> 16) & 0xFF) + "." +
         std::to_string((a >> 8) & 0xFF) + "." + std::to_string(a & 0xFF);
}

}  // namespace ge
