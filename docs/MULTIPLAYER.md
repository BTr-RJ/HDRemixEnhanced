# Multiplayer

Use **Online** in Marquee to sign in to Epic and select a route and profile. In TU023 open **Multiplayer**, then Player Match, Ranked Match or Tournament. One player can create a room and the other can discover it or accept an invitation. Windows offers the official Epic overlay (Shift+F3). Linux and Android use the in-game social panel.

In a Windows Casual lobby, press **X (Invite Player)** to open the Epic friends overlay. Select a friend there to invite them to your lobby. The in-game invite picker is available when the overlay is unavailable.

| GGPO-Next profile | Input delay | Rollback window |
| --- | ---: | ---: |
| Competitive | 1 frame, manual 0 available | 8 frames |
| Balanced | 2 frames | 8 frames |
| High Latency | 3 frames | 12 frames |

The host selects the profile and clients confirm the negotiated values. The simulation keeps original TU023 timing. The connection stays on the selected delay during the match.

**Automatic** attempts direct P2P and uses EOS Relay on fallback. Keep your firewall on. If a connection fails or the route is unsuitable, retry with **Relay** selected and report the route and result. Room discovery can show a pre-connection latency estimate. The in-session number uses measured round-trip time.

Ranked orders candidates by rating band and ping. The initial rating is 1,000 with zero counters. Both sides compare match outcomes and the local ledger prevents normal double submissions. Stats are submitted by the player client to EOS. Ranked is trust-based and offers no independent anti-cheat or server adjudication. Casual and Tournament do not change ELO.

Tournament supports FT2 single-elimination brackets for four or eight players. The development pilot exercised invitation and joining with two players, and the automated tests exercised bracket progression. An end-to-end four-player event is still planned.

Use the lobby for text and voice controls. Allow microphone permission to speak on Android. Desktop uses F8 for push-to-talk and F9 for voice controls where available. Use mute and volume to manage voice in the lobby.
