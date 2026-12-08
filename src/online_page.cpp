#include "online_page.h"

#include <string>

#include "infinite_time.h"
#include "localization/ui_text.h"
#include "online_runtime.h"
#include "online_setting.h"

namespace ssf2t {
namespace {

constexpr char kInfiniteTimeOff[] = "Infinite Time was turned off because Online play is on.";
constexpr char kSecretHelp[] =
    "Akuma, Evil Ryu and Violent Ken are in an Online Match only when both players have them on. Turn them on in "
    "Enhanced.";
constexpr char kAccountLabel[] = "Epic account";
constexpr char kAccountHelp[] =
    "Online play signs in with your Epic Games account and remembers it. Only your Epic display name is shown to "
    "other players.";
constexpr char kNotSignedIn[] = "Not signed in. The Epic sign-in page opens when you play with Online play on.";
constexpr char kSwitchLabel[] = "Switch account";
constexpr char kSwitchHelp[] = "The Epic sign-in page opens the next time you play, to choose another account.";
constexpr char kSwitched[] = "Choose the account on the Epic sign-in page when you press Play.";
constexpr char kSignOutLabel[] = "Sign out";
constexpr char kSignOutQuestion[] = "Sign out of your Epic account on this PC?";
constexpr char kSignedOut[] = "Signed out. The next online start asks for an Epic account.";
constexpr char kSignOutFailed[] = "Could not save the sign-out. Check that the user data folder can be written.";
#if defined(_WIN32)
constexpr char kSocialText[] =
    "In game: Shift+F3 opens the Epic overlay, F6 the friends list and invites, F7 the lobby chat and F9 voice.";
#else
constexpr char kSocialText[] = "In game: F6 opens the friends list and invites, F7 the lobby chat and F9 voice.";
#endif
constexpr char kUnavailableLabel[] = "Online service";

}  // namespace

void OnlinePage::SetUserData(const std::filesystem::path& user_data) {
  account_dir_ = online::OnlineAccountFolder(user_data);
  std::string problem;
  online_available_ = online::ResolveEosClientConfig(user_data, problem).has_value();
  online_problem_ = online_available_ ? std::string() : problem;
  account_ = online::ReadSignedInAccount(account_dir_);
}

std::vector<std::string> OnlinePage::Tick(trg::SettingsStore& settings) {
  online::UserSettings edited;
  edited.enabled = settings.GetBool(kOnlineEnabledSetting, kDefaultOnlineEnabled);
  std::vector<std::string> notices;
  // Infinite Time changes the simulation both players run: it cannot stay on once Online play is.
  if (edited.enabled && settings.GetBool(kInfiniteTimeSetting, kDefaultInfiniteTime)) {
    settings.Set(kInfiniteTimeSetting, "false");
    notices.push_back(Tr(kInfiniteTimeOff));
  }
  TickOnline(edited);
  for (std::string& notice : Online().TakeNotices()) notices.push_back(std::move(notice));
  if (!account_dir_.empty() && ++refresh_ >= 60) {  // the bridge of another running copy may sign in meanwhile
    refresh_ = 0;
    account_ = online::ReadSignedInAccount(account_dir_);
  }
  return notices;
}

void OnlinePage::DrawAccount(trg::Ui& ui) {
  if (!account_) {
    ui.Info(kAccountLabel, Tr(kNotSignedIn));
    return;
  }
  const std::string text = account_->name + "  (ID " + online::ShortAccountId(account_->epic_id) + ")";
  ui.Info(kAccountLabel, text.c_str());
  if (ui.ButtonRow(kSwitchLabel, kSwitchHelp, kSwitchLabel)) {
    const bool ok = online::RequestSignOut(account_dir_);
    account_.reset();
    ui.SetStatus(Tr(ok ? kSwitched : kSignOutFailed), 6.0);
  }
  if (ui.ConfirmRow(kSignOutLabel, nullptr, kSignOutLabel, kSignOutQuestion, kSignOutLabel)) {
    const bool ok = online::RequestSignOut(account_dir_);
    account_.reset();
    ui.SetStatus(Tr(ok ? kSignedOut : kSignOutFailed), 6.0);
  }
}

const char* OnlinePage::AccountStatus() const {
  if (!account_) return Tr("Not connected");
  return account_->name.empty() ? Tr("Connected.") : account_->name.c_str();
}

void OnlinePage::Draw(trg::Ui& ui) {
  ui.Toggle(kOnlineEnabledLabel, kOnlineEnabledHelp, kOnlineEnabledSetting, kDefaultOnlineEnabled, "Off", "On");
  DrawAccount(ui);
  ui.Choice(kNetProfileLabel, kNetProfileHelp, kNetProfileSetting, kDefaultNetProfile,
            {{"competitive", "Competitive"}, {"balanced", "Balanced"}, {"high-latency", "High Latency"}});
  if (ui.settings().Get(kNetProfileSetting, kDefaultNetProfile) == "competitive") {
    ui.Choice(kInputDelayLabel, kInputDelayHelp, kInputDelaySetting, kDefaultInputDelay,
              {{"profile", "Profile (1)"}, {"0", "0"}, {"1", "1"}, {"2", "2"}});
  }
  ui.Choice(kNetRouteLabel, kNetRouteHelp, kNetRouteSetting, kDefaultNetRoute,
            {{"auto", "Auto"}, {"direct", "Direct"}, {"relay", "Relay"}});
  ui.Toggle(kOnlinePingLabel, kOnlinePingHelp, kOnlinePingSetting, kDefaultOnlinePing, "Off", "On");
  ui.EndRows();
}

void OnlinePage::DrawSocial(trg::Ui& ui) {
  if (!online_available_) {
    ui.Info(kUnavailableLabel, Tr(online_problem_.c_str()));
    ui.EndRows();
  }
  ui.Paragraph(kSocialText);
  ui.Paragraph(kAccountHelp);
  ui.Help(kSecretHelp);
}

}  // namespace ssf2t
