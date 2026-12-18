# Optional fighters in HD Remix Enhanced

The original roster is available with the required XBLA and TU023 installation. To use Akuma, open Marquee and enable **Enable Akuma** under **Enhanced**. Akuma does not require an additional download.

## Evil Ryu and Violent Ken

These are optional additions. Use only files generated locally from your own copy of **Ultra Street Fighter II** and your installed **HD Remix** files. The [source tools and package table](ultra-fighters.md#runtime-package-requirements) list the extractors, their inputs and the required files for each fighter. Reuse the generated `.bin` files in later installs. Keep a copy outside the installation folder and keep your original game data and console keys private.

1. Install HD Remix Enhanced normally and launch it once to generate the local runtime. Close the game before copying any files.
2. Put the generated `.bin` files in `assets/characters` beside the actual game executable.
   - **Windows.** The standalone installation keeps the executable under `%LOCALAPPDATA%\BTr-RJ\HDRemixEnhanced\runtime`. Open the active runtime folder containing `ssf2t_hd_remix.exe`, then create `assets\characters` there. A managed installation stores the runtime under the game's RecompLauncher data directory.
   - **Linux.** For a local copy, extract the already-built runtime AppImage in a separate folder with `./HDRemixEnhanced.AppImage --appimage-extract`. Use the runtime AppImage from `~/.local/share/btr-rj/hdremixenhanced/runtime/` on a standalone install with the default data directory. Put the files in `squashfs-root/usr/bin/assets/characters`, then run `squashfs-root/AppRun` with the original data paths. In the default layout, pass `--game_data_root="$HOME/.local/share/btr-rj/hdremixenhanced/game"` and `--user_data_root="$HOME/.local/share/btr-rj/hdremixenhanced/user"`. Update normally through Marquee and repeat this step on the new runtime if you want the same optional fighters.
3. Open the game and enable **Enable Evil Ryu and Violent Ken** under **Enhanced**. Restart the game after adding or replacing any character files. A missing or mismatched required file disables its fighter at startup.

The Android R3 APK supports Akuma. It has no player-facing import for the external Evil Ryu and Violent Ken files. Android users can install and play the full original roster with XBLA and TU023 as usual.

In Casual, both players must enable each secret fighter and each game must validate that fighter's required files. Ranked uses the original roster.
