#include "localization/ui_text.h"

#include <array>
#include <atomic>
#include <unordered_map>

#include "language_setting.h"
#include "localization/active_language.h"
#include "localization/game_text.h"

namespace ssf2t {
namespace localization {

extern const char kPtBrUiTextTsv[];
extern const char kFrUiTextTsv[];
extern const char kDeUiTextTsv[];
extern const char kItUiTextTsv[];
extern const char kEsUiTextTsv[];

namespace {

// The translated UI languages; English is the text in the source and needs no table. A new language is one more row
// here, one more `<code>_ui_text.cpp` and its entry in kGameLanguages.
struct UiLanguage {
  const char* key;
  const char* tsv;
};
constexpr std::array<UiLanguage, 5> kUiLanguages = {{{"pt-BR", kPtBrUiTextTsv},
                                                     {"fr-FR", kFrUiTextTsv},
                                                     {"de-DE", kDeUiTextTsv},
                                                     {"it-IT", kItUiTextTsv},
                                                     {"es-ES", kEsUiTextTsv}}};

// -1 is English.
int LanguageIndex(std::string_view key) {
  for (size_t i = 0; i < kUiLanguages.size(); ++i) {
    if (key == kUiLanguages[i].key) return int(i);
  }
  return -1;
}

std::atomic<int> g_active{-1};
std::atomic<bool> g_game_portuguese_brazil{false};

bool DecodeUi(std::string_view escaped, std::string& out) {
  std::string flattened;
  flattened.reserve(escaped.size());
  for (size_t i = 0; i < escaped.size(); ++i) {
    if (escaped[i] == '\\' && i + 1 < escaped.size() && escaped[i + 1] == 'n') {
      flattened.push_back('\n');
      ++i;
    } else if (escaped[i] == '\\' && i + 1 < escaped.size()) {
      flattened.push_back(escaped[i]);
      flattened.push_back(escaped[++i]);
    } else {
      flattened.push_back(escaped[i]);
    }
  }
  std::string decoded;
  if (!DecodeText(flattened, decoded)) return false;
  out = std::move(decoded);
  return true;
}

}  // namespace

void SetActiveLanguage(std::string_view key) { g_active = LanguageIndex(key); }

std::string_view ActiveLanguage() {
  const int active = g_active;
  return active < 0 ? std::string_view("en-US") : std::string_view(kUiLanguages[size_t(active)].key);
}

bool PortugueseBrazilSelected() { return ActiveLanguage() == kPortugueseBrazilKey; }

void SetGameLanguage(std::string_view key) { g_game_portuguese_brazil = key == kPortugueseBrazilKey; }

bool GamePortugueseBrazil() { return g_game_portuguese_brazil; }

UiTextTable ParseUiTextTable(std::string_view tsv) {
  UiTextTable table;
  size_t start = 0;
  uint32_t number = 0;
  while (start < tsv.size()) {
    size_t end = tsv.find('\n', start);
    if (end == std::string_view::npos) end = tsv.size();
    const std::string_view line = tsv.substr(start, end - start);
    start = end + 1;
    ++number;
    if (line.empty()) continue;
    const size_t tab = line.find('\t');
    UiTextRow row;
    if (tab == std::string_view::npos || line.find('\t', tab + 1) != std::string_view::npos ||
        !DecodeUi(line.substr(0, tab), row.english) || !DecodeUi(line.substr(tab + 1), row.text)) {
      table.errors.push_back("row " + std::to_string(number) + ": expected english and text columns");
      continue;
    }
    table.rows.push_back(std::move(row));
  }
  return table;
}

const UiTextTable& PortugueseBrazilUiText() { return *UiTextFor(kPortugueseBrazilKey); }

const UiTextTable* UiTextFor(std::string_view key) {
  static const std::array<UiTextTable, kUiLanguages.size()> tables = [] {
    std::array<UiTextTable, kUiLanguages.size()> parsed;
    for (size_t i = 0; i < kUiLanguages.size(); ++i) parsed[i] = ParseUiTextTable(kUiLanguages[i].tsv);
    return parsed;
  }();
  const int index = LanguageIndex(key);
  return index < 0 ? nullptr : &tables[size_t(index)];
}

}  // namespace localization

namespace {

using TextIndex = std::unordered_map<std::string_view, const std::string*>;

// The index of the active language, or nullptr for English. Built once per language, on first use.
const TextIndex* ActiveIndex() {
  const std::string_view key = localization::ActiveLanguage();
  const localization::UiTextTable* table = localization::UiTextFor(key);
  if (!table) return nullptr;
  static const auto indexes = [] {
    std::unordered_map<std::string_view, TextIndex> all;
    for (const char* language : {"pt-BR", "fr-FR", "de-DE", "it-IT", "es-ES"}) {
      TextIndex& map = all[language];
      for (const localization::UiTextRow& row : localization::UiTextFor(language)->rows) map.emplace(row.english, &row.text);
    }
    return all;
  }();
  const auto found = indexes.find(key);
  return found == indexes.end() ? nullptr : &found->second;
}

}  // namespace

const char* Tr(const char* english) {
  const TextIndex* index = english ? ActiveIndex() : nullptr;
  if (!index) return english;
  const auto found = index->find(english);
  return found == index->end() ? english : found->second->c_str();
}

std::string Tr(const std::string& english) {
  const TextIndex* index = ActiveIndex();
  if (!index) return english;
  const auto found = index->find(english);
  return found == index->end() ? english : *found->second;
}

}  // namespace ssf2t
