# Install HD Remix Enhanced

Bring your own original Xbox Live Arcade game package for Title ID `584108A4` and Title Update #1 for the same title (TU023, game version 0.0.2.3). Keep both packages available for repair. Play becomes available after the installer verifies the originals.

Open **HDRemixEnhanced.exe** on Windows or run the AppImage on Linux to start Marquee. In **Installation**, select your XBLA file and TU023 and choose **Install**. Marquee shows the current step, measured download and build progress, and a **Cancel** button. Reopen **Installation** to resume or repair. Choose **Open logs folder** to inspect technical output. Instructions for existing v0.50 copies are below.

| Platform | Requirements |
| --- | --- |
| Windows x64 | Windows 10 or 11, compatible DirectX 12 graphics, space for the local build and internet access for missing tools. The installer can ask for Windows administrator consent to install dependencies. |
| Linux x64 | glibc 2.31 or newer, Vulkan graphics and space for the matching toolchain and local build. |
| Android ARM64 | Android 11 or newer, ARM64 and Vulkan. Tested on the Moto Edge 50 Pro. |

Desktop setup uses more space than the initial download. In the v0.51 test installations, the extracted game files occupied about 367 MiB. The build cache used about 6 GiB on Windows and 3.5 GiB on Linux. These measurements include cached tools and build artifacts. Actual usage depends on the tools already available and the install path.

## Windows

### Standard or Portable

Standard uses `%LOCALAPPDATA%\BTr-RJ\HDRemixEnhanced`. Existing Standard installations stay there. New writable installations default to Portable with portable.flag and Data next to the launcher. Read-only extractions without portable data fall back to Standard. A regular update keeps your existing mode. For the new storage controls, run **HDRemixEnhanced.exe** from the fully extracted v0.62 ZIP. If you access Installation from the game itself, use the extracted launcher to change mode.

One ZIP supports both modes. Extract it and run **HDRemixEnhanced.exe**. Standard keeps your current per-user installation. To use another folder or drive, open **Installation → Installation mode and storage → Choose portable folder**. Pick a writable parent folder. Marquee shows the destination before you confirm.

- Choose **Create and restart** for a new Portable installation. Provide your own Xbox Live Arcade package and Title Update #1 (TU023).
- To migrate, select **Copy installed game, saves and settings**, then **Copy and restart**. The copy is verified before activation. The original remains available. Keep it until you have checked the new installation.
- To move Portable again, close the game, launcher and updater, then move the entire folder, including `portable.flag` and `Data`. Launch **HDRemixEnhanced.exe** at the new location.
- RecompLauncher manages its own data paths and updates. System prerequisites, graphics drivers and Epic services may still write outside the portable folder. You may need to sign in again.

The chosen parent receives a new **HDRemixEnhanced** folder. Use a short local path on a drive with enough free space for the tools, build and game. Avoid protected folders. Windows PowerShell, the SDK and the compiler can impose different path length limits. Use an empty destination. Marquee refuses to merge into an existing folder.

To migrate back from Portable, select **Standard installation** in the same panel. This creates a new Standard root with a Launcher subfolder if the root does not already exist. To switch back to an existing Standard installation, start the original ZIP launcher. The copies are independent. They do not synchronize saves. If copying fails, reopen your original installation. Never delete the original while confirming migration.

### Storage and troubleshooting

**Installation → Installation mode and storage** reports logical file sizes in MiB, free disk space and recoverable installation transcripts. **Clean old logs** removes installation logs older than 30 days and keeps at least the two newest. It leaves crash logs, player files, saves, controls and shader caches alone. Updates keep one verified ZIP for a retry after compilation failure. Expanded tools and generated code can be reused. A move may cause CMake to regenerate paths and rebuild affected objects.

Under the data root, `game` contains imported content, `user` contains preferences, saves and caches, `runtime` contains the local executable, and `build-cache` holds compiler tools and generated files. Standard and Portable use separate roots. Portable uses `Data` next to its launcher. Settings and Epic sign-in remain subject to operating system and account security.

A Windows installation requires x64 MSVC Build Tools, Windows SDK 10.0.26100.0, LLVM 20.1.8, Ninja and CMake. Allow setup to install missing prerequisites. Use **Open logs folder** and inspect `build-cache/last-build.log` for the failing step. Windows 10 has not been independently validated for v0.62. For support, give the exact version from **winver**, free disk space, and relevant error lines. Remove personal details and authentication information before sharing.

In v0.51, Marquee checks for a compatible Epic Online Services installation. When required, it downloads and verifies the signed Epic installer and opens the Windows confirmation for installation. The official overlay opens with **Shift+F3** after sign-in.

For v0.50:

1. Extract the complete Windows bootstrap ZIP to a writable folder.
2. Open **HDRemixEnhanced-bootstrap.exe**. Select your XBLA package, TU023 and an installation folder.
3. Install and allow the Windows prerequisites the setup requests. When the local build finishes, use **Play**. The official Epic overlay uses the Epic Online Services redistributable and opens with **Shift+F3** after sign-in.

## Linux

Starting in 0.63, a fresh installation uses HDRemixEnhanced.Data next to the AppImage or extracted AppRun when writable. Move both together. An existing XDG installation remains Standard. Place standard.flag next to the launcher to select Standard. To migrate, close all processes, copy the data directory to an empty destination, verify every file, create portable.flag inside the portable directory for Portable and test the new location before manually removing the old one. RecompLauncher always uses its managed data directory.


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

The v0.52 technical GitHub tag is `v0.52.0`. Marquee displays 0.52.

## Optional fighters

Enable Akuma in **Enhanced**. Akuma uses the original HD Remix game data. Evil Ryu and Violent Ken use additional files generated from your own game data. The [local setup guide](ULTRA-PLAYER-SETUP.md) lists where to put them on Windows and Linux. You can install, update and play without those files.
