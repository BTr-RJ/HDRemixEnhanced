# Install HD Remix Enhanced

Bring your own original Xbox Live Arcade game package for Title ID `584108A4` and Title Update #1 for the same title (TU023, game version 0.0.2.3). Keep both packages available for repair. Play becomes available after the installer verifies the originals.

The public v0.50 release uses the bootstrap described below. Open **HDRemixEnhanced.exe** on Windows or run the AppImage on Linux to start Marquee in v0.51. In **Installation**, select your XBLA file and TU023 and choose **Install**. Marquee shows the current step, measured download and build progress, and a **Cancel** button. Reopen **Installation** to resume or repair. Choose **Open logs folder** to inspect technical output.

| Platform | Requirements |
| --- | --- |
| Windows x64 | Windows 10 or 11, compatible DirectX 12 graphics, space for the local build and internet access for missing tools. The installer can ask for Windows administrator consent to install dependencies. |
| Linux x64 | glibc 2.31 or newer, Vulkan graphics and space for the matching toolchain and local build. |
| Android ARM64 | Android 11 or newer, ARM64 and Vulkan. Tested on the Moto Edge 50 Pro. |

Desktop setup uses more space than the initial download. In the v0.51 test installations, the extracted game files occupied about 367 MiB. The build cache used about 6 GiB on Windows and 3.5 GiB on Linux. These measurements include cached tools and build artifacts. Actual usage depends on the tools already available and the install path.

## Windows

In v0.51, Marquee checks for a compatible Epic Online Services installation. When required, it downloads and verifies the signed Epic installer and opens the Windows confirmation for installation. The official overlay opens with **Shift+F3** after sign-in.

For v0.50:

1. Extract the complete Windows bootstrap ZIP to a writable folder.
2. Open **HDRemixEnhanced-bootstrap.exe**. Select your XBLA package, TU023 and an installation folder.
3. Install and allow the Windows prerequisites the setup requests. When the local build finishes, use **Play**. The official Epic overlay uses the Epic Online Services redistributable and opens with **Shift+F3** after sign-in.

## Linux

In v0.51, start with the AppImage. Marquee verifies and reuses the cached Focal toolchain or downloads the required archive during setup. The cache is shared with later installs and repairs in the same data directory.

For v0.50:

1. Keep the matching toolchain archive next to the AppImage for a local package set. Enable execution for the AppImage in your file manager.
2. Open the AppImage, select the two packages and a writable installation folder, then install. Open the built game from the bootstrap.
3. Use the same installation folder for updates and repairs. See the [Linux guide](linux.md) for system-specific details.

## Android

1. Open the APK in your Android file manager and confirm installation. Android may require you to allow installation from the file manager.
2. Open **Installation**. Pick the original package and TU023 using the system file picker.
3. Select **Install game files**. After verification, press **Play**. Use **Verify and repair** to reuse your selected files.
4. In **Controls**, set the floating stick layout, position, size, opacity and handedness. A connected gamepad can hide the touch overlay. Start with the Balanced graphics preset.

## Update and repair

Close the game before applying an update. Use **Updates** to check the release, see its notes and install it. Android asks for permission if needed and always presents the system install confirmation. Accept only an update for the same app and keep the same installation folder or Android app to retain settings, saves and Epic sign-in. Use **Installation** for missing original game files. When RecompLauncher manages a desktop copy, use its update flow.

The v0.51 technical GitHub tag is `v0.51.0`. Marquee displays 0.51.

## Optional fighters

Enable Akuma in **Enhanced**. Akuma uses the original HD Remix game data. Evil Ryu and Violent Ken use additional files generated from your own game data. The [local setup guide](ULTRA-PLAYER-SETUP.md) lists where to put them on Windows and Linux. You can install, update and play v0.51 without those files.
