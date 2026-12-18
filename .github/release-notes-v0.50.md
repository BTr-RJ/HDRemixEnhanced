# HD Remix Enhanced v0.50 — Public Beta

netplay-protocol: 1

The first public beta of HD Remix Enhanced brings the TU023 native recompilation to Windows x64, Linux x64 and Android ARM64. Installation requires your own original Xbox Live Arcade game package and Title Update #1 (TU023, game version 0.0.2.3). The downloadable packages contain the port and its tools.

## Downloads and installation

Use of the integrated Epic Materials is subject to the [Epic Materials End User Terms](https://github.com/BTr-RJ/HDRemixEnhanced/blob/main/docs/EOS-END-USER-TERMS.md).

For a first installation on Windows, Linux, or Android, start at the [official v0.50 download page](https://btr-recomps.com.br/hdremixenhanced/downloads/), review the terms, and select the package for your platform.

| Platform | Asset | Start here |
| --- | --- | --- |
| Windows x64 | `HDRemixEnhanced-v0.50-windows-x64.zip` | Extract the ZIP and open **HDRemixEnhanced-bootstrap.exe**. |
| Linux x64 | `HDRemixEnhanced-v0.50-linux-x64.AppImage` and `HDRemixEnhanced-v0.50-linux-x64-toolchain.tar.gz` | Keep both files together. Enable execution for the AppImage in your file manager and open it. |
| Android ARM64 | `HDRemixEnhanced-v0.50-android-arm64.apk` | Open the APK from your Android file manager and confirm installation. |

Follow the bootstrap prompts on Windows and Linux, or open **Installation** on Android, to select both files. The Windows and Linux bootstraps build the game locally. Android verifies and prepares the game files on-device. Users of the earlier private beta should install 0.50 once using the package for their platform. The 0.50 updater uses the new release tag. See the [installation and repair guide](https://github.com/BTr-RJ/HDRemixEnhanced/blob/main/docs/INSTALLATION.md).

Use `SHA256SUMS.txt` and its Ed25519 signature to verify the downloads. The release also includes a signed JSON manifest. All three platforms use TU023, packet protocol 1, lobby protocol 3 and netplay build 3.

## In this beta

- Cross-platform Casual and Ranked use GGPO-Next rollback and Epic Online Services. The automatic route attempts direct P2P and falls back to Relay. Rankings are shared across platforms.
- The Windows build uses the official Epic overlay. Linux and Android use the in-game social panel. Friends, presence, invitations, text chat and EOS RTC voice controls are available.
- Marquee includes six launcher languages, installation and repair, signed update checks and a new HR icon. Android includes customizable floating arcade controls and five graphics presets.
- Tournament includes separate FT2 single-elimination brackets for four or eight players.

## EOS Live validation

Windows–Linux completed a Ranked match over Relay. Windows–Android completed a Casual match over direct P2P. Linux–Android completed a Casual match over Relay. All three pairs finished with matching checksums. Two-way voice between Windows and Android was also confirmed.

## Beta limitations

- Ranked relies on player clients to report results and has no independent anti-cheat or server adjudication.
- A full four-player Tournament and matchmaking across multiple real Ranked rooms are planned for wider beta testing.
- Android can take several seconds to reach the title menu after a cold launch.
- The Moto Edge 50 Pro is the Android test reference. Lower-powered phones, more physical controllers and a physical Steam Deck need further testing. Desktop RecompLauncher metadata is included.

Special thanks to **SauloB — SSF2T-HDREMIX-RECOMPILED 0.4.0** and **irregularthanis — GGPO-NEXT 1.0**. [Credits and project links](https://github.com/BTr-RJ/HDRemixEnhanced/blob/main/CREDITS.md)

[Project website](https://btr-recomps.com.br/hdremixenhanced/) · [Support](https://btr-recomps.com.br/support/) · [Privacy policy](https://btr-recomps.com.br/hdremixenhanced/privacy/)
