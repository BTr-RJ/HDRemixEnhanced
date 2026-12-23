#!/usr/bin/env python3
"""Exercise the shipping three-seat handoff with reordered EOS membership and reports.

Run from a developer shell with clang++ or g++. No EOS account or SDK needed.
For the live check keep one casual room: phone A hosts, PC B joins, Linux C
watches. Win as B, then as C. Check C/B/A, C/A/B (P1/P2/viewer), the first
KO of each new pair, and the return to C/B/A. Keep Relay forced on both PCs.
"""
from pathlib import Path
import os
import subprocess
import tempfile

src = Path(__file__).resolve().parents[2] / "tools"
room = (src / "eos_casual_lobby.h").read_text(encoding="utf-8")


def extract(source, begin, end="\n  }"):
    at = source.index(begin)
    return source[at:source.index(end, at) + len(end)]


test = r"""
#include <cassert>
#include <chrono>
#include <map>
#include <optional>
#include <string>
#include <vector>
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;
using EOS_ProductUserId = const char*;
struct EosMenuMailbox {
  mutable std::string order;
  bool TakeBytes(const char*, std::string& result, unsigned&, int) const {
    if (order.empty()) return false;
    result.swap(order);
    order.clear();
    return true;
  }
};
struct Room {
""" + extract(room, "  struct NativePair {", "\n  };") + r"""
  const char* local_;
  const char* owner_;
  bool coordinator_;
  std::string id_ = "relay";
  unsigned pair_sequence_ = 1;
  NativePair observed_, approved_, pair_;
  std::map<const char*, int> members_;
  std::map<const char*, NativePair> reports_;
  std::string pending_order_;
  Clock::time_point next_report_{}, resolve_until_{}, next_pair_{}, handoff_until_{};
  std::vector<std::string> sent;
  bool RoutingNativeRoom() const {return true;}
  std::string RouteCode(const char* p) {return std::string(12,*p);}
  uint64_t PlayerMatchXuid(const std::string& s) {return s.back();}
  void Send(const char*, char kind, std::string_view data) {
    sent.push_back(std::string(1,kind)+std::string(data));
  }
""" + extract(room, "  std::optional<NativePair> TakeNativePair(") + r"""
  void receive(const char* from, char kind, NativePair seats) {
    auto data = RouteCode(seats.first)+RouteCode(seats.second);
""" + extract(room, "        if (kind == 'P') {\n          if (pair_", "\n        }\n      } else if (kind == 'F'").split("\n      } else if (kind == 'F'")[0] + r"""
  }
};
struct Viewer {
  unsigned awaiting_until = 0;
""" + extract((src.parent / "src/netplay_hook.cpp").read_text(encoding="utf-8"), "  bool LateEntry(") + r"""
};
int main() {
  Viewer viewer;
  assert(viewer.LateEntry(false));  // Mid-fight join, native lobby owns result.
  viewer.awaiting_until=15000;
  assert(!viewer.LateEntry(false)); // Menu got the block after native start.
  assert(!viewer.LateEntry(true));  // Fight step got the block first.
  viewer.awaiting_until=0;
  assert(viewer.LateEntry(false));  // New visit after cleanup.
  const char *a="A", *b="B", *c="C";
  Room owner{a,a,true}, win{b,a,false}, linuxPC{c,a,false};
  Room::NativePair ab{a,b}, cb{c,b}, ca{c,a};
  auto now=Clock::time_point{}+1s;
  auto mail=[](Room::NativePair pair) {
    std::string v="relay:";
    for(auto p:{pair.first,pair.second}) v+=std::string(7,0)+*p;
    return EosMenuMailbox{v};
  };
  for(auto r:{&win,&owner,&linuxPC}) {
    r->members_={{a,1},{b,1}};
    r->pair_=r->observed_=ab;
  }
  auto msg=mail(cb);
  assert(!win.TakeNativePair(msg,now,a));
  assert(msg.order.empty());
  for(auto r:{&win,&owner,&linuxPC}) r->members_[c]=1;
  now+=100ms;
  auto retire=win.TakeNativePair(msg,now,a);
  assert(!retire && win.pair_==ab && win.sent.size()==1);
  win.receive(a,'R',ab);
  assert(!win.TakeNativePair({},now+=100ms,nullptr));
  // The first P arrived before C was resolved. Retry the same order.
  assert(!win.TakeNativePair({},now+=400ms,nullptr) && win.sent.size()==2);
  assert(!linuxPC.TakeNativePair(mail(cb),now,nullptr));
  owner.receive(b,'P',cb);
  assert(!owner.TakeNativePair(mail(cb),now,b));
  assert(!owner.TakeNativePair({},now+=100ms,nullptr));
  owner.receive(c,'P',cb);
  assert(owner.TakeNativePair({},now+=100ms,nullptr)==cb);
  win.receive(a,'R',cb);
  linuxPC.receive(a,'R',cb);
  assert(win.TakeNativePair({},now,nullptr)==cb);
  assert(linuxPC.TakeNativePair({},now,nullptr)==cb);
  now+=1s;
  for(auto r:{&linuxPC,&win}) {
    assert(!r->TakeNativePair(mail(ca),now,r==&win?c:b));
    r->receive(a,'R',cb);
    assert(!r->TakeNativePair({},now+100ms,nullptr));
  }
  owner.receive(c,'P',ca);
  // B has not left Results yet. No socket teardown on a single vote.
  assert(!owner.TakeNativePair(mail(ca),now,nullptr));
  assert(!owner.TakeNativePair({},now+=6s,nullptr) && owner.pair_==cb);
  owner.receive(b,'P',ca);
  assert(owner.TakeNativePair({},now+=100ms,nullptr)==ca);
  now+=200ms;
  for(auto r:{&linuxPC,&win}) {
    r->receive(a,'R',ca);
    assert(r->TakeNativePair({},now,nullptr)==ca);
    assert(!r->TakeNativePair(mail(ca),now+200ms,r==&win?nullptr:a));
  }
}
"""
with tempfile.TemporaryDirectory() as temp:
    exe = Path(temp) / "rotation.exe"
    subprocess.run([os.getenv("CXX", "clang++"), "-std=c++20", "-x", "c++", "-", "-o", exe],
                   input=test.encode(), check=True)
    subprocess.run([exe], check=True, timeout=10)
print("PASS AB -> CB -> CA: delayed membership, lost report, stale approval repeated order and both spectator entry paths")
