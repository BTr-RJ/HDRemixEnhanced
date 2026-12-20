# HD Remix Enhanced v0.62

## Windows installation

One ZIP supports both modes. Extract it and run **HDRemixEnhanced.exe**. Standard keeps your current per-user installation. To use another folder or drive, open **Installation → Installation mode and storage → Choose portable folder**. Pick a writable parent folder. Marquee shows the destination before you confirm.

- Choose **Create and restart** for a new Portable installation. Provide your own Xbox Live Arcade package and Title Update #1 (TU023).
- To migrate, select **Copy installed game, saves and settings**, then **Copy and restart**. The copy is verified before activation. The original remains available. Keep it until you have checked the new installation.
- To move Portable again, close the game, launcher and updater, then move the entire folder, including `portable.flag` and `Data`. Launch **HDRemixEnhanced.exe** at the new location.
- RecompLauncher manages its own data paths and updates. System prerequisites, graphics drivers and Epic services may still write outside the portable folder. You may need to sign in again.

## Updates and storage

Marquee continues to verify signed metadata and package hashes. Keep the ZIP's launcher files together. If an old launcher does not show the new installation controls, extract this release's ZIP and open its launcher. Existing Standard data stays in place.

The storage panel shows free space, local files, build tools, reusable caches, temporary update files and logs. Clean old installation logs without deleting saves or useful caches. Successful Windows builds discard redundant tool downloads. Failed builds retain diagnostics in `build-cache/last-build.log`.

Only Linux v0.50 users need to download the new AppImage once. Run it under the same account to keep your game files, saves and settings. Other Linux installations can update through Marquee. Android uses the same application ID and signing certificate with version code 62000.

## Windows 10 report

The v0.61 source kit restored three files required by CMake. The cause of [issue #1](https://github.com/BTr-RJ/HDRemixEnhanced/issues/1) remains unconfirmed. The Windows tests for this release used Windows 11. If installation fails, please include the exact Windows build, failed step and the last relevant lines of the installation log, with personal information and credentials removed.

The multiplayer protocol and gameplay are unchanged. No original game files are included.

[Installation guide](https://github.com/BTr-RJ/HDRemixEnhanced/blob/v0.62.0/docs/INSTALLATION.md) · [Official downloads and Epic terms](https://btr-recomps.com.br/hdremixenhanced/downloads/) · [Corresponding sources](https://github.com/BTr-RJ/HDRemixEnhanced-Sources/releases/tag/v0.62.0) · [Credits](https://github.com/BTr-RJ/HDRemixEnhanced/blob/v0.62.0/CREDITS.md)

