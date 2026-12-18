# HD Remix Enhanced v0.51

Public beta for Windows x64, Linux x64 and Android ARM64.

- Windows and Linux open Marquee directly. Pick your own original XBLA game package and Title Update #1 (TU023), then select **Install**. Marquee handles missing dependencies, reports measured progress, and lets you cancel, resume or repair.
- Android graphics presets use Vulkan FIFO. This fixes a menu that could keep playing audio while displaying an old frame on the Motorola Edge 50 Pro. The Custom preset still offers manual presentation settings.
- Android sends game audio to the system in stereo so compatible devices can use their low-latency playback path.
- Online character select keeps the full original roster. Casual players can use the same secret fighters when both enable them and have the required files. Ranked uses the original roster.
- Casual hosts keep their room when an opponent disconnects, so a new opponent can find and join it.
- Windows and Linux can use RecompLauncher Easy Setup. RecompLauncher manages updates for the copy it installs.

| Platform | Initial download | First-time prerequisites |
| --- | ---: | --- |
| Windows x64 | 33.70 MiB ZIP | A compatible Epic Online Services installation is reused. The official installer is 245.42 MiB when needed. Missing build tools may require further downloads. |
| Linux x64 | 44.61 MiB AppImage | Marquee downloads the 360.35 MiB Focal toolchain when no compatible cache is available. |
| Android ARM64 | 41.60 MiB APK | Import your own XBLA and TU023. Setup extracts them on your device. |

Windows requires Windows 10 or 11 and DirectX 12. Linux requires glibc 2.31 or newer, Vulkan, and a filesystem with enough space for the cached toolchain and local build. Android requires Android 11 or newer, ARM64 and Vulkan. The Android version was developed and tested on a Motorola Edge 50 Pro (Snapdragon 7 Gen 3, Adreno 720 and 12 GB RAM). Compatibility on more Android devices needs beta testing.

Use the same installation and data folders when updating. If RecompLauncher manages your copy, update through RecompLauncher. The technical GitHub tag is `v0.51.0`, which the v0.50 updater recognizes. The displayed version is 0.51.

The Android update was checked against the public v0.50 package identity, signing certificate, updater and data paths. A direct on-device upgrade from v0.50 remains untested. For online character selection, use v0.51 on both sides. Optional Ultra fighter resources are supplied by players. The Android build supports Akuma, and the desktop [optional fighters guide](https://github.com/BTr-RJ/HDRemixEnhanced/blob/main/docs/ULTRA-PLAYER-SETUP.md) covers Evil Ryu and Violent Ken. The public RecompLauncher catalog may still offer v0.50 while its desktop file filters are updated.

[Installation guide](https://github.com/BTr-RJ/HDRemixEnhanced/blob/main/docs/INSTALLATION.md) · [Terms for Epic components](https://github.com/BTr-RJ/HDRemixEnhanced/blob/main/docs/EOS-END-USER-TERMS.md) · [Corresponding sources](https://github.com/BTr-RJ/HDRemixEnhanced-Sources/releases/tag/v0.51.0) · [Report a problem](https://github.com/BTr-RJ/HDRemixEnhanced/issues)

netplay-protocol: 1
