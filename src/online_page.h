#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "online/online_session.h"

#include "trg/launcher.h"
#include "trg/settings.h"

namespace ssf2t {

// The launcher's Online page: online play, the Epic account, the connection profile and route, and the ping
// readout. The game starts the EOS service itself when online play is on (online/online_session.h); players are known
// by their Epic account, so there is no name, address or connection test to set up here.
class OnlinePage {
 public:
  void SetUserData(const std::filesystem::path& user_data);
  // Applies the edited settings to the runtime and returns what the launcher's status line should say.
  std::vector<std::string> Tick(trg::SettingsStore& settings);
  void Draw(trg::Ui& ui);
  void DrawSocial(trg::Ui& ui);
  const char* AccountStatus() const;

 private:
  void DrawAccount(trg::Ui& ui);

  std::filesystem::path account_dir_;
  std::optional<online::SignedInAccount> account_;
  bool online_available_ = true;
  std::string online_problem_;
  int refresh_ = 0;
};

}  // namespace ssf2t
