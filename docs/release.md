# Release

## Signed updater validation before publishing

Run these checks from the desktop tree before staging any public assets. Use the trusted signing public key held outside the candidate directory.

    python tools/release/test_update_matrix.py
    python tools/release/check_update_matrix.py <release-lab> --public-key <trusted-key.pub>

The publishing script must stop on either failure. The release lab holds the signed packages in `candidata`, a release-list fixture in `feed.json`, and a local index of original assets in `originais.json`. The check compares historical packages to the public GitHub inventory. Keep the same signed package hashes throughout a run. Regenerate the evidence when an affected package changes.

1. Validate the staged ZIP and extracted AppImage with `check_runtime_kit.py`. On Linux run `check_linux_scripts.py` on the final extracted image, build in Focal and check required GLIBC symbol versions with readelf for the launcher, setup, EOS bridge and game.
2. Start each historical launcher in an isolated profile with the signed test feed. Exercise every public variant when changing the updater, installer, dependencies or packaging. Reuse compatible compilers and generated files. Test an invalid signature on Windows and a damaged package on Linux, verify preservation, then retry with valid bytes. Keep old runtimes and user data isolated from real installations.
3. Collect the update and restart logs, before and after hashes of the runtime and user files, and screenshots of update readiness, the restarted launcher and the running game. Keep the Windows records in `evidencias-windows/matriz/<version>` and Linux records in `evidencias-linux/<version>`. The Linux collector also produces `matrix.json` and the extracted RecompLauncher manifest. Review the game screens. An offer, a download or a single process startup cannot establish a successful migration.
4. For Android, use the original APK selectors and native verifier with the signed feed. Check the app identity, signing certificate and increasing version code. Store the output in `android-feed.log`. This check covers selection and integrity. Changes to the Android installer additionally need a device installation.
5. Keep unsupported source versions explicit in the matrix. A separate recovery with a newer launcher does not qualify as a direct migration. Verify downloads, signatures and both launcher manifests again against the public feed after release.

The project version is the `project(ssf2t_hd_remix VERSION x.y.z)` line in `CMakeLists.txt`. The executable's version resource, the launcher's About page, `tools\package-release.ps1` and the artifact names all read it.

## Windows package

    pwsh -NoProfile -ExecutionPolicy Bypass -File tools\package-release.ps1            # Release build, then package
    pwsh -NoProfile -ExecutionPolicy Bypass -File tools\package-release.ps1 -Clean     # clean Release build first
    pwsh -NoProfile -ExecutionPolicy Bypass -File tools\package-release.ps1 -VerifyOnly dist\<name>.zip

It builds `build-release\` (Release), requires `tools\rexglue` to hold the Release `rexruntime.dll` and `rexgpu-xenos.dll` built from `patches\rexglue-sdk` (`rexruntime-patch.txt` fingerprint; stock or stale files are refused), stages the allowlisted files into `dist\HDRemixEnhanced-v<version>-windows-x64\`, runs `tools\check-release-folder.ps1` on it, writes the ZIP and `.sha256` next to it, then extracts the ZIP and checks it again.

The ZIP holds one folder, `HDRemixEnhanced-v<version>-windows-x64`, with `ssf2t_hd_remix.exe`, `rexruntime.dll`, `rexgpu-xenos.dll`, `ssf2t_hd_remix.toml`, `README.txt`, `LICENSE`, `licenses\ReXGlue-LICENSE.txt`, `licenses\THIRD-PARTY-LICENSES.txt`, the launcher art and the 16 character packages in `assets\characters`. Nothing else: no game files, `default.xex` or `default.xexp` in any casing or any other `*.xex` or `*.xexp`, `user_data`, logs, dumps, symbols, RenderDoc or Vulkan layers, developer paths or `DEBUG_SAULO` text.

The character packages of Evil Ryu and Violent Ken come from `assets\characters`, a local folder git ignores, and must match `src\character\character_packages.h`. `package-release.ps1` refuses to start without all of them; the scanner refuses a missing, stale or unknown package. See [ultra-fighters.md](ultra-fighters.md#package-lifecycle).

`trg-updater.exe` in the ZIP is not the CMake build: `tools\build-updater.ps1` compiles the same `src\updater` sources with MSYS2 CLANG64 (`C:\msys64`, package `mingw-w64-clang-x86_64-toolchain`), with the toolchain and flags of the Dragon's Crown Pro PC update helper: static libc++, only Windows system DLLs and the Windows UCRT. Its debug information goes to `dist\HDRemixEnhanced-v<version>-windows-x64-symbols\trg-updater.debug`, outside the ZIP; the executable keeps a `.gnu_debuglink` to it. `tools\test.ps1 -Config Release -BuildDir build-release` runs the helper tests against it as well.

`tools\test-release-check.ps1` (part of `tools\test.ps1`) runs the scanner against staged folders that each add one forbidden item.

## Release notes

`.github\release-notes-v<version>.md`. The checksum is filled from the generated ZIP.

## Linux AppImage (experimental)

    tools/package-linux.sh            # on Ubuntu 20.04 or WSL; incremental Release build, then package
    tools/package-linux.sh --verify-only dist/HDRemixEnhanced-v<version>-linux-x64.AppImage

It builds the patched ReXGlue Linux runtime when the patches changed, builds the `linux-amd64-release` preset, stages an allow-listed AppDir, checks RPATH, unresolved libraries, the glibc 2.31 baseline, local paths, forbidden files and the character packages in `usr/bin/assets/characters`, builds the AppImage with the pinned runtime (`patches/appimage-runtime`), extracts it again and checks it, and writes `dist/HDRemixEnhanced-v<version>-linux-x64.AppImage` and `.sha256`. The program's debug information goes to `dist/HDRemixEnhanced-v<version>-linux-x64-symbols/`, outside the AppImage. See [linux.md](linux.md).

`tools\stamp-release-hashes.ps1` fills the Checksums table of the release notes with both artifacts' hashes.

## Updates: source, signature and channels

A build checks for updates only when it is configured with a release source; without one it checks nowhere, so it
never installs another project's releases:

    cmake ... -DSSF2T_RELEASE_REPOSITORY=<owner>/<name> -DSSF2T_UPDATE_PUBLIC_KEY=<64 hex> -DSSF2T_UPDATE_CHANNEL=stable

`SSF2T_UPDATE_CHANNEL` is `stable` (stable releases only), `beta` (also `-beta` and `-rc` pre-releases) or `dev` (any
pre-release). Drafts are never installed.

Every release carries `SHA256SUMS.txt`, the SHA-256 of each of its files, and `SHA256SUMS.txt.sig`, the Ed25519
signature of that file. The updater downloads nothing it cannot check against a manifest signed with the key the build
carries. The signing tool uses the standard library only:

    python tools/release/sign_release.py keygen <private key file>    # once; keep the private key OUTSIDE the repository
    python tools/release/sign_release.py sums dist/<release folder>   # writes SHA256SUMS.txt
    python tools/release/sign_release.py sign <private key file> dist/<release folder>/SHA256SUMS.txt
    python tools/release/sign_release.py verify <public key> dist/<release folder>/SHA256SUMS.txt

A release whose text states `netplay-protocol: N` with another N than the installed build's packet protocol
(`src/netplay/packet.h`) is shown with a warning that players meet online only on the same version.

## Installing an update safely

- The launcher checks when it opens (Automatic updates, on by default, About page) and downloads what it finds; the
  files are replaced only after **Restart to update**, by `trg-updater.exe` once the launcher has exited.
- One update per installation at a time: a lock in the temporary folder names the process that holds it. A running
  game holds it too, so no update replaces the files of a match in progress.
- Before the first file is replaced, the helper writes `.trg-update-journal` in the installation. If it is still there
  at the next start (power loss, a killed helper), the game hands over to the helper, which restores the previous files
  from the backup the journal names and starts the game again.
- Saves, settings, the Epic sign-in, the game files and logs are protected paths: no update, journal or repair touches them.

## Integrity and repair

`tools/package-release.ps1` writes `install-manifest.sha256`, every packaged file with its SHA-256, and
`tools/check-release-folder.ps1` checks that it lists every file once with the right hash. **Check installation** on
the About page compares the installation with it; **Repair installation** downloads the same version's signed release
again and installs it the same way as an update. Installations with a configured updater can start repair directly
from About, including an AppImage without a per-file manifest. **Retry** after a repair lookup failure checks the same
installed version again.

## Game files

HD Remix Enhanced requires Title Update #1 (0.0.2.3) for offline and online play. In **Installation**, choose the
**Original Game Package** and your **Title Update** to set up a new copy. An installed and valid TU023 is reused.
Use **Validate installation** to check the essential game files by SHA-256 or **Install or repair** to repair them
using your own packages. The shared `ssf2t-setup` step accepts the same files from RecompLauncher. Game-file repair
uses player inputs. Port-file repair uses the signed release.

Public distribution remains gated by [licensing-eos.md](licensing-eos.md#title-update-1-tu023). The ZIP and
AppImage built by these scripts are for local validation while the necessary permissions are pending. The RedBaron
reference flow extracts the player's package first and builds locally from the validated inputs. On Windows,
`tools/online-build/package-bootstrap.ps1` assembles a source kit for the same flow. Run
`HDRemixEnhanced-bootstrap.exe` from the extracted kit, choose the original game and TU023, and choose
**Install or resume**. The setup window shows progress while it checks the game, provisions pinned tools,
generates code and validates the linked executable. The original packages stay in place.

When creating the kit, give `-StagingDirectory` a short path if the release destination is deeply nested.
`-Prerelease` adds the tag suffix (for example `beta.1`) to the kit version and release asset name.

The standalone bootstrap offers **Play** from the last installed runtime. RecompLauncher uses the Windows source
kit's own manifest and keeps paths under `{data}`. A build uses a reusable cache separate from the active runtime,
game files and user data. A failed build leaves the last valid runtime selected. Resume reruns verification and
Ninja reuses current objects. A source update is first verified against the Ed25519 release manifest, then compiled
into the updater's staging directory. The existing install journal and rollback activate only the validated
executable and runtime files. RecompLauncher manages its installations exclusively.

The bootstrap downloads verified upstream CMake, Ninja and LLVM archives. A compatible Microsoft toolset is
reused. On a Windows installation without it, the pinned Microsoft installer verifies both its hash and publisher
and may request elevation. The source kit includes the patched SDK and GGPO build inputs, without player packages
or their generated native code. The public distribution conditions in [licensing-eos.md](licensing-eos.md) apply.

The source-kit catalog can name an authorized TU023 package via `title_update.url` and
`title_update.sha256`. The installer uses that source only if the player leaves the field empty and the installed
update is missing or damaged. The setup helper still validates the package contents before applying it. The
packaging script emits no such entry while distribution permission is pending.

### Linux source kit

The setup AppImage and its toolchain archive are separate release assets:

- `HDRemixEnhanced-v<version>-linux-x64-bootstrap.AppImage`
- `HDRemixEnhanced-v<version>-linux-x64-toolchain.tar.gz`

`tools/online-build/package-linux-toolchain.sh` packages the provisioned Ubuntu 20.04 environment with the
locked PowerShell, PRoot and libtalloc inputs. The archive includes package versions and source package names
in `toolchain-packages.tsv`, along with distribution copyright files. Build the Linux ReXGlue command-line
target and the patched runtime in that environment. Then run `tools/online-build/package-bootstrap-linux.sh`
with the Focal SDK, generator, GGPO prefix, ImGui sources, setup executable, AppImage tooling and toolchain.
The packer checks glibc for every native entry point and rejects original or locally compiled game files.
Keep the dependency source and license obligations in the distribution review.

The setup kit carries the toolchain SHA-256 and downloads the archive over HTTPS. A copy beside the setup AppImage
also works offline and is checked against the same SHA-256. The cache holds synchronized source files, the shared
guest generator's output and Ninja objects. The update job runs the new source kit only after verifying the release
manifest's Ed25519 signature and the asset SHA-256. It validates the compiled AppImage with the installed TU023 before
the existing AppImage replacement mechanism can activate it. RecompLauncher owns updates on its installations.

The source flow leaves the separately gated Ultra fighter asset packs out of the kit and the local AppImage.
The approved XBLA and TU023 inputs provide the original roster. See [ultra-fighters.md](ultra-fighters.md) for the
extra fighters' asset requirements.

## Continuous integration

`.github/workflows/release-checks.yml` runs only on request (workflow_dispatch) and publishes nothing: the signing
tool's self-test, the signed-manifest verification and the updater tests, and, given a public key, the verification of
a `dist/SHA256SUMS.txt` signed locally.

## Release signing key

Releases are signed with one Ed25519 key (RFC 8032). Its public half is built into the updater as the default of
`SSF2T_UPDATE_PUBLIC_KEY` in `CMakeLists.txt`:

    0de00e29efd2ff93203b19c5e3f25c1384a2af2b59333d145ec2d01c272af815

The private key never enters the repository, a log or a build folder. It lives on the maintainer's machine in
`%USERPROFILE%\.hdremixenhanced\release-signing\hdremixenhanced-release-ed25519.key`, readable only by that user, and
is used only by `tools/release/sign_release.py sign <key> dist/SHA256SUMS.txt` (or, in CI, through the
`SSF2T_RELEASE_SIGNING_KEY` secret). This key signs release manifests; it is not an Authenticode certificate and does
not sign the Windows executables.

- Backup: keep two offline copies (an encrypted USB drive and a password manager entry), never in cloud sync folders.
  Check a backup with `sign_release.py public <copy>`: it must print the public key above.
- Recovery: copy a backup back to the path above with the same access rights; nothing else changes.
- Rotation: generate a new key with `sign_release.py keygen`, publish one release that carries the new public key and
  is still signed with the old one, then sign every later release with the new key only. Installed copies move to
  the new key through that release.
- Revocation (the private key leaked): stop signing with it, rotate as above as soon as possible and say so in the
  release notes. Copies that never install the rotating release keep trusting the old key, so a leak is answered by
  the rotation release, not by deleting anything.

What the updater checks, all before installing: the signature of `SHA256SUMS.txt` against the built-in key, then the
SHA-256 of the package under its exact name. The name carries the version (`HDRemixEnhanced-v<version>-...`), and only
a version newer than the installed one is offered (repair takes the same version), so an older signed package cannot
be served as a newer one: a downgrade would need a manifest signed with the private key.
