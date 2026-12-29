#include "save_states/menu_flow.h"
#include "skip_intro.h"
#include <cstdlib>
#include <fstream>
#include <iostream>

using namespace ssf2t::save_states;
unsigned checks = 0;
#define CHECK(x) do { ++checks; if (!(x)) { std::cerr << "failed line " << __LINE__ << '\n'; std::abort(); } } while (0)

int main(int argc, char** argv) {
  CHECK(!QueryMenu(0, nullptr));
  CHECK(!QueryMenu(69, nullptr));
  CHECK(QueryMenu(80, nullptr) == false);
  CHECK(QueryMenu(87, nullptr) == false);
  CHECK(!QueryMenu(88, nullptr));
  g_menu_query_handler.store(+[](MenuQuery q, const uint8_t*) { return q == MenuQuery::kClassic; });
  CHECK(QueryMenu(82, nullptr) == true);
  CHECK(QueryMenu(81, nullptr) == false);
  g_menu_query_handler.store(nullptr);
  const std::string main = "<FSM name=\"gameflow_fsm\"><State name=\"gameflow_fsm_Main_Menu_control_i000\">"
      "<entry>keep_entry();</entry><Transition dst=\"original_destination\"><signal>accept_SinglePlayerGame</signal>"
      "<action>keep_action();</action><guard>keep_guard();</guard></Transition></State></FSM>";
  auto patched = PatchSaveStateMenuFlow(main);
  CHECK(patched);
  CHECK(patched->find("<signal>GetIsReady(80);</signal>") != std::string::npos);
  CHECK(patched->find("<signal>accept_SinglePlayerGame</signal>") != std::string::npos);
  CHECK(patched->find("if (GetActiveControllerIndex() eq -1) { SetControllerMask(1); }") != std::string::npos);
  const auto action = patched->find("keep_action();"), guard = patched->find("keep_guard();");
  CHECK(patched->find("keep_action();", action + 1) != std::string::npos);
  CHECK(patched->find("keep_guard();", guard + 1) != std::string::npos);
  CHECK(!PatchSaveStateMenuFlow(*patched));
  for (const auto anchor : {"<State name=", "<signal>", "</signal>", "</Transition>", "</State>", "</FSM>"}) {
    auto damaged = main; const auto at = damaged.find(anchor); CHECK(at != std::string::npos);
    damaged.erase(at, std::string_view(anchor).size());
    CHECK(!PatchSaveStateMenuFlow(damaged));
  }
  auto duplicate = main; duplicate.insert(duplicate.find("</FSM>"), main.substr(main.find("<State"), main.find("</FSM>") - main.find("<State")));
  CHECK(!PatchSaveStateMenuFlow(duplicate));
  CHECK(!PatchSaveStateMenuFlow("<FSM name=\"player_match_fsm\"></FSM>"));
  CHECK(!PatchSaveStateMenuFlow(std::string(1024 * 1024 + 1, ' ')));
  // Optional local user-owned documents validate real anchors without copying
  // the game's XML into the source distribution or test fixtures.
  for (int i = 1; i < argc; ++i) {
    std::ifstream file(argv[i], std::ios::binary);
    CHECK(file.good());
    std::string xml((std::istreambuf_iterator<char>(file)), {});
    auto result = PatchSaveStateMenuFlow(xml); CHECK(result);
    CHECK(!PatchSaveStateMenuFlow(*result));
    if (xml.find("<FSM name=\"gameflow_fsm\">") != std::string::npos) {
      CHECK(ssf2t::PatchGameflowIntro(*result));
    } else {
      for (unsigned q = 80; q <= 87; ++q)
        CHECK(result->find("GetIsReady(" + std::to_string(q) + ");") != std::string::npos);
      CHECK(result->find("UIScreen_PopUntilIsTop(Logo); TransitionToCharacterSelect();") != std::string::npos);
    }
  }
  std::cout << checks << " checks, 0 failures\n";
}
