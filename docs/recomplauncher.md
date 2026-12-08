# RecompLauncher

[RecompLauncher](https://recomplauncher.com/sdk) installs and updates PC recompilations from their GitHub releases.
This port follows its SDK (manifest `format` 1, checked against
[the schema](https://recomplauncher.com/schema/recomplauncher.json)); nothing below adds features the SDK does not
define.

## The manifest

`recomplauncher.json` lives at the top of the repository, and `tools/package-release.ps1` copies it to the top of the
Windows release, next to `ssf2t_hd_remix.exe`, and `tools/linux-policy.sh` puts it at the AppDir root of the Linux
AppImage, where the launcher reads it (a copy only in the repository is never read). One manifest serves both: the SDK
runs the first `program` that exists, `ssf2t_hd_remix.exe` in the zip or `AppRun` in the unpacked AppImage. It declares:

- `inputs`: two independent file pickers, **Original Game Package** (`game`) and **Title Update** (`update`).
  A new installation requires both from the player while an authorized source for automatic TU023 acquisition is
  unavailable. A verified TU023 already installed can be reused by `ssf2t-setup`.
- `prepare`: `ssf2t-setup --game={input:game} --title-update={input:update} --install {data}` installs into
  `{data}/game` (RecompLauncher keeps `{data}` through updates and replaces the release files) with the
  same checks as the integrated launcher's Installation page. It prints `progress <0-1> <text>` lines,
  `wrong-input <id> <reason>` when a picked file is not the right package, and `progress 1 Already built` when the
  files are already installed. `done` lists `default.xex`, `flog_x360.fpg` and `default.xexp` under
  `{data}/game`. The SDK checks those paths for presence. The installer checks SHA-256 and the game checks readiness
  at launch. Use the in-game launcher’s Installation page to validate or repair an existing copy. Once an automatic
  TU023 source is authorized and connected to setup, the SDK can omit `--title-update={input:update}` for players
  who skip the update picker.
- `start`: the game with `--game_data_root={data}/game --user_data_root={data}/user`, so the game files, saves,
  settings and the Epic sign-in all live in `{data}`; `saves` lists `{data}/user`.
- `repo`: `BTr-RJ/HDRemixEnhanced`.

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

RecompLauncher starts every game with `RECOMPLAUNCHER=1`, and its SDK asks games never to update themselves then.
With it set, the port's own updater checks nowhere (`ManagedByRecompLauncher()` in `src/update_config.cpp`) and the
About page says that RecompLauncher installs the updates. Without it, the port's signed updater runs as described in
`docs/release.md`.

## Catalog submission (prepared, not sent)

Nothing has been submitted. When the release repository exists and its first release carries `recomplauncher.json`:

1. `recomplauncher.json` already names `BTr-RJ/HDRemixEnhanced`.
2. Release assets one per system, portable (a ZIP, never an installer), named like
   `HDRemixEnhanced-v<version>-windows-x64.zip`. `SHA256SUMS.txt`, `.sig` and `-symbols` files are extras the launcher
   does not take as the game. Test builds are marked pre-release on GitHub.
3. Submit the GitHub repository at https://recomplauncher.com/submit?platform=pc (a free developer account speeds
   the review). A listing also needs art on recomplauncher.com.
4. Each later release carries the manifest itself; nothing else is sent.

The manifest passes the official SDK schema. End-to-end Easy Setup and Steam Deck Big Picture require a separate
run with the desktop RecompLauncher client and the finished platform packages.

The Windows source kit writes its own manifest. Its `prepare` command runs
`HDRemixEnhanced-bootstrap.exe --prepare` with the same two inputs; its `start` command resolves the active local
build using `--play`. The completion marker includes the port version, so an updated kit rebuilds in the existing
`{data}` cache before selecting the new runtime. RecompLauncher remains the update owner.

The Linux source AppImage also uses `AppRun --prepare` and `AppRun --play`. Its build cache, verified game files,
compiled AppImage and settings stay under `{data}`. Supply one installable game asset per platform in a release
that uses these source kits. The Linux `-toolchain.tar.gz` asset is downloaded by the setup kit and checked
against the SHA-256 it carries.
