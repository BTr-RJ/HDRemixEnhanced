#pragma once

// The social model shared by every client of the EOS bridge: the game today, the standalone launcher and other platforms
// later. It holds what a friend list shows and the JSON the bridge and its clients exchange through the social mailbox
// (`<menu control folder>/social`: request-N files from the client, event-N files from the bridge). No EOS types and no
// game types: the bridge, the game and the tests all include it.
//
// Privacy: only what Epic already shows a friend is carried: the display name and one activity per friend, from a closed
// list of texts this game sets itself. No addresses, ids of other products or free text from a player.

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "updater/json.h"

namespace ssf2t::online {

inline constexpr char kEpicFriendshipHelpUrl[] = "https://www.epicgames.com/help/c-34254770/a13694346";

enum class SocialState { kOffline, kOnline, kMenu, kLobby, kMatch };

struct SocialFriend {
  std::string id;    // the Epic account id
  std::string name;  // the Epic display name
  SocialState state = SocialState::kOffline;
  bool ranked = false;    // the activity is a Ranked one
  bool joinable = false;  // an open room of the same game that this player can enter
};

struct SocialRequest {
  std::string id;
  std::string name;
};

struct SocialInvite {
  std::string id;    // the EOS invite id
  std::string from;  // the friend's Epic account id
  std::string name;
  bool tournament = false;
};

struct SocialSnapshot {
  bool ready = false;  // signed in with an Epic account that grants the friends scope
  std::string self_name;
  uint32_t revision = 0;
  std::vector<SocialFriend> friends;
  std::vector<SocialRequest> incoming;
  std::vector<SocialRequest> outgoing;
  std::vector<SocialInvite> invites;
};

// The game's own activity texts: what the bridge publishes as the Epic presence and what a friend row is made from.
inline const char* PresenceText(SocialState state, bool ranked) {
  switch (state) {
    case SocialState::kOffline: return "";
    case SocialState::kOnline: return "Online";
    case SocialState::kMenu: return "In menus";
    case SocialState::kLobby: return ranked ? "In a Ranked lobby" : "In a lobby";
    case SocialState::kMatch: return ranked ? "In a Ranked match" : "In a match";
  }
  return "";
}

// A friend's presence text back into an activity. Anything else (another product, another version, free text) is plain
// online: the text of someone else is never shown.
inline SocialFriend ReadPresenceText(std::string_view text, bool in_our_game) {
  SocialFriend out;
  if (!in_our_game) {
    out.state = SocialState::kOnline;
    return out;
  }
  out.state = SocialState::kOnline;
  for (const SocialState state : {SocialState::kMenu, SocialState::kLobby, SocialState::kMatch}) {
    for (const bool ranked : {false, true}) {
      if (text == PresenceText(state, ranked)) {
        out.state = state;
        out.ranked = ranked;
        return out;
      }
    }
  }
  return out;
}

inline const char* StateKey(SocialState state) {
  switch (state) {
    case SocialState::kOffline: return "offline";
    case SocialState::kOnline: return "online";
    case SocialState::kMenu: return "menu";
    case SocialState::kLobby: return "lobby";
    case SocialState::kMatch: return "match";
  }
  return "offline";
}

inline SocialState StateFromKey(std::string_view key) {
  for (const SocialState state : {SocialState::kOnline, SocialState::kMenu, SocialState::kLobby, SocialState::kMatch}) {
    if (key == StateKey(state)) return state;
  }
  return SocialState::kOffline;
}

// The line under a friend's name.
inline std::string FriendStatusLine(const SocialFriend& friend_) {
  if (friend_.state == SocialState::kOffline) return "Offline";
  if (friend_.state == SocialState::kOnline) return "Online";
  return PresenceText(friend_.state, friend_.ranked);
}

// A name as the game's 15-character name buffer shows it: printable ASCII only, so every font draws it.
inline std::string GameName(std::string_view name, size_t limit = 15) {
  std::string out;
  for (const char c : name) {
    if (out.size() >= limit) break;
    out += (static_cast<unsigned char>(c) < 32 || static_cast<unsigned char>(c) > 126 || c == '|') ? '?' : c;
  }
  while (!out.empty() && out.back() == ' ') out.pop_back();
  return out;
}

// One row of the Invite Player list: every friend, only the ones who can take an invite selectable.
struct InviteChoice {
  std::string id;
  std::string name;
  std::string status;
  bool selectable = false;
};

inline std::vector<InviteChoice> InviteChoices(const SocialSnapshot& snapshot) {
  std::vector<InviteChoice> rows;
  for (const SocialFriend& f : snapshot.friends) {
    InviteChoice row{f.id, f.name, FriendStatusLine(f), false};
    // A lobby, fight or spectator session can defer a pending invitation.
    row.selectable = f.state != SocialState::kOffline;
    rows.push_back(std::move(row));
  }
  // Friends who can be invited first, then by name.
  std::stable_sort(rows.begin(), rows.end(), [](const InviteChoice& a, const InviteChoice& b) {
    if (a.selectable != b.selectable) return a.selectable;
    return a.name < b.name;
  });
  return rows;
}

// ---- wire ----

namespace social_wire {

inline std::string Quote(std::string_view text) {
  std::string out = "\"";
  for (const char c : text) {
    switch (c) {
      case '"': out += "\\\""; break;
      case '\\': out += "\\\\"; break;
      case '\n': out += "\\n"; break;
      case '\r': out += "\\r"; break;
      case '\t': out += "\\t"; break;
      default:
        if (static_cast<unsigned char>(c) < 0x20) {
          static constexpr char kHex[] = "0123456789abcdef";
          out += "\\u00";
          out += kHex[(c >> 4) & 0x0F];
          out += kHex[c & 0x0F];
        } else {
          out += c;
        }
    }
  }
  return out + "\"";
}

}  // namespace social_wire

inline std::string EncodeSocialSnapshot(const SocialSnapshot& s) {
  using social_wire::Quote;
  std::string out = "{\"ev\":\"social\",\"rev\":" + std::to_string(s.revision) + ",\"ready\":" + (s.ready ? "true" : "false") +
                    ",\"self\":" + Quote(s.self_name) + ",\"friends\":[";
  bool first = true;
  for (const SocialFriend& f : s.friends) {
    out += std::string(first ? "" : ",") + "{\"id\":" + Quote(f.id) + ",\"name\":" + Quote(f.name) + ",\"state\":" +
           Quote(StateKey(f.state)) + ",\"ranked\":" + (f.ranked ? "true" : "false") + ",\"joinable\":" +
           (f.joinable ? "true" : "false") + "}";
    first = false;
  }
  const auto requests = [&](const char* key, const std::vector<SocialRequest>& list) {
    out += std::string("],\"") + key + "\":[";
    bool first_row = true;
    for (const SocialRequest& r : list) {
      out += std::string(first_row ? "" : ",") + "{\"id\":" + Quote(r.id) + ",\"name\":" + Quote(r.name) + "}";
      first_row = false;
    }
  };
  requests("incoming", s.incoming);
  requests("outgoing", s.outgoing);
  out += "],\"invites\":[";
  first = true;
  for (const SocialInvite& i : s.invites) {
    out += std::string(first ? "" : ",") + "{\"id\":" + Quote(i.id) + ",\"from\":" + Quote(i.from) + ",\"name\":" +
           Quote(i.name) + (i.tournament ? ",\"tournament\":true}" : "}");
    first = false;
  }
  return out + "]}";
}

namespace social_wire {

namespace json = trg::update::json;

inline std::string Text(const json::Value* v) { return v && v->IsString() ? v->AsString() : std::string(); }
inline bool Flag(const json::Value* v) { return v && v->IsBool() && v->AsBool(); }

inline std::vector<SocialRequest> Requests(const json::Value* list) {
  std::vector<SocialRequest> out;
  if (!list || !list->IsArray()) return out;
  for (const json::Value& row : list->AsArray()) {
    if (row.IsObject() && !Text(row.Find("id")).empty()) out.push_back({Text(row.Find("id")), Text(row.Find("name"))});
  }
  return out;
}

}  // namespace social_wire

inline std::optional<SocialSnapshot> DecodeSocialSnapshot(const trg::update::json::Value& root) {
  using namespace social_wire;
  if (!root.IsObject() || Text(root.Find("ev")) != "social") return std::nullopt;
  SocialSnapshot s;
  s.ready = Flag(root.Find("ready"));
  s.self_name = Text(root.Find("self"));
  if (const auto* rev = root.Find("rev"); rev && rev->IsNumber() && rev->AsInt64()) s.revision = uint32_t(*rev->AsInt64());
  if (const auto* list = root.Find("friends"); list && list->IsArray()) {
    for (const json::Value& row : list->AsArray()) {
      if (!row.IsObject() || Text(row.Find("id")).empty()) continue;
      SocialFriend f;
      f.id = Text(row.Find("id"));
      f.name = Text(row.Find("name"));
      f.state = StateFromKey(Text(row.Find("state")));
      f.ranked = Flag(row.Find("ranked"));
      f.joinable = Flag(row.Find("joinable"));
      s.friends.push_back(std::move(f));
    }
  }
  s.incoming = Requests(root.Find("incoming"));
  s.outgoing = Requests(root.Find("outgoing"));
  if (const auto* list = root.Find("invites"); list && list->IsArray()) {
    for (const json::Value& row : list->AsArray()) {
      if (row.IsObject() && !Text(row.Find("id")).empty())
        s.invites.push_back({Text(row.Find("id")), Text(row.Find("from")), Text(row.Find("name")),
                             Flag(row.Find("tournament"))});
    }
  }
  return s;
}

// A request to the bridge: {"seq":N,"op":OP, "id":ID?, "name":NAME?}.
inline std::string EncodeSocialRequest(int seq, std::string_view op, std::string_view id = {}, std::string_view name = {}) {
  using social_wire::Quote;
  return "{\"seq\":" + std::to_string(seq) + ",\"op\":" + Quote(op) + (id.empty() ? "" : ",\"id\":" + Quote(id)) +
         (name.empty() ? "" : ",\"name\":" + Quote(name)) + "}";
}

inline constexpr size_t kLobbyChatTextBytes = 240;
inline constexpr size_t kLobbyChatWireBytes = kLobbyChatTextBytes * 2 + 2;
inline constexpr size_t kLobbyChatHistory = 32;

// The JSON parser validates UTF-8. A chat message is one printable line.
inline std::optional<std::string> DecodeLobbyChatText(std::string_view wire) {
  if (wire.size() > kLobbyChatWireBytes) return std::nullopt;
  const auto value = trg::update::json::Parse(wire);
  if (!value || !value->IsString()) return std::nullopt;
  const auto& text = value->AsString();
  if (text.size() > kLobbyChatTextBytes || text.find_first_not_of(' ') == std::string::npos ||
      std::any_of(text.begin(), text.end(), [](unsigned char ch) { return ch < 0x20 || ch == 0x7f; }))
    return std::nullopt;
  return text;
}

class LobbyChatRate {
 public:
  using Clock = std::chrono::steady_clock;

  bool Allow(Clock::time_point now) {
    if (next_ && now < *next_) return false;
    next_ = now + std::chrono::seconds(1);
    return true;
  }

 private:
  std::optional<Clock::time_point> next_;
};

struct LobbyChatLine {
  bool local;
  std::string text;
};

class LobbyChatHistory {
 public:
  bool SetRoom(std::string room) {
    if (room == room_) return false;
    room_ = std::move(room);
    lines_.clear();
    muted_ = false;
    unread_ = false;
    return true;
  }

  bool Add(bool local, std::string text) {
    if (room_.empty() || (!local && muted_)) return false;
    if (lines_.size() == kLobbyChatHistory) lines_.pop_front();
    lines_.push_back({local, std::move(text)});
    if (!local) unread_ = true;
    return true;
  }

  void SetMuted(bool muted) {
    muted_ = muted;
    if (muted) unread_ = false;
  }
  bool Muted() const { return muted_; }
  bool Unread() const { return unread_; }
  void MarkRead() { unread_ = false; }
  const std::string& Room() const { return room_; }
  const std::deque<LobbyChatLine>& Lines() const { return lines_; }

 private:
  std::string room_;
  std::deque<LobbyChatLine> lines_;
  bool muted_ = false;
  bool unread_ = false;
};

}  // namespace ssf2t::online
