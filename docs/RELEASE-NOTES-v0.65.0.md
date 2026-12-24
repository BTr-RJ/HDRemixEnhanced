# HD Remix Enhanced 0.65 — draft

netplay-protocol: 1

**Development build.** Public release is pending clearance for the required character data and validation of a fresh installation on each platform.

- Choose Akuma, Evil Ryu and Violent Ken independently in **Enhanced**. Your previous Ultra setting initializes both preferences. Restart the game after changing your choices.
- Setup and repair check existing local data by size and SHA-256. They keep valid files and preserve a damaged original when repairing it. **About → Diagnostics** shows the active profile and missing resources.
- A preference is saved even if the fighter is unavailable. A new installation with just the base XBLA package and Title Update #1 still lacks the additional Ultra data in this development build.
- Fixed a cross-platform desync when fighter animation and collision data occupied different guest addresses. The game reserves the same table locations before play. All bytes remain covered by rollback checksums.
- Online play continues to use the fighters enabled, available and allowed for both players. Existing mode restrictions still apply.

Thanks to Aidorin0 for reporting issue #3, SauloB for the original project, irregularthanis for the contributions and flefevre59200-cloud for the soundtrack suggestion.
