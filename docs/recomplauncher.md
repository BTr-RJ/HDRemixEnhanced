# RecompLauncher

[RecompLauncher](https://recomplauncher.com/sdk) installs and updates PC recompilations from their GitHub releases.
This port follows its SDK (manifest `format` 1, checked against
[the schema](https://recomplauncher.com/schema/recomplauncher.json)); nothing below adds features the SDK does not
define.

## The v0.50 package manifests

The repository manifest defines the shared inputs and settings. Each signed v0.50 desktop package includes its own generated manifest, with one installation entry point per platform. RecompLauncher reads the file beside `HDRemixEnhanced-bootstrap.exe` at the top of the Windows ZIP's install folder or at the root of the Linux AppImage. Both packaged profiles pass the [official schema](https://recomplauncher.com/schema/recomplauncher.json).

| Platform | Release asset | Setup and play |
| --- | --- | --- |
| Windows x64 | `HDRemixEnhanced-v0.50-windows-x64.zip` | `HDRemixEnhanced-bootstrap.exe --prepare` and `--play` |
| Linux x64 | `HDRemixEnhanced-v0.50-linux-x64.AppImage` | `AppRun --prepare` and `--play` |

- Easy Setup asks for the player's own Xbox Live Arcade package and TU023. The same package checks apply to standalone installation. On Linux the setup finds the matching `-toolchain.tar.gz` beside the AppImage or downloads it from v0.50 and checks its pinned SHA-256.
- Both modes receive `--install={data}`. Setup writes only the versioned game installation and its build cache under that data root. After checking the game files and succeeding, it writes `{data}/runtime/0.50.0.ready`, which is one of the manifest's completion markers.
- Both desktop launch paths select the built game under the same data root. The manifest lists `{data}/user` for saves and points configuration edits to `{data}/user/settings.toml`. Epic persistent authentication uses the EOS SDK on the current device. The manifest does not export the account's sign-in data.

Exposed as RecompLauncher `settings`: only the two language selectors, Launcher Language and Game Language. The SDK
has no language feature, so they use its generic mechanism: `config` names `{data}/user/settings.toml` (format `toml`)
and each choice `set`s `ssf2t_launcher_language` or `ssf2t_language`. English starts both selectors. The launcher
offers six languages and Game Language offers the five original TU023 languages. The SDK writes a value exactly as given, so each
value carries its TOML quotes (`"\"fr-FR\""`); it edits the file line by line and keeps every other key. The choice
shown is read back from the file, so a language picked in the port's launcher shows there too. See `localization.md`.

Every other option stays in the port's own launcher, which opens first and owns them (display, controls, online, Epic
account); a second editor of the same values would fight it.

On Steam Deck, the Linux AppImage uses SDL for the Gamescope session and its controller. The same RecompLauncher
entry uses `{data}` in Gaming Mode and Desktop Mode. Validation on a Steam Deck device is pending.

Not declared, on purpose:

- `check`. The SDK's copy check (`check.ids`) names Xbox 360 title IDs "from the default.xex in a disc image or
  folder, or from a DLC or Games on Demand package"; it does not cover Xbox Live Arcade packages, so this port leaves
  the check to `ssf2t-setup`. Without it RecompLauncher shows no Verified Copy badge.

## Which manager owns the installation

In v0.51, RecompLauncher starts Marquee directly and provides its persistent directory through
`RECOMPLAUNCHER_DATA`. Setup and play use the same directory, including both language settings.
Windows keeps the preparation helper windowless. Linux checks the Focal cache or downloads the pinned archive during setup.

RecompLauncher starts every game with `RECOMPLAUNCHER=1`, and its SDK asks games never to update themselves then.
With it set, the port's own updater checks nowhere (`ManagedByRecompLauncher()` in `src/update_config.cpp`) and the
About page says that RecompLauncher installs the updates. Without it, the port's signed updater runs as described in
`docs/release.md`.

## Big Picture and catalog verification

The Linux AppImage's `AppRun` works from an unpacked folder and passes the managed environment to the locally built game. Marquee has controller navigation. The current port uses the same launch path in desktop and Big Picture mode. Physical Steam Deck testing and the full managed controller flow remain beta coverage.

The Windows launcher uses the same entry point for setup and play. It starts the built game as a child process. The RecompLauncher client's session tracking and stop behavior still need a check against the public build.

The [HD Remix Enhanced catalog entry](https://recomplauncher.com/game/hdremixenhanced) lists the public v0.50.
The release asset names in v0.51 keep the `-bootstrap` suffix expected by the signed updater. The catalog filters must match both release generations:

| Platform | Catalog asset filter |
| --- | --- |
| Windows x64 | `HDRemixEnhanced-*-windows-x64*.zip` |
| Linux x64 | `HDRemixEnhanced-*-linux-x64*.AppImage` |
| Android ARM64 | `HDRemixEnhanced-*-android-arm64.apk` |

The Linux filter accepts only AppImages. The toolchain archive lives in the corresponding-sources repository and Marquee fetches it when needed. Use the project's standalone downloads and Marquee update flow if the catalog still lists v0.50.
