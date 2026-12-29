#pragma once

#include <cstdint>

#include "netplay/lobby_mux.h"
#include <rex/hook.h>

namespace ssf2t {

// Called from the TU023 Multiplayer menu on the guest thread.
bool PollSpectatorEntry(PPCContext& ctx, uint8_t* base, bool enter);

// Supplies a virtual pad for the offline Base013 diagnostic's menu setup.
bool ReadPhase1bMenuPad(const uint8_t* base, int32_t user, uint8_t* state);

// Pumps the Netplay Test connection/ready-barrier traffic for whichever guest is active. Call once per presented
// frame, independent of game state: the fight-step hook only runs during an active fight, but the handshake and
// ready exchange must also progress while still in menus, and a fight's end is only seen here. A no-op when Netplay
// Test is Off.
void PumpNetplayNetwork(PPCContext& ctx, uint8_t* base);

// The running guest's Player Match lobby datagrams, carried on its gameplay socket. False without an active match.
bool SendPlayerMatchLobby(const netplay::LobbyDatagram& datagram);
bool TakePlayerMatchLobby(netplay::LobbyDatagram& out);

// True while the guest closes a completed online fight with the peer connected and in sync.
bool ClosingFinishedOnlineFight();

}  // namespace ssf2t
