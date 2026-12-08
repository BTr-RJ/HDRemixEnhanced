#pragma once

#include <cstdint>
#include <string_view>

namespace ssf2t {

// Two independent choices: the game's language (the setting every earlier version saved) and the launcher's.
inline constexpr char kLanguageSetting[] = "ssf2t_language";
inline constexpr char kDefaultLanguage[] = "en-US";
inline constexpr char kLanguageLabel[] = "Game Language";
inline constexpr char kLanguageHelp[] =
    "The language of the game and of the online overlays while you play. Applied when the game starts.";
inline constexpr char kLauncherLanguageSetting[] = "ssf2t_launcher_language";
inline constexpr char kLauncherLanguageLabel[] = "Launcher Language";
inline constexpr char kLauncherLanguageHelp[] =
    "The language of the launcher, the installer and the updater. Applied at once.";

// The Xbox 360 XC_LANGUAGE value the title reads through ExGetXConfigSetting (the SDK's user_language cvar).
struct GameLanguage {
  const char* key;
  const char* label;
  uint32_t xconfig_language;
};

inline constexpr char kPortugueseBrazilKey[] = "pt-BR";

// The title maps only five XC_LANGUAGE values to its string tables; every other value gives English. Português Brasil has
// no table of its own: it runs on the English slot and the port replaces the text.
inline constexpr GameLanguage kGameLanguages[] = {
    {"en-US", "English", 1},
    {"fr-FR", "Fran\xC3\xA7" "ais", 4},
    {"de-DE", "Deutsch", 3},
    {"it-IT", "Italiano", 6},
    {"es-ES", "Espa\xC3\xB1" "ol", 5},
    {kPortugueseBrazilKey, "Portugu\xC3\xAA" "s (Brasil)", 1},
};

// Each language is named in itself. The same list serves the launcher: every language the game has, plus pt-BR.
// An unknown value selects English.
constexpr const GameLanguage& LanguageFor(std::string_view key) {
  for (const GameLanguage& language : kGameLanguages) {
    if (key == language.key) {
      return language;
    }
  }
  return kGameLanguages[0];
}

}  // namespace ssf2t
