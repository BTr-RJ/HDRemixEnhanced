<div align="center">

# HD Remix Enhanced

<img src="packaging/icons/app-icon-128.png" width="96" height="96" alt="HD Remix Enhanced">

Native recompilation of **Super Street Fighter II Turbo HD Remix** for Xbox Live Arcade by **BTr-RJ**.

![Platforms](https://img.shields.io/badge/platforms-Windows%20x64%20%7C%20Linux%20x64%20%7C%20Android%20ARM64-ffbe53?style=for-the-badge&labelColor=211525)
![Game revision](https://img.shields.io/badge/game%20revision-TU023-ffbe53?style=for-the-badge&labelColor=211525)

</div>

[Releases](https://github.com/BTr-RJ/HDRemixEnhanced/releases/tag/v0.50) | [Step-by-step installation](docs/INSTALLATION.md) | [RecompLauncher](#recomplauncher-support) | [Report a problem](https://github.com/BTr-RJ/HDRemixEnhanced/issues) | [Project website](https://btr-recomps.com.br/hdremixenhanced/)

![Marquee launcher running on Windows](docs/media/marquee-windows.png)

## Support the project

[![Support BTr-RJ on Ko-fi](docs/media/kofi-support-small.jpg)](https://ko-fi.com/btrrj)

## Install and play

The **0.50 public beta** requires both your own **original XBLA package** and **Title Update #1 (TU023, game version 0.0.2.3)**. Distributable packages contain no original game files.

| Platform | Package | Start |
| --- | --- | --- |
| Windows x64 | Bootstrap ZIP | Extract the ZIP and open **HDRemixEnhanced-bootstrap.exe** |
| Linux x64 | Bootstrap AppImage and matching toolchain archive | Enable the AppImage to run as a program in file properties, then open it |
| Android ARM64 | APK | Open it in Android’s file manager, allow installation from that app when prompted, then open **HD Remix Enhanced** |

Follow the bootstrap prompts on Windows and Linux, or open **Installation** on Android, to select both packages. Install and wait for **Play** to become available. Windows and Linux build locally from your files. Android verifies and prepares them on-device using the ARM64 build. Use **Verify and repair** or the desktop installation repair flow if files are missing or damaged. See [installation and requirements](docs/INSTALLATION.md).

## RecompLauncher Support

[![RecompLauncher SDK](https://img.shields.io/badge/RecompLauncher-SDK%20Support-ffbe53?style=for-the-badge&labelColor=211525)](https://recomplauncher.com/sdk)

The Windows x64 ZIP and Linux x64 AppImage ship with RecompLauncher setup, launch and language settings. When the v0.50 beta is available in RecompLauncher, install it as follows:

1. Open [RecompLauncher](https://recomplauncher.com/) and select **HD Remix Enhanced**. Opt into the beta if prompted.
2. Choose your own original **Xbox Live Arcade package** and **Title Update #1 (TU023)** in Easy Setup. On Linux, keep the matching toolchain archive beside the AppImage for offline setup. With the public release available online, the kit can download and verify the archive.
3. Wait for setup to build from your files, then choose **Play**. The game and Marquee languages can be set independently on the game's settings page.
4. Update managed copies through RecompLauncher. Keep the same installation and data directory to retain saves and settings. Epic sign-in uses the game's persistent login on that device.

See the [desktop integration and verification notes](docs/recomplauncher.md) or use the [standalone installation instructions](docs/INSTALLATION.md).

## Features

- **Marquee launcher** with gamepad, keyboard and mouse support on desktop and touch controls on Android. Select the launcher and game languages independently. The launcher has six languages, with English as the default.
- **Cross-platform multiplayer** uses GGPO-Next rollback netcode and Epic Online Services. The automatic route attempts direct P2P with Relay fallback. Casual, Ranked and Tournament share the online infrastructure. Ranked ELO and leaderboards are shared across platforms.
- **Social and communications** include persistent Epic sign-in, friends, presence, invitations, text chat and EOS RTC voice with push-to-talk, mute and volume. Windows uses the official Epic overlay. Linux and Android use the in-game social interface.
- **Android controls** offer a customizable floating arcade stick, multitouch, size, position, opacity, handedness and gamepad support. Five graphics presets are available. Balanced is the Android default.
- **Game and graphics** include enhanced character selection, CPU palettes, graphics and presentation options, and platform-specific performance improvements while retaining original TU023 simulation timing.
- **Updates** use signed GitHub Releases. Automatic checking can be disabled. Desktop installation supports incremental rebuild, repair and recovery. Android asks for confirmation through the system installer.
## Online play and beta coverage

Open **Online**, sign in with Epic, select a connection profile and enter **Multiplayer**. Use the same supported beta protocol on both sides. Player Match is Casual. Ranked records confirmed outcomes with EOS. Tournament has separate FT2 brackets.

All three platform pairs completed matches in EOS Live with matching checksums. Windows–Linux tested Ranked over Relay, Windows–Android tested Casual over direct P2P, and Linux–Android tested Casual over Relay. Live testing also confirmed external Epic account sign-in, the Windows overlay, and two-way voice between Windows and Android. Epic published the HD Remix Enhanced brand on December 17, 2026.

Ranked relies on player clients to report results and has no independent anti-cheat or server adjudication. Wider testing during beta includes four-player Tournament brackets, Ranked matchmaking across multiple real rooms, physical Steam Deck, more Android phones and additional gamepads. The first Android launch can take several seconds before the title menu is ready. See the [multiplayer guide](docs/MULTIPLAYER.md).

## Screenshots

![TU023 Training on Android with floating arcade controls](docs/media/android-training.png)

## Source and support

- [Build and release process](docs/BUILDING.md)
- [FAQ and troubleshooting](docs/FAQ.md)
- [Project support](https://btr-recomps.com.br/support/)
- [Signed updates and repair](docs/release.md#updates-source-signature-and-channels)
- [Changelog](CHANGELOG.md)
- [Privacy policy](https://btr-recomps.com.br/hdremixenhanced/privacy/)

## Special Thanks

- **SauloB — SSF2T-HDREMIX-RECOMPILED 0.4.0**
  Thank you for the original native recompilation that laid the foundation for this project. [Project on GitHub](https://github.com/saulob/ssf2t-hd-remix-recompiled/)
- **irregularthanis — GGPO-NEXT 1.0**
  Thank you for GGPO-Next and its contribution to rollback netcode and cross-platform online play. [Project on GitHub](https://github.com/irregularthanis/ggpo-next/)

Thanks also to Tony Cannon and GroundStorm Studios, the ReXGlue contributors, TekRantGaming, Epic Online Services, the RecompLauncher team, and the original developers and rights holders. See [Credits and technical revisions](CREDITS.md).
