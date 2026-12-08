#pragma once

#include <string_view>

namespace ssf2t::localization {

// The language Tr() shows the program's own text in: the launcher language while the launcher is open, the game
// language once the game runs (its overlays, F6/F7/F9, Tournament, notifications). Unknown keys select English.
void SetActiveLanguage(std::string_view key);
// The key SetActiveLanguage last selected ("en-US" when none).
std::string_view ActiveLanguage();

bool PortugueseBrazilSelected();

// The language of the game itself, set when the game starts (ApplyLanguage). The game's string table follows only this,
// never the launcher language.
void SetGameLanguage(std::string_view key);
bool GamePortugueseBrazil();

}  // namespace ssf2t::localization
