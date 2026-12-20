# HD Remix Enhanced v0.60 — Public Beta

## Player Match

Open **Multiplayer ? Online Match ? Create Match**. In the original Player Match screen, choose **# Players** (2?6, including the host) and **# Private Slots**. Keep one public place for the host. Set the other places to private for an invitation-only room.

- Use **Custom Match** to search for a public seat. If the public seats are occupied, ask the host for an invitation.
- Two players fight. Up to four other participants can watch and wait. Join during a fight and let the game catch up. Leave through the lobby without stopping the fight.
- After Results, follow the game's built-in rotation. The next two fighters negotiate their optional characters. Spectators do not restrict character selection. Casual results do not affect Ranked ratings.
- Use Friends, Lobby Chat and Lobby Voice in the same room. On Windows, X opens the Epic overlay. On Linux, X opens Friends. Use the on-screen controls on Android.

Update everyone in the room to v0.60 before playing. The original release of v0.54 uses an older match handshake.

## Online fixes

- Fixed a race when an invited spectator joined a running lobby. The room socket now listens before EOS announces the new member.
- Close Achievements with B or Escape on desktop or Back on Android.

- Fixed an early desynchronization when a player rejoins an Android-hosted match. Both players now start from the same character-select seed and a fresh afterimage history.
- Fixed a crash in character selection when an alternate portrait is unavailable.
- When the online roster excludes Akuma, pressing Up on E. Honda wraps to Fei Long in the same column.
- For online play, both players need v0.60.
- Casual and Tournament matches use the optional roster that both players enable and support. Ranked keeps its standard roster.
- Failed match starts and lost synchronization now close the failed connection and show a message so players can join another match.
- The original Classic Akuma and Network Smoothing controls were removed. Optional fighters remain in Marquee and connection profiles still control input delay and rollback.
- The original menu rows were compacted after removing the unused controls.
- Desktop Friends and Lobby Voice share the same spot just below center. Opening either panel closes the other. Use F6 for Friends, F9 or Y for Lobby Voice, and Esc, Backspace or the controller's B button to close a panel.
- The desktop FPS and ping readouts are slightly larger.
- In the lobby, X opens Friends on Linux and the official Epic overlay on Windows. Desktop panels support SDL-mapped controllers, including non-XInput gamepads.
- In the Windows Epic Social Overlay, navigate with the directional pad or left stick, select with A, and close with B.
- A separate press of B in the Windows game lobby opens the normal leave confirmation. The directional pad and A work in this dialog and the menus after leaving.
- On Linux and Android, Friends lets you invite existing Epic friends to a match. Add new Epic friends in the Epic Games Mobile App or in the Epic Games Launcher on Windows.
- Open Multiplayer → Tournament to start a tournament. The Friends panel hides its tournament shortcut while a regular lobby is open.
- The Linux EOS bridge leaves its lobby when the game process is terminated.

## Downloads

- Windows x64 ZIP
- Linux x64 AppImage, compatible with glibc 2.31
- Android ARM64 APK (version code 60000)

Use your own XBLA files and TU023 when prompted by Marquee. This release uses the existing signed updater.

[Official downloads and Epic Materials End User Terms](https://btr-recomps.com.br/hdremixenhanced/downloads/) · [Corresponding sources](https://github.com/BTr-RJ/HDRemixEnhanced-Sources/releases/tag/v0.60.0)

netplay-protocol: 1
