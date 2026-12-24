# HD Remix Enhanced 0.65

netplay-protocol: 1

Evil Ryu and Violent Ken now ship with the Windows x64 ZIP, Linux x64 AppImage and Android ARM64 APK. A fresh installation only asks for your original XBLA package and TU023. No extra character download, import or previous installation is required.

- In **Enhanced**, choose **Enable Akuma**, **Enable Evil Ryu** and **Enable Violent Ken** independently. Restart the game after changing your choices. Existing combined Ultra preferences migrate to the two individual choices.
- The complete character resource set is checked by SHA-256 during packaging and installation. Setup and startup restore missing or damaged files automatically. Valid files and player data are preserved.
- Fixed a Windows/Linux desync caused by different guest addresses for animation and collision tables. Deterministic table allocation preserves full rollback checksum verification. The approved sessions covered 6,739 frames and 223 matching checksums with zero divergences.
- Online matches use the fighters enabled, available and allowed for both players. Update all participants to 0.65 when using the extra fighters. GGPO-Next 1.0, PR #67 and existing compatibility checks are unchanged.
- English remains the default, with the existing launcher translations. Portable remains the default for new independent desktop installs. Existing Standard and managed installations keep their locations.
- Previous soundtrack, palette, VS screen, Skip Launcher, file logging, cleanup and updater features are retained. Linux retains the glibc 2.31 baseline. Android uses versionCode 65000 and the existing signing certificate.

XBLA and TU023 are not included. Download checksums and signatures accompany the release.

Thanks to Aidorin0 for reporting issue #3, SauloB for the original project, irregularthanis for the contributions and flefevre59200-cloud for the soundtrack suggestion.
