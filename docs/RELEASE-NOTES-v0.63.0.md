# HD Remix Enhanced v0.63

## Portable Mode by default

New desktop installations in writable folders default to Portable. Existing Standard installations keep their location. Move the entire Windows folder, including `portable.flag` and `Data`. On Linux, move `HDRemixEnhanced.Data` with your AppImage. Keep your old installation until you have verified the new one. Android keeps app-private storage.

## Improved RecompLauncher compatibility

RecompLauncher uses platform-specific startup and setup commands. Its managed user directory includes saves, settings and custom soundtrack packs. Use RecompLauncher for managed updates. Check the version offered before installing on Linux. The catalog may still offer v0.50 while the new AppImage filter is under review.

## Custom Soundtrack and Multiple Soundtrack Packs

In Marquee, open Audio & Voice → Custom Soundtrack. Import a ZIP containing soundtrack.toml and your own OGG Vorbis, MP3 or WAV recordings. Choose a pack, then launch the game. Choose Original Soundtrack to revert. Custom music is off by default. Your choice stays on your device.

Switch between installed packs without moving files. Your selection takes effect the next time you launch the game. Missing tracks and decoding failures fall back to the original music.

## Casual spectators

Spectators now keep confirmed fighter choices through the versus screen. On rotation, the next match restores the previous selection and stage resources before checking the full initial state. Update all participants to v0.63 for spectator rotation. Fighter inputs, GGPO-Next and voice chat are unchanged.

## Reduced development and installation storage

Portable keeps game data together. Music streams directly from the selected pack without a permanent WAV cache. Development builds reuse compatible tools and can discard verified staging files.

Thanks to flefevre59200-cloud for [suggesting custom music](https://github.com/saulob/ssf2t-hd-remix-recompiled/issues/27), and to SauloB and irregularthanis for their contributions. No original game files or commercial recordings are included.

[Pack guide and template](https://github.com/BTr-RJ/HDRemixEnhanced/blob/v0.63.0/docs/SOUNDTRACK.md) · [Installation](https://github.com/BTr-RJ/HDRemixEnhanced/blob/v0.63.0/docs/INSTALLATION.md)

The Windows tests used Windows 11. The cause of [issue #1](https://github.com/BTr-RJ/HDRemixEnhanced/issues/1) remains unconfirmed.

[Corresponding sources and relink materials](https://github.com/BTr-RJ/HDRemixEnhanced-Sources/releases/tag/v0.63.0) · [English and Portuguese announcement](https://github.com/BTr-RJ/HDRemixEnhanced/blob/v0.63.0/docs/ANNOUNCEMENT-v0.63.0.md)

netplay-protocol: 1
