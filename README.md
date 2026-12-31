# HD Remix Enhanced for Android

**0.70 beta.** GGPO-Next 1.1.0, direct offline Arcade Save States and Android control/audio improvements. [Release notes](docs/RELEASE-NOTES-v0.70.0.md). Edit one song in Marquee, preview a replacement and share a pack. Choose CPU colors for the VS screen and the fight, or enable the classic player color in Classic Arcade. [Custom Soundtrack guide in English](docs/SOUNDTRACK.md) · [Tutorial em português brasileiro](docs/SOUNDTRACK.pt-BR.md) · [73 music IDs / IDs musicais](docs/SOUNDTRACK-IDS.md)

Thanks to [flefevre59200-cloud](https://github.com/saulob/ssf2t-hd-remix-recompiled/issues/27) for suggesting custom music.

**0.70 retains Evil Ryu and Violent Ken.** Supply only XBLA and TU023. Enable each fighter in **Enhanced**. The APK installs and repairs the included resources automatically with SHA-256 verification. [Fighter guide](docs/ULTRA-PLAYER-SETUP.md).

This branch contains the Android ARM64 source and packaging tools for HD Remix Enhanced by BTr-RJ.
Read the [project README](https://github.com/BTr-RJ/HDRemixEnhanced/blob/main/README.md),
[installation guide](https://github.com/BTr-RJ/HDRemixEnhanced/blob/main/docs/INSTALLATION.md)
and [build guide](https://github.com/BTr-RJ/HDRemixEnhanced/blob/main/docs/BUILDING.md).

## Android testing

The Android version was developed and tested on a **Motorola Edge 50 Pro** with a **Snapdragon 7 Gen 3**, **12 GB of RAM**, and an **Adreno 720** GPU. The beta needs more testing across Android devices with different chipsets, drivers, and memory configurations. Please include your phone model and Android version when [reporting an issue](https://github.com/BTr-RJ/HDRemixEnhanced/issues).

## Special Thanks

- **SauloB ? SSF2T-HDREMIX-RECOMPILED 0.4.0**. Thank you for the original native recompilation that laid the foundation for this project. [Project on GitHub](https://github.com/saulob/ssf2t-hd-remix-recompiled/)
- **irregularthanis ? GGPO-NEXT 1.1.0**. Thank you for GGPO-Next and its contribution to rollback netcode and cross-platform online play. [Project on GitHub](https://github.com/irregularthanis/ggpo-next/)

Players supply compatible original XBLA and TU023 packages. See [Credits](CREDITS.md) for the technical component revisions and notices.

## Player Match

Open **Multiplayer ? Online Match ? Create Match**. In the original Player Match screen, choose **# Players** (2?6, including the host) and **# Private Slots**. Keep one public place for the host. Set the other places to private for an invitation-only room.

- Use **Custom Match** to search for a public seat. If the public seats are occupied, ask the host for an invitation.
- Two players fight. Up to four other participants can watch and wait. Join during a fight and let the game catch up. Leave through the lobby without stopping the fight.
- After Results, follow the game's built-in rotation. The next two fighters negotiate their optional characters. Spectators do not restrict character selection. Casual results do not affect Ranked ratings.
- Use Friends, Lobby Chat and Lobby Voice in the same room. On Windows, X opens the Epic overlay. On Linux, X opens Friends. Use the on-screen controls on Android.

Update everyone in the room to v0.60 before playing. The original release of v0.54 uses an older match handshake.

### Offline Arcade Save States in 0.70

Ten persistent slots, configurable Quick Save/Quick Load, controller shortcuts and Android touch access. Loads restore the native state directly after local assets initialize; no campaign input replay. Save States are unavailable throughout online activity. Training/local Versus and save portability are not advertised. [Usage and limits](docs/save-states.md). Update all participants for online play: v0.65 and v0.70 simulation builds are incompatible.
