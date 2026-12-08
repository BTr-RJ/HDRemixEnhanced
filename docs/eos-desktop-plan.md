# EOS desktop runtime and voice

## Windows Social Overlay

The packaged Windows launcher defaults to Epic account sign-in and starts the game through Epic's `EOSBootstrapper.exe`. On
Windows the game loads the existing EOS bridge as `eos/ssf2t-eos-bridge.dll`. The bridge creates its EOS platform
on its worker in `OnPreSetup`, before ReXGlue creates the Direct3D 12 device. The worker keeps ownership of
Auth, Connect, friends, presence, lobbies, P2P, Ranked, leaderboards and RTC. It ticks the SDK on the same thread.
The game's loopback sockets and menus use the same interface as the standalone bridge.

This follows RedBaron_Recomp's worker, startup barrier, desktop crossplay check and overlay callbacks at reference
commit `6d23aa6`. The HD Remix implementation uses its existing persistent login and its own local product configuration.
The pinned EOS SDK provides the redistributable and bootstrapper. ReXGlue uses its existing input activation callback
to yield controls during EOS exclusive input.

**Shift+F3** toggles the overlay. **F6** opens the native friends screen on Windows and Linux. Its Windows **Epic Social
Overlay** button uses `EOS_UI_ShowFriends`. Accepted overlay invitations and Join actions enter the existing invite
flow. Casual EOS lobbies publish lobby presence for the official actions. F6 reads a separate presence data record
and accepts the previous join info from older clients. Ranked continues to use its own lobby filters.

The Windows package includes the signed Epic installer, bootstrapper and its INI. On the first Epic sign-in for a local
product configuration the online launcher installs the runtime quietly and remembers the product for subsequent launches.
The installer handles the runtime independently of Epic Games Launcher. The `--legacy-bridge` option keeps the external
bridge available for diagnostics. Linux uses the external bridge and F6.

- [Epic Redistributable Installer](https://dev.epicgames.com/docs/epic-online-services/accounts-and-social/crossplay/redistributable-installer?lang=en-US)
- [Epic Social Overlay SDK Integration](https://dev.epicgames.com/docs/epic-online-services/accounts-and-social/social-overlay/sdk-integration?lang=en-US)
- [RedBaron_Recomp platform](https://github.com/BTr-RJ/RedBaron_Recomp/blob/6d23aa6/port/eos/platform.cpp)
- [RedBaron_Recomp social callbacks](https://github.com/BTr-RJ/RedBaron_Recomp/blob/6d23aa6/port/eos/social.cpp)



## Voice

TU023 casual lobbies on Windows and Linux use EOS-hosted RTC rooms. Each player can enable voice from **F9** in the lobby,
choose a microphone and output, set playback volume and mute the other player individually. Hold **F8** to transmit.
Voice starts off in each room. Turning it off leaves the voice room. The microphone starts muted, and a short timeout
stops transmission if the game window loses focus or stops renewing the push-to-talk request.

RTC uses the client policy action `Voice:createLobbyConference`. If the client policy denies the action, the bridge
creates the lobby without voice. The media runs through EOS RTC. The Windows bridge uses the SDK's
`xaudio2_9redist.dll` next to its executable.

- [Epic EOS Voice setup](https://dev.epicgames.com/docs/epic-online-services/multiplayer/voice-and-rtc-interface/voice-interface/using-voice)
