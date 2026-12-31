<div align="center">

**0.70 beta.** GGPO-Next 1.1.0, direct offline Arcade Save States and Android control/audio improvements. [Release notes](docs/RELEASE-NOTES-v0.70.0.md). Edit one song in Marquee, preview a replacement and share a pack. Choose CPU colors for the VS screen and the fight, or enable the classic player color in Classic Arcade. Thanks to [flefevre59200-cloud](https://github.com/saulob/ssf2t-hd-remix-recompiled/issues/27) for suggesting custom music.

# HD Remix Enhanced

<img src="packaging/icons/app-icon-128.png" width="96" height="96" alt="HD Remix Enhanced">

Native recompilation of **Super Street Fighter II Turbo HD Remix** for Xbox Live Arcade by **BTr-RJ**, built on [**SauloB's SSF2T-HDREMIX-RECOMPILED 0.4.0**](https://github.com/saulob/ssf2t-hd-remix-recompiled/releases/tag/v0.4.0). With FULL online features revived using EPIC Online Services.

![Platforms](https://img.shields.io/badge/platforms-Windows%20x64%20%7C%20Linux%20x64%20%7C%20Android%20ARM64-ffbe53?style=for-the-badge&labelColor=211525)
![Game revision](https://img.shields.io/badge/game%20revision-TU023-ffbe53?style=for-the-badge&labelColor=211525)

<a href="https://recomplauncher.com/game/hdremixenhanced"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>

RecompLauncher SDK support for Windows and Linux.

</div>

[Releases](https://github.com/BTr-RJ/HDRemixEnhanced/releases) | [How to play](#how-to-play) | [What changed](#what-changed-in-enhanced) | [RecompLauncher](#recomplauncher-support) | [Report a problem](https://github.com/BTr-RJ/HDRemixEnhanced/issues) | [Project website](https://btr-recomps.com.br/hdremixenhanced/)

**Availability**

**v0.70 Public Beta is available for Windows x64, Linux x64 and Android ARM64.** Get the signed packages from the [official download page](https://btr-recomps.com.br/hdremixenhanced/downloads/), with the terms for their Epic components. [Release notes and checksums](https://github.com/BTr-RJ/HDRemixEnhanced/releases/tag/v0.70.0).

See the [0.70 release notes](docs/RELEASE-NOTES-v0.70.0.md) and [bilingual announcement](docs/ANNOUNCEMENT-v0.70.0.md). For Windows support, use the [local diagnostic exporter](tools/online-build/export-online-evidence.ps1) after closing the game. Select the affected game log from Marquee → About → Open logs folder with the `-GameLog` option and share only the generated `online-*.txt`.

The [v0.63 announcement in English and Portuguese](docs/ANNOUNCEMENT-v0.63.0.md) covers soundtrack packs and spectator fixes. Update everyone in a Casual room for spectator rotation. Pack selection stays local and takes effect at the next game launch.

## Starting and maintaining a desktop installation

Fresh independent installs default to Portable. Standard keeps its existing location. To start the game directly, open **Enhanced → Show this launcher**, choose **Off** and save. Hold Shift on Windows or add `--ssf2t_show_launcher=true` to the Windows executable or Linux AppImage for a single launch. Android starts in Marquee.

**Installation → Build files** estimates how much space is recoverable. Clean generated files and objects after a successful installation. **Include build tools** saves more space. The next repair or update may download tools and compile again. Keep the launcher, game and user data. Under RecompLauncher, use its managed installation and updater.

**0.70 retains Evil Ryu and Violent Ken on all three platforms.** Supply only XBLA and TU023. Enable each fighter in **Enhanced**. Installation and repair validate the bundled resources by SHA-256 automatically. See the [fighter guide](docs/ULTRA-PLAYER-SETUP.md). Online play requires the fighter to be enabled and available for both players. **About → File logging** applies on the next launch. Off disables project file logging. Essential keeps failure and setup reports. Detailed adds session logs.

## Custom Soundtrack

[Change one song or build a pack](docs/SOUNDTRACK.md) · [Trocar uma música ou criar um pack](docs/SOUNDTRACK.pt-BR.md) · [73 music IDs / IDs musicais](docs/SOUNDTRACK-IDS.md)

Open **Audio & Voice → Create pack** or select an existing pack and choose **Edit pack**. Choose a song, **Replace track**, **Preview**, then **Save track**. Restart the game to hear your changes. Original game audio and personal music stay on your device.

No Marquee, abra **Áudio e voz → Trilha sonora personalizada** para importar o ZIP e selecionar seu pack. Para voltar, escolha **Trilha sonora original**. A troca vale na próxima abertura do jogo.

**Example manifests / Modelos sem áudio** · [1](docs/soundtrack-examples/one/soundtrack.toml) · [2](docs/soundtrack-examples/two/soundtrack.toml) · [6](docs/soundtrack-examples/several/soundtrack.toml) · [73](docs/soundtrack-examples/complete/soundtrack.toml)

## How to play

You need your own **original Xbox Live Arcade package** for Super Street Fighter II Turbo HD Remix and **Title Update #1 (TU023, game version 0.0.2.3)**. Select both files when the installer asks for them.

| Platform | Get started |
| --- | --- |
| **Windows x64** | Extract the ZIP and open **HDRemixEnhanced.exe** in a writable folder for [Portable installation](docs/INSTALLATION.md#windows) by default. |
| **Linux x64** | Allow the AppImage to run as a program, then open it. In v0.51, Marquee checks the toolchain cache and downloads the required tools during setup if needed. |
| **Android ARM64** | Install the APK, open **HD Remix Enhanced**, then select **Installation** in Marquee. |

Choose **Play** when setup is complete. Windows and Linux build the game locally from your files. Android verifies and prepares them on the device. See the [step-by-step guide](docs/INSTALLATION.md) for requirements and repair.

### v0.51 downloads and first setup

| Platform | Initial download | Additional download when required |
| --- | ---: | --- |
| Windows x64 | 34.62 MiB | The official Epic Online Services installer is 245.42 MiB. Marquee reuses a compatible installation. A clean system may also need build tools. |
| Linux x64 | 44.74 MiB | Marquee fetches the 360.35 MiB Linux toolchain when its verified cache is missing. |
| Android ARM64 | 41.76 MiB | Import your own XBLA and TU023 files. |

Desktop setup needs additional disk space for the extracted game files, the runtime and its local build cache. See the [v0.51 release notes](docs/RELEASE-NOTES-v0.51.md) and [installation requirements](docs/INSTALLATION.md).

### Android testing

The Android version was developed and tested on a **Motorola Edge 50 Pro** with a **Snapdragon 7 Gen 3**, **12 GB of RAM**, and an **Adreno 720** GPU. The beta needs more testing across Android devices with different chipsets, drivers, and memory configurations. Please include your phone model and Android version when [reporting an issue](https://github.com/BTr-RJ/HDRemixEnhanced/issues).

## RecompLauncher Support

The Windows ZIP and Linux AppImage include the setup, launch, and language settings profiles. Check the Linux version before installing. The catalog may refresh after the GitHub release. Use the official downloads if its version is older.

1. Open [RecompLauncher](https://recomplauncher.com/get), select **HD Remix Enhanced**, and opt into the beta if prompted.
2. In **Easy Setup**, select your original Xbox Live Arcade package and TU023. On Linux, setup checks the local toolchain cache and fetches the required tools automatically when needed.
3. Select **Play** after setup. You can set the Marquee and game languages independently on the game's settings page. Use RecompLauncher to update the copy it manages.

[Official SDK guide](https://recomplauncher.com/sdk) | [Project integration notes](docs/recomplauncher.md)

## What changed in Enhanced

| Area | SauloB's 0.4.0 | HD Remix Enhanced 0.63 |
| --- | --- | --- |
| **Platforms** | Windows x64 and an experimental Linux AppImage. | Adds Android ARM64. Crossplay was tested between every Windows, Linux, and Android pair on EOS Live. |
| **Online play** | Friend-code matches, a public lobby for finding players, rollback, direct UDP, and relay fallback. | Uses GGPO-Next 1.1.0 and EOS for crossplay, with direct P2P, Relay, and automatic fallback. Adds three connection profiles, persistent Epic sign-in, Epic friends and invites, and text and voice chat. Windows uses the official Epic overlay. |
| **Match modes** | Online matches between friends. | Casual lobbies for 2-6 players with match rotation and spectators, Ranked and Tournament. Ranked matches use ELO and ping for matchmaking, with shared ratings and leaderboards across all three platforms. |
| **Game revision** | Base013 and TU023, with Title Update #1 optional. | TU023 is required for local and online play. Enhanced preserves its original simulation timing and includes a Results fix used for Linux crossplay. |
| **Launcher and controls** | TRG launcher with game and graphics settings, keyboard and gamepad support. | Marquee has six launcher languages and a separate game language selector. Android adds a customizable floating arcade stick, multitouch, graphics presets, and a persistent Vulkan cache. |
| **Installation and updates** | PC release packages with a built-in GitHub updater. | Windows and Linux build locally from the player's files. Android installs from an ARM64 APK. The beta uses Ed25519-signed update metadata and includes RecompLauncher integration on Windows and Linux. |

See [SauloB's original release notes](https://github.com/saulob/ssf2t-hd-remix-recompiled/releases/tag/v0.4.0) and the [Enhanced changelog](CHANGELOG.md).

## Online play and beta coverage

Open **Online**, sign in with Epic, select a connection profile and enter **Multiplayer**. Use the same supported beta protocol on both sides. Player Match is Casual. Ranked records confirmed outcomes with EOS. Tournament has separate FT2 brackets.

## Player Match

Open **Multiplayer ? Online Match ? Create Match**. In the original Player Match screen, choose **# Players** (2?6, including the host) and **# Private Slots**. Keep one public place for the host. Set the other places to private for an invitation-only room.

- Use **Custom Match** to search for a public seat. If the public seats are occupied, ask the host for an invitation.
- Two players fight. Up to four other participants can watch and wait. Join during a fight and let the game catch up. Leave through the lobby without stopping the fight.
- After Results, follow the game's built-in rotation. The next two fighters negotiate their optional characters. Spectators do not restrict character selection. Casual results do not affect Ranked ratings.
- Use Friends, Lobby Chat and Lobby Voice in the same room. On Windows, X opens the Epic overlay. On Linux, X opens Friends. Use the on-screen controls on Android.

Update everyone in the room to v0.60 before playing. The original release of v0.54 uses an older match handshake.

All three platform pairs completed matches in EOS Live with matching checksums. Windows–Linux tested Ranked over Relay, Windows–Android tested Casual over direct P2P, and Linux–Android tested Casual over Relay. Live testing also confirmed external Epic account sign-in, the Windows overlay, and two-way voice between Windows and Android. Epic published the HD Remix Enhanced brand on December 17, 2026.

Ranked relies on player clients to report results and has no independent anti-cheat or server adjudication. Wider testing during beta includes four-player Tournament brackets, Ranked matchmaking across multiple real rooms, physical Steam Deck, more Android phones and additional gamepads. The first Android launch can take several seconds before the title menu is ready. See the [multiplayer guide](docs/MULTIPLAYER.md).

## Screenshots

![Marquee launcher running on Windows](docs/media/marquee-windows.png)

![TU023 Training on Android with floating arcade controls](docs/media/android-training.png)

## Source and support

- [Build and release process](docs/BUILDING.md)
- [FAQ and troubleshooting](docs/FAQ.md)
- [Project support](https://btr-recomps.com.br/support/)
- [Signed updates and repair](docs/release.md#updates-source-signature-and-channels)
- [Changelog](CHANGELOG.md)
- [v0.50 announcement in English and Portuguese](docs/ANNOUNCEMENT-v0.50.md)
- [Epic Materials end user terms](docs/EOS-END-USER-TERMS.md)
- [Privacy policy](https://btr-recomps.com.br/hdremixenhanced/privacy/)

## Support the project

[![Support BTr-RJ on Ko-fi](docs/media/kofi-support-small.jpg)](https://ko-fi.com/btrrj)

## Special Thanks

- **SauloB — SSF2T-HDREMIX-RECOMPILED 0.4.0**
  Thank you for the original native recompilation that laid the foundation for this project. [Project on GitHub](https://github.com/saulob/ssf2t-hd-remix-recompiled/)
- **irregularthanis — GGPO-NEXT 1.1.0**
  Thank you for GGPO-Next and its contribution to rollback netcode and cross-platform online play. [Project on GitHub](https://github.com/irregularthanis/ggpo-next/)

Thanks also to Tony Cannon and GroundStorm Studios, the ReXGlue contributors, TekRantGaming, Epic Online Services, the RecompLauncher team, and the original developers and rights holders. See [Credits and technical revisions](CREDITS.md).

### Offline Arcade Save States in 0.70

Ten persistent slots, configurable Quick Save/Quick Load, controller shortcuts and Android touch access. Loads restore the native state directly after local assets initialize; no campaign input replay. Save States are unavailable throughout online activity. Training/local Versus and save portability are not advertised. [Usage and limits](docs/save-states.md). Update all participants for online play: v0.65 and v0.70 simulation builds are incompatible.
