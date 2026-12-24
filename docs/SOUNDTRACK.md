# Custom Soundtrack · HD Remix Enhanced v0.64

**English** · [Português brasileiro](SOUNDTRACK.pt-BR.md) · [All 73 music IDs](SOUNDTRACK-IDS.md) · [Pack folders](#pack-folders)

## Replace a song in Marquee

1. Open **Audio & Voice → Custom Soundtrack**. Choose **Create pack**, type a name, then choose **Create and select** or **OK**. To change a pack you already have, select it under **Soundtrack Pack** and choose **Edit pack**.

![Windows Marquee with My Mix in the Pack name field](images/soundtrack-064/create.png)

2. Open the event list. For the character selection screen choose **bgm_67 Character select**. Choose **Replace track** and pick your OGG Vorbis, MP3 or WAV. On Android, select the file in the system picker. The editor saves a local copy in the pack so you can move or share it.
3. Use **Preview** and **Stop preview** to check your choice. Adjust **Track volume**. Leave both loop fields at zero for the full song, or enter a start and a later end in milliseconds within the track. Choose **Save track** to keep your settings.
4. **Custom** marks a replacement. Everything still marked **Original** plays normally. One song is enough. Repeat step 2 for more songs. Enable **Custom Music**, select the pack, and press **Save** on desktop. Android saves the selection automatically. Start the game again to hear changes in play.

![Windows Marquee with the character select replacement, volume and loop controls](images/soundtrack-064/edit.png)

5. To undo one change, choose its event and **Restore original track**. To hear the entire original score, select **Original Soundtrack**. You can switch back to any installed pack. **Delete pack** removes it after confirmation.
6. To share your pack, select **Export ZIP**. Use **Open exports folder** on desktop or choose the destination on Android. Only share music you created or have permission to distribute.
7. To install a shared ZIP, choose **Import Soundtrack Pack**, pick the ZIP, confirm if you want to replace an existing pack, then select it. The same ZIP works on Windows, Linux and Android. Keep your own originals outside the pack if you plan to edit or delete it.

![Android system picker result with just Character select customized](images/soundtrack-064/android.png)

The rest of this guide covers the optional manual format and packs made with v0.63. Thanks to [flefevre59200-cloud](https://github.com/saulob/ssf2t-hd-remix-recompiled/issues/27) for the original suggestion.

A pack is a folder with your music and a text file called `soundtrack.toml`. This file, also called a manifest, tells the game when to play each song. Only one pack is active at a time. Everything you leave out keeps the game's original music. Your choices stay on your device, including during online play.

## Optional manual example for the title screen

1. Create a folder called `my_title`. Put your own MP3 in it and name it `title.mp3`. Keep the actual format. Renaming a WAV to MP3 does not convert it.
2. Open the [one-song example](https://github.com/BTr-RJ/HDRemixEnhanced/blob/main/docs/soundtrack-examples/one/soundtrack.toml). Click **Download raw file** in GitHub's file toolbar. Save it in the same folder as `soundtrack.toml`. You can also copy the text below into a plain text editor.
3. Select **both files inside** `my_title` and compress them into `my_title.zip`. Open the ZIP to check that you immediately see `soundtrack.toml` and `title.mp3`. An extra folder inside the ZIP will prevent import.
4. [Import and play](#import-and-play). Choose **Title only**. Listen at the title screen. This ID also plays in some menus.

```toml
schema_version = 1
id = "example_one"
name = "Title only"

[tracks.bgm_72]
file = "title.mp3"
```


## Import and play

1. In Marquee, open **Audio & Voice → Custom Soundtrack**. Custom music is off by default.
2. Choose **Import Soundtrack Pack** and select your ZIP. On Android, use the system file picker. Allow access to the selected document if prompted. The game imports the contents into private app storage. Editing the source ZIP later will not change the installed pack.
3. Open **Soundtrack Pack**, choose the pack by name and check that **Custom Music** is on. Adjust **Music volume**. On desktop, **Save** keeps your settings if you plan to play later.
4. Choose **Play**. If the game was already running, close it fully and launch it again. **Refresh Soundtrack Packs** updates the list in Marquee. It does not reload music in a running game. You never need to restart the device or rebuild the game.

![Linux Marquee v0.63 with the import, folder and refresh buttons under Audio & Voice](https://raw.githubusercontent.com/BTr-RJ/HDRemixEnhanced/main/docs/images/soundtrack-063/linux.png)

*Linux · The Trial pack in this screenshot maps all 73 IDs. The count shows how many IDs have music assigned. Several IDs can share a file.*

### Switch packs or go back to the original music

* **Switch packs.** Pick another name in **Soundtrack Pack**, then launch the game. You can keep several packs installed. The game remembers your selection.
* **Restore everything.** Select **Original Soundtrack** or turn off **Custom Music**. Both leave your packs installed.
* **Restore one song.** In your working copy, delete the song's entire `[tracks.bgm_XX]` section, including its `file` and any volume or loop lines. Leave other sections intact. Omit the unused audio file from the new ZIP unless another section still uses it. Reimport the updated ZIP with the same ID. If that was your only song, select **Original Soundtrack** instead.

![Windows Marquee v0.63 showing Original Soundtrack, Tone 440 and Tone 880](https://raw.githubusercontent.com/BTr-RJ/HDRemixEnhanced/main/docs/images/soundtrack-063/windows.png)

*Windows · Tone 440 and Tone 880 are test packs. Your list will show the packs you install.*

![Android Marquee v0.63 showing the same three choices on a Moto phone](https://raw.githubusercontent.com/BTr-RJ/HDRemixEnhanced/main/docs/images/soundtrack-063/android.png)

*Android · Tap the pack name, then tap your choice. You can prepare the ZIP on a computer and transfer it to your phone.*

## Change two songs, several songs or all 73 IDs

Each example is a separate, ready-to-edit `soundtrack.toml`. Supply your own recordings. Keep each pack in its own folder. For two changes at once, put both entries in **one** manifest.

### Two songs

The [two-song example](https://github.com/BTr-RJ/HDRemixEnhanced/blob/main/docs/soundtrack-examples/two/soundtrack.toml) changes the title and the music heard in training in Japan. Put `title.mp3` and `training.ogg` next to the manifest.

```toml
schema_version = 1
id = "example_two"
name = "Title and training"

[tracks.bgm_72]
file = "title.mp3"

[tracks.bgm_02]
file = "training.ogg"
```

### Several songs

The [six-song example](https://github.com/BTr-RJ/HDRemixEnhanced/blob/main/docs/soundtrack-examples/several/soundtrack.toml) covers seven IDs. Both character selection IDs use `select.ogg`, so include it only once. The bathhouse fight used `bgm_03` and switched to `bgm_19` at low health. Other stages can use different music.

```toml
schema_version = 1
id = "example_several"
name = "From title to results"

[tracks.bgm_72]
file = "title.mp3"

[tracks.bgm_52]
file = "select.ogg"

[tracks.bgm_67]
file = "select.ogg"

[tracks.bgm_53]
file = "versus.wav"

[tracks.bgm_03]
file = "fight.ogg"

[tracks.bgm_19]
file = "danger.ogg"

[tracks.bgm_54]
file = "results.mp3"
```

### Complete pack

1. Download the [complete manifest with all 73 sections](https://github.com/BTr-RJ/HDRemixEnhanced/blob/main/docs/soundtrack-examples/complete/soundtrack.toml). It lists `track_00.ogg` through `track_72.ogg`.
2. Add matching files, or change each `file` line to match a file you already have. You can reuse one recording in several sections. For example, set both selection entries to `file = "select.ogg"`.
3. Check the [full ID table](SOUNDTRACK-IDS.md). A complete pack covers every accepted ID. Some may be unused or play in more than one place.
4. ZIP the manifest and only the referenced files. Import it and check for **73 tracks** in Marquee. For a smaller pack, delete the sections you do not want.

## Create and edit soundtrack.toml

Use Notepad or another plain text editor. Save as **UTF-8**. In Windows Notepad, choose **All files** when saving so you don't end up with `soundtrack.toml.txt`. On a phone, use a plain text editor or prepare the files on a computer.

| Part | What to do |
|---|---|
| `schema_version = 1` | Keep this first line. |
| `id = "my_mix"` | Give each pack a unique ID. Keep it to update an imported pack. Use a different ID and display name to keep both versions. |
| `name = "My Mix"` | This is what appears in Marquee. Optional text fields before the first track are `author`, `version`, `description` and `license`. Quote them, including `version = "1.0"`. |
| `[tracks.bgm_02]` | Use one section per ID with **two digits**. Keep at least one section. |
| `file = "training.ogg"` | Match the exact filename and extension. Keep files beside the manifest. |
| `volume = 0.85` | Optional, from `0.0` to `1.0`. Use a decimal point. This adjusts one track. |

By default the whole song repeats. To play a 1.2-second intro once, then repeat up to the 30-second mark, put these two lines below that track's `file` line. Use a recording at least 30 seconds long.

```toml
loop_start_ms = 1200
loop_end_ms = 30000
```

Use both values in whole milliseconds. Start at zero or later. End after the start and within the recording, up to 3,600,000 ms. A missing or unplayable track falls back to the original music. An invalid ZIP can fail to import altogether.

## Pack folders

On desktop the easiest route is **Open Soundtrack Packs Folder**. You can copy a folder such as `my_title` directly into this directory and select **Refresh Soundtrack Packs**. Choose either folder installation or ZIP import for each pack. Duplicate IDs can make both copies disappear from the list.

| Installation | Where packs live |
|---|---|
| Windows Portable | `Data\user\custom_music\packs` inside the installation folder |
| Windows Standard | `%LOCALAPPDATA%\BTr-RJ\HDRemixEnhanced\user\custom_music\packs` |
| Linux Portable | `HDRemixEnhanced.Data/user/custom_music/packs/` next to the AppImage or extracted AppRun |
| Linux Standard | `~/.local/share/btr-rj/hdremixenhanced/user/custom_music/packs/`. If set, `$XDG_DATA_HOME` replaces `~/.local/share`. |
| RecompLauncher | `user/custom_music/packs/` inside the game's managed data directory, usually `recompdata`. Use the folder button. |
| Android | `files/custom_music/packs/` inside the app's private storage. A typical path is `/data/user/0/org.ssf2t.hdremix.dev/files/custom_music/packs/`. Use **Import Soundtrack Pack**. No root access is needed. |

For a manually installed desktop folder, close the game, edit the files in that folder and refresh the list. For ZIP imports, **Replace soundtrack pack?** replaces the entire installed pack. Keep your working files until you have checked the update.

## If a pack is missing or rejected

* Check that the ZIP opens directly to the manifest and audio. Leave out directories, hidden files, pictures and unrelated tracks. Use a regular ZIP without a password.
* Use 1–64 lowercase letters `a–z`, digits, underscores or hyphens for the ID and the part of each filename before the extension. Avoid the ID `-` and reserved filenames such as `con`, `nul`, `aux`, `prn`, `com1` and `lpt1`. Keep text fields on one line, up to 256 UTF-8 bytes each.
* Use OGG Vorbis, MP3 or WAV, mono or stereo at 8–96 kHz. Limits are 64 KiB for the manifest, 128 MiB per audio file and 512 MiB each for the ZIP and its unpacked contents, including the manifest. Very highly compressed entries over 200:1 are rejected.
* If you still hear the original, check the selected pack, switch, volume and ID. Close the game and launch it again. A pack never borrows missing songs from a different pack.

Share only audio you made or have permission to distribute. The examples contain no recordings. Thanks to [flefevre59200-cloud for suggesting custom music in issue #27](https://github.com/saulob/ssf2t-hd-remix-recompiled/issues/27).
