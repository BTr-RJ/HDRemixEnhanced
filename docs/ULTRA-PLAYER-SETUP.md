# Optional fighters in HD Remix Enhanced 0.65 (development)

Open **Enhanced** to choose Akuma, Evil Ryu and Violent Ken separately. The old combined preference initially applies to both Ultra fighters. Akuma works with the original game and Title Update. **When available** saves a preference for later. **Ready** means all required local packages for that fighter passed validation.

## What the installer does

On startup, setup and repair, Enhanced checks this installation's persistent profile and compatible previous data. It recovers only entries matching the built-in size and SHA-256 table. Moving a Portable installation with its data folder preserves the selection. A valid file is kept. When repairing a damaged file, Enhanced preserves the displaced file with a .previous suffix and refuses to overwrite a previous backup.

If you already have an authorized local copy of the original **v0.4.0 Windows ZIP**, use **About → Diagnostics → Use a local v0.4.0 ZIP**. Android uses the system document picker. Select the whole archive once. Enhanced checks its exact digest, reads only the listed character data and leaves the original untouched. On desktop, automatic recovery also recognizes an original Windows release folder, an extracted Linux release under `squashfs-root` or the intact ZIP in its original name next to the launcher or selected standalone setup inputs. For Linux, this means beside the independent AppImage or extracted AppRun. The installer never runs a previous AppImage.

Start the game again after recovery. Diagnostics shows which files are unavailable. In an eligible online match, both players must have a fighter enabled and available. Rules such as Ranked restrictions still apply.

## What a new install can provide

The XBLA package and TU023 do not contain the Ultra fighters' additional artwork, palettes and action data. These builds do not supply or download those assets. If no compatible local source exists, the Ultra fighters remain unavailable. Repairing the same base game cannot generate them. Do not share your game files or keys.

## Where the game keeps the validated data

| Installation | Active folder |
| --- | --- |
| Windows Portable | `Data/user/assets/characters` beside the launcher |
| Windows Standard | `%LOCALAPPDATA%/BTr-RJ/HDRemixEnhanced/user/assets/characters` |
| Linux Portable | `HDRemixEnhanced.Data/user/assets/characters` beside the AppImage or extracted AppRun |
| Linux Standard | `$XDG_DATA_HOME/btr-rj/hdremixenhanced/user/assets/characters`, normally under `~/.local/share` |
| RecompLauncher | `user/assets/characters` under the managed data root |
| Android | `assets/characters` inside private app files |

The [runtime package table](ultra-fighters.md#generated-runtime-packages) describes required and optional data. The [original v0.4.0 packaging notes](https://github.com/saulob/ssf2t-hd-remix-recompiled/blob/v0.4.0/docs/ultra-fighters.md#L267-L273) describe a different distribution process.
