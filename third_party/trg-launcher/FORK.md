# TRG Launcher — HD Remix Enhanced fork

This folder is a fork of the TRG Launcher, maintained inside the HD Remix Enhanced repository.

- Upstream: https://github.com/TekRantGaming/trg-launcher, by TekRantGaming. This fork is not affiliated with or
  endorsed by its authors.
- Base: v1.1.0, revision `b384a28c712c9320eea8f9d50639dec49981b6c1`.
- License: MIT (`LICENSE`, kept from upstream). The copyright notice and the license stay with every copy, as the
  license requires. The fork's own changes are distributed under the same license.

Until 7 December 2026 the port kept upstream unmodified and applied `patches/trg-launcher/0001`–`0015` at configure
time. Those 15 patches are now applied in this folder and the patch files were removed; they remain in the git
history. Changes since then are ordinary commits.

| Patch | Change |
| --- | --- |
| `0001-hyperlinks` | Clickable links in page text |
| `0002-download-headers` | Request headers for downloads |
| `0003-download-allowed-urls` | Each download URL and every redirect hop checked against an allow policy |
| `0004-linux-file-dialog` | Native file dialog on Linux (`file_dialog.h`, `file_dialog.cpp`) |
| `0005-ctrl-s-save-in-text-input` | Ctrl+S saves, also while a text input has focus |
| `0006-ui-translator` | Every launcher string goes through the port's translator |
| `0007-sponsor-link` | Sponsor link |
| `0008-compact-layout` | Type scale, control height, row padding, compact header and footer, sidebar icon slot (`layout.h`) |
| `0009-page-frames-and-sidebar-footer` | One page per frame, sidebar and footer alignment, keycap shortcuts (`page_navigation.h`) |
| `0010-visual-polish` | Sponsor card and button, panel borders, text hierarchy |
| `0011-final-polish-and-row-rhythm` | Stable scrollbar gutter, row separators and rhythm, adaptive sidebar rows |
| `0012-translate-remaining-text` | Input hints, task labels and section titles translated |
| `0013-achievement-card-type` | Achievement cards use the type scale |
| `0014-sponsor-before-footer-note` | In a narrow window the footer note gives way to the Sponsor button |
| `0015-device-pixel-ratio` | `Launcher::SetPixelRatio`: icons, borders and separators on whole device pixels |

`0008`–`0011` came from the layout and polish patches of a sister port that shares this launcher library.
