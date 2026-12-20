# HD Remix Enhanced v0.61

This release fixes a local compilation failure in the Windows and Linux updater. The source kits now include the three test files that CMake requires to generate the build. A moved installation can refresh an incompatible CMake configuration automatically.

## Updating

- On Windows and Linux, open Marquee, choose Updates and restart when the update is ready. If your previous attempt failed during compilation, start the update again. Keep your existing game and data folders.
- The original Linux v0.50 launcher cannot install an update. For that version only, open the new AppImage once with the same Linux account. It can use your existing files. Wait for preparation to finish and select Restart to update.
- Android uses the signed ARM64 APK, version code 61000. Android may ask you to confirm installation.

For a failed desktop build, look for `build-cache/last-build.log` on Windows or `build-cache/linux/last-build.log` on Linux in your installation data directory.

This release keeps the existing multiplayer protocol. The Windows x64 and Linux x64 packages require your own game and Title Update #1. Linux supports glibc 2.31.

[Official downloads and Epic Materials End User Terms](https://btr-recomps.com.br/hdremixenhanced/downloads/) · [Corresponding sources](https://github.com/BTr-RJ/HDRemixEnhanced-Sources/releases/tag/v0.61.0)

netplay-protocol: 1
