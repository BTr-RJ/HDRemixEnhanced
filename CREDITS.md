# Credits

## Special Thanks

- **SauloB — SSF2T-HDREMIX-RECOMPILED 0.4.0**. Thank you for the original native recompilation that laid the foundation for this project. [Project on GitHub](https://github.com/saulob/ssf2t-hd-remix-recompiled/)
- **irregularthanis — GGPO-NEXT 1.1.0**. Thank you for GGPO-Next and its contribution to rollback netcode and cross-platform online play. [Project on GitHub](https://github.com/irregularthanis/ggpo-next/)

HD Remix Enhanced is an unofficial fan project. It is not affiliated with, endorsed by or sponsored by Capcom or
Epic Games. It contains no file of the original game: it runs from the player's own copy.

## The port

- **HD Remix Enhanced**: [BTr-RJ](https://github.com/BTr-RJ): the Enhanced edition, its changes and additions on
  top of the original port.
- **Original PC port**: [Saulob](https://github.com/saulob), [ssf2t-hd-remix-recompiled](https://github.com/saulob/ssf2t-hd-remix-recompiled).
  HD Remix Enhanced is built on it and keeps its license, the GNU General Public License v2.0 only (`LICENSE`).

## Rollback netcode

- **[GGPO-Next](https://github.com/irregularthanis/ggpo-next)** by **irregularthanis**, the rollback library that
  online matches run on (v1.1.0, MIT License, with local changes in `patches/ggpo`).
- **[GGPO](https://github.com/pond3r/ggpo)**, the original rollback networking SDK by **Tony Cannon**, GroundStorm
  Studios (MIT License). GGPO-Next is a fork of it and keeps its copyright.

## Components and services

- **[ReXGlue SDK](https://github.com/rexglue/rexglue-sdk)**, by its authors and contributors: the static recompiler and
  runtime (BSD 3-Clause; portions from the Xenia project). ReXAuto, used by RedBaron_Recomp, is not part of this
  port. See `packaging/licenses/ReXGlue-LICENSE.txt`.
- **[TRG Launcher](https://github.com/TekRantGaming/trg-launcher)** by TekRantGaming: the launcher interface, v1.1.0
  (revision b384a28), MIT License. This project maintains a fork in `third_party/trg-launcher` (`FORK.md`).
- **[Epic Online Services](https://dev.epicgames.com/docs/epic-online-services)**: authentication, P2P and relay
  connections, ranked play and leaderboards, friends, presence and invites, the official overlay and voice chat (RTC),
  used under the Epic Online Services terms. The EOS SDK is not part of this
  repository. Epic, Epic Games and Epic Online Services are trademarks of Epic Games, Inc.
- **[RecompLauncher SDK](https://recomplauncher.com/sdk)**: `recomplauncher.json` follows its manifest format, so
  RecompLauncher can install and update the port. No SDK code is included.
- **[RedBaron_Recomp](https://github.com/BTr-RJ/RedBaron_Recomp)** by BTr-RJ: the author's own project, used as the
  technical reference for EOS, release, update and packaging work.
- The libraries the releases include, with their licenses: `packaging/licenses/THIRD-PARTY-LICENSES.txt` (Windows
  and Linux) and `packaging/licenses/THIRD-PARTY-LICENSES-LINUX.txt` (Linux). They include SDL3, Dear ImGui, {fmt},
  spdlog, toml++, FFmpeg, miniz, nanosvg and GGPO-Next.

## The game

**Super Street Fighter II Turbo HD Remix** © Capcom, with its developers and rights holders. Street Fighter is a trademark of Capcom. All rights to the game,
its characters, art, music and other content belong to their owners. Players need their own Xbox Live Arcade copy
and its Title Update #1.
