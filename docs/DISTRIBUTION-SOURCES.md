# Distribution source materials

HD Remix Enhanced v0.50 uses the GPL-2.0-only license for the port and contains third-party components under their own terms. Use the notices shipped in each package to identify the applicable components and preserve those notices when redistributing. The game package and Title Update #1 are player-provided inputs.

| Component | Source and build materials |
| --- | --- |
| HD Remix Enhanced | The v0.50 repository tag supplies the desktop source, build scripts and launchers. The Android branch supplies the Android source and packaging scripts. The signed release manifest records both source commits. |
| ReXGlue 0.10.0 and the SDK patches | The pinned SDK revision and binary checksums are in `patches/rexglue-sdk/baseline.env`. The patches and build scripts are in `patches/rexglue-sdk/` and `tools/`. |
| GGPO-Next 1.0 | The exact upstream revision is in `tools/online-build/versions.env`. That directory contains the dependency build recipe. |
| FFmpeg and libmspack | The source revisions, upstream locations and LGPL-2.1 notices are in `packaging/licenses/THIRD-PARTY-LICENSES.txt`. Source and modifications for the shipped runtimes must match the linked libraries. The distribution also needs materials that allow relinking where the LGPL requires them. |
| Linux toolchain | The archive includes `toolchain-packages.tsv`, matching source package names and versions to the installed binaries, and distribution copyright notices. `tools/online-build/package-linux-toolchain.sh` contains the build and archive recipe. |
| Epic Online Services and Microsoft XAudio2 | Refer to the redistributable terms and the applicable end-user notices. These components have separate terms from the port. |

[BTr-RJ's EOS linking permission for v0.50](BTR-RJ-EOS-LINKING-PERMISSION.md) covers the maintainer's contributions to the Windows, Linux, and Android builds.

The v0.50 release draft stages these companion source materials for publication with the signed installable packages:

- `HDRemixEnhanced-v0.50-corresponding-project-source.zip` contains the exact desktop and Android snapshots from the signed manifest, an annotated copy with dated notices, a modified-file index, and patches against SauloB's v0.4.0 tag. It includes both platforms' build scripts and license notices.
- The ReXGlue corresponding-source archives and runtime relink kits provide patched runtime sources, retained objects, and instructions for replacing FFmpeg and libmspack.
- `HDRemixEnhanced-v0.50-focal-toolchain-sources.zip` contains the indexed Ubuntu source versions for the distributed Linux toolchain, plus the PRoot and libtalloc sources used by the AppImage.

The exact source snapshots and build instructions describe the player-supplied game and Title Update inputs. Downloads for the compiled packages begin on the [official v0.50 page](https://btr-recomps.com.br/hdremixenhanced/downloads/). [Third-party notices](../packaging/licenses/THIRD-PARTY-LICENSES.txt) · [Linux notices](../packaging/licenses/THIRD-PARTY-LICENSES-LINUX.txt) · [Build instructions](BUILDING.md).
