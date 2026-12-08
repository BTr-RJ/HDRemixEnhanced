#pragma once

#include "online/tournament.h"
#include "online/social.h"

namespace ssf2t::tournament {

struct View {
  std::string room;
  bool coordinator = false;
  bool busy = false;
  bool can_host = false;
  bool return_to_bracket = false;
  int capacity = 0;
  int local_seat = kNoSeat;
  std::vector<std::string> names;
  std::optional<Bracket> bracket;
  std::string notice;
};

inline std::string EncodeView(const View& view) {
  auto quote = online::social_wire::Quote;
  std::string names;
  for (const auto& name : view.names) {
    if (!names.empty()) names += ',';
    names += quote(name);
  }
  return "{\"room\":" + quote(view.room) + ",\"owner\":" + (view.coordinator ? "true" : "false") +
         ",\"busy\":" + (view.busy ? "true" : "false") + ",\"can_host\":" + (view.can_host ? "true" : "false") +
         ",\"return_to_bracket\":" + (view.return_to_bracket ? "true" : "false") + ",\"capacity\":" + std::to_string(view.capacity) + ",\"seat\":" + std::to_string(view.local_seat) +
         ",\"names\":[" + names + "],\"bracket\":" + quote(view.bracket ? view.bracket->Encode() : "") +
         ",\"notice\":" + quote(view.notice) + '}';
}

inline std::optional<View> DecodeView(std::string_view wire) {
  if (wire.size() > 8192) return {};
  const auto json = trg::update::json::Parse(wire);
  if (!json || !json->IsObject()) return {};
  auto text = [&](const char* key) -> std::string {
    const auto* v = json->Find(key);
    return v && v->IsString() ? v->AsString() : std::string();
  };
  auto flag = [&](const char* key) -> bool {
    const auto* v = json->Find(key);
    return v && v->IsBool() && v->AsBool();
  };
  auto number = [&](const char* key, int min, int max, int fallback) -> int {
    const auto* v = json->Find(key);
    const auto n = v ? v->AsInt64() : std::nullopt;
    return n && *n >= min && *n <= max ? int(*n) : fallback;
  };
  View out;
  out.room = text("room");
  out.notice = text("notice");
  out.coordinator = flag("owner");
  out.busy = flag("busy");
  out.can_host = flag("can_host");
  out.return_to_bracket = flag("return_to_bracket");
  out.capacity = number("capacity", 0, kMaxSeats, 0);
  out.local_seat = number("seat", -1, kMaxSeats - 1, -1);
  const auto* names = json->Find("names");
  if (!names || !names->IsArray() || names->AsArray().size() > kMaxSeats || out.room.size() > 128) return {};
  for (const auto& name : names->AsArray()) {
    if (!name.IsString() || name.AsString().size() > 192) return {};
    out.names.push_back(name.AsString());
  }
  const std::string bracket = text("bracket");
  if (!bracket.empty()) {
    out.bracket = Bracket::Decode(bracket);
    if (!out.bracket || out.bracket->rules().seats != int(out.names.size()) ||
        out.bracket->rules().seats != out.capacity || out.local_seat >= out.capacity) return {};
  }
  return out;
}

}  // namespace ssf2t::tournament
