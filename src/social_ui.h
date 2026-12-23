#pragma once

#include <cstdint>
#include <functional>

namespace rex::ui {
class ImGuiDrawer;
class Window;
}  // namespace rex::ui

namespace ssf2t {

// The Epic social screens inside the game, over the bridge's social mailbox (online/social_client.h): the Friends list (F6),
// the Invite Player picker the game's own button opens, and the prompt for a friend's invitation. `post` runs work on the
// UI thread. Does nothing without the EOS bridge.
void CreateSocialUi(rex::ui::ImGuiDrawer* drawer, rex::ui::Window* window, std::function<void(std::function<void()>)> post);
void DetachSocialUi();
void SetSocialLobbyVisible(bool visible);
#if defined(_WIN32)
bool SocialLobbyIsVisible();
uint16_t SocialMenuPadButtons();
#endif
void SetTournamentMenuActive(bool active);
bool TakeTournamentMenuAction(int action);
void SetSocialMatchPlaying(bool playing);
void SetSocialSpectating(bool playing);

}  // namespace ssf2t
