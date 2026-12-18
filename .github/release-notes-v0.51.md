# HD Remix Enhanced v0.51 — development release notes

- Open Marquee before the game is installed on Windows and Linux. Use **Installation** to select your original Xbox Live Arcade package and TU023, prepare the runtime, or repair an existing setup.
- Reduced the desktop source kits by packaging the Release libraries. The smaller Linux toolchain keeps Clang, lld, the required GCC headers and runtime libraries, and the Focal glibc 2.31 environment.
- Android adds Skip intro, Frame counter, CPU opponent colors, Enable Akuma and Akuma bug fixes to Marquee, along with Letterbox, Stretch and Fight Area controls. The launcher now decodes its header artwork off the UI thread.
- Network protocol remains 1. Player data and the existing platform and input requirements carry over from v0.50.

Bring your own original XBLA and TU023 files. See the [installation guide](../docs/INSTALLATION.md), [RecompLauncher documentation](../docs/recomplauncher.md), and [corresponding sources repository](https://github.com/BTr-RJ/HDRemixEnhanced-Sources).

`netplay-protocol: 1`
