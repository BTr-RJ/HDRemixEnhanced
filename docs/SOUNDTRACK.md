# Soundtrack packs • development preview for 0.63

Thanks to [flefevre59200-cloud for the suggestion in issue #27](https://github.com/saulob/ssf2t-hd-remix-recompiled/issues/27).

## Create a pack

Copy [the empty template](soundtrack-template/soundtrack.toml) into its own folder. Add audio you created or have permission to distribute. Keep all files next to the manifest. To share a pack, ZIP the **files** at the root of the archive. Leave out the surrounding directory. Only the manifest and referenced audio belong in the ZIP. Never distribute game files or commercial recordings without authorization.

Use UTF-8 TOML. The required fields are integer `schema_version = 1`, unique `id`, display `name` and at least one track table. Keep the ID stable across updates. Use 1–64 lowercase ASCII letters, digits, underscores or hyphens for the ID and audio stems. Avoid the reserved ID `-` and Windows device names such as `con`, `nul`, `aux`, `prn`, `com1` and `lpt1`. Use lowercase .ogg (Vorbis), .mp3 or .wav extensions and mono or stereo audio at 8–96 kHz. Metadata strings are single-line, up to 256 UTF-8 bytes. Optional metadata fields are author, version, description and license. A file may serve several events.

The music table has slots `bgm_00` through `bgm_72` in decimal. Numbers refer to the normalized music slot in the game. These reference points have been identified so far.

| Slot | Evidence |
| --- | --- |
| bgm_02 | Japan training stage, Ryu vs Ken on TU023 |
| bgm_52 | Character selection on TU023 |
| bgm_53 | Transition into training on TU023 |
| bgm_72 | Title screen, measured on TU023 with Skip intro |
| bgm_33 | Ken ending carrier, guest constant 0x21 |
| bgm_35 | Ryu ending carrier, guest constant 0x23 |

Other slots may be unused or shared. Test the target situation before publishing a mapping. Until the event list has been verified, do not assume that the slot corresponds to a specific stage.

Each track requires `file`. Optional `volume` scales the game music level and the pack slider from 0.0 to 1.0. Without loop fields the track repeats from the beginning. Set both `loop_start_ms` and `loop_end_ms` to play an introduction once, then repeat a section. The end must follow the start, fit the recording and be at most 3600000. Missing or rejected tracks use the game's own music. If the decoder fails after starting, the player clears the custom stream and restores the original music volume on the next game frame. A later music event cancels a pending restore.

## Install and select

In Marquee open **Audio & Voice → Custom Soundtrack**. Use **Import Soundtrack Pack** and select the ZIP. Android uses the system document picker and imports to private storage. Android keeps read permission for a successfully imported ZIP when its provider supports it. The temporary ZIP is discarded. An import also works with a one-time read grant. The game leaves your source archive alone. The limit is 64 KiB for the manifest, 128 MiB per track and 512 MiB per pack including the manifest in a ZIP. Allow extra temporary space for import and updates. The replacement prompt applies to packs installed by the importer. Back up any changes you want to keep.

On Windows and Linux you can instead place a folder in **Open Soundtrack Packs Folder**, then press **Refresh Soundtrack Packs**. Packs live under `user/custom_music/packs` in the selected desktop installation, including `recompdata/user` in RecompLauncher. The selection in `custom_music/selection.txt` contains an enable switch, gain and ID. Move the entire portable folder to preserve your library. Avoid duplicate IDs. To update a manually installed pack, close the game, check your replacement, and move the old folder outside packs before adding the new folder.

Custom music is off initially. Choose a pack and enable **Custom Music** before starting the game. Choose **Original Soundtrack** to go back. A selection takes effect at the next game launch. Your recordings and choices are local.
