# Languages

English is the default for both selectors. **Game Language** offers the five original Title Update #1 (TU023)
languages. **Launcher Language** also offers Português (Brasil).

| Key | Name shown | Game text (`XC_LANGUAGE`) | Port UI table |
| --- | --- | --- | --- |
| `en-US` | English | the game's own English table (1) | none: the English text in the source |
| `fr-FR` | Français | the game's own French table (4) | `src/localization/fr_fr_ui_text.cpp` |
| `de-DE` | Deutsch | the game's own German table (3) | `src/localization/de_de_ui_text.cpp` |
| `it-IT` | Italiano | the game's own Italian table (6) | `src/localization/it_it_ui_text.cpp` |
| `es-ES` | Español | the game's own Spanish table (5) | `src/localization/es_es_ui_text.cpp` |
| `pt-BR` | Português (Brasil) | Legacy setting preserved for existing users, with the port's text hooks (see `localization-pt-br.md`) | `src/localization/pt_br_ui_text.cpp` |

The game's languages come from TU023 itself: `TEXT/STR_<lang>.TXT` in `flog_x360.fpg` and the locales of
`ArcadeInfo.xml` (default, fr-fr, de-de, it-it, es-es). Each language is named in itself, in every launcher language.

## Two independent choices

Settings > Gameplay > Language holds two selectors; they may differ.

| Selector | Setting in `settings.toml` | Covers | Applied |
| --- | --- | --- | --- |
| Launcher Language | `ssf2t_launcher_language` | the launcher, its installer, updater, repair and error messages | at once, on the next frame |
| Game Language | `ssf2t_language` | the game (through the title's own `XC_LANGUAGE` mechanism) and the port's in-game text: F6 friends, F7 lobby chat, F9 voice, Tournament, notifications, invites, achievements overlay | when the game starts |

* `ssf2t_language` is the setting every earlier version saved, so an update keeps the game's language.
* `ssf2t_launcher_language` starts empty. On the first start of a version that has it, the launcher copies the game
  language into it, so the launcher keeps showing the language it showed before; a new installation is in English.
* Both live in `<user data>/settings.toml`, which updates, repairs and reinstalls never replace (`update_paths.cpp`
  protects it), so the choice survives them.
* Nothing in gameplay, netcode or determinism reads either setting. `XC_LANGUAGE` is set once, before the title starts.

## How the text is chosen

* `ssf2t::Tr(english)` (`src/localization/ui_text.h`) looks the English text up in the table of the active language and
  returns the English text when the table has no row: English is the fallback of every language.
* `localization::SetActiveLanguage(key)` picks the table: the launcher sets the launcher language every frame;
  `ApplyLanguage()` sets the game language when the game starts.
* `localization::SetGameLanguage(key)` is separate. Only the game-text hooks read it (`GamePortugueseBrazil()`), so a
  pt-BR launcher never changes the game's own text, and the reverse.
* The original game translations are the title's own tables, untouched; only pt-BR replaces text.

## Adding a language

1. Add the key, its own name and its `XC_LANGUAGE` to `kGameLanguages` (`src/language_setting.h`).
2. Add `src/localization/<code>_ui_text.cpp`: the English texts of `pt_br_ui_text.cpp`, in the same order, each followed
   by a tab and the translation. A row equal to English keeps a name or a technical term.
3. Add the table to `kUiLanguages` (`src/localization/ui_text.cpp`) and the file next to the other tables in
   `CMakeLists.txt` and `feature_parity.h`.
4. Add the choice to both selectors of `recomplauncher.json`.

The tables are plain data compiled into the program: the same files build on Windows and Linux and carry over to
Android, PS4 or PS5 ports, which need only call `SetActiveLanguage` and `SetGameLanguage`.

## Checks (`ssf2t_localization_tests`)

* Every table covers every English text, in order, with the same placeholders (`%d`, `##id`, glyph codes) and only
  glyphs the fonts hold (Latin-1; no em dash in game text). A table is at least 80% translated.
* Every `Tr("...")`, widget text and page description has a row.
* Sidebar page names fit (13 characters) in every language; language names stay native in every language.
* The launcher and game languages are separate settings; the game hooks follow only the game language.
* The launcher was also checked by screenshot in German, French, Spanish and Português (Brasil) at 1600x900 and at
  1022x593 (smallest tested window): no clipped or overlapping text. The footer's help text now gives way when it would
  run under the buttons.

## RecompLauncher

The RecompLauncher SDK has no language feature (no setting, token or variable). Both selectors are exposed through its
generic `settings`, which write the same two keys into `{data}/user/settings.toml` (see `recomplauncher.md`).
