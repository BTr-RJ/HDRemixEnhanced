# Changelog

## 0.4.0-beta.1 candidate

- First coordinated TU023 candidate for Windows x64, Linux x64 and Android ARM64.
- Shared Marquee credits in six launcher languages and new HR app icon.
- Android checks the signed GitHub beta channel and shows version, download progress and release notes.
- Desktop source kits carry the platform EOS bridge. Distribution builds can target a separate EOS Live deployment.
- Desktop includes the TU023 Results correction used by the Linux crossplay checkpoint.
- EOS lobby guests register for P2P requests before joining. The host starts the connection after the guest arrives.
- Android displays the Epic account name in online matches and keeps the session connected when the local profile name differs.
- The Windows kit includes the XAudio2 runtime required for EOS voice. The Linux toolchain excludes development test files and the sample CMake signing bundle.

Network compatibility uses **TU023**, lobby protocol **3**, packet protocol **1** and netplay build **3**.
