// German (de-DE) text of the launcher, the installer, the updater and the in-game overlays. Each row is the English
// text, a tab and its translation, in the order and with the placeholders of pt_br_ui_text.cpp. A row equal to the
// English text keeps it (names, technical terms); a text missing here shows in English.
namespace ssf2t::localization {

extern const char kDeUiTextTsv[];

const char kDeUiTextTsv[] = R"DEDE(Play	Spielen
Check the game files and start playing.	Spieldateien prüfen und losspielen.
Display	Anzeige
Window, monitor and how the picture fits your screen.	Fenster, Monitor und wie das Bild auf deinen Bildschirm passt.
Graphics	Grafik
Graphics card, render resolution, anti-aliasing and texture filtering.	Grafikkarte, Renderauflösung, Kantenglättung und Texturfilterung.
Gameplay	Spiel
Language, and what the window shows while you play.	Sprache, und was das Fenster beim Spielen zeigt.
Online	Online
Add friends and see who is online. Play them from Multiplayer > Online Match.	Füge Freunde hinzu und sieh, wer online ist. Spiele gegen sie über Mehrspieler > Online-Match.
Achievements	Erfolge
Your achievements on this PC.	Deine Erfolge auf diesem PC.
Controls	Steuerung
Controller and keyboard.	Controller und Tastatur.
About	Info
About this port, and where your files and settings live.	Über diese Portierung, und wo deine Dateien und Einstellungen liegen.
Play applies the changes. Save keeps them without starting.	Spielen übernimmt die Änderungen. Speichern behält sie, ohne zu starten.
Enter  Play     Alt+F4  Quit     Ctrl+S  Save	Enter  Spielen     Alt+F4  Beenden     Strg+S  Speichern
PC PORT   ·   	PC PORT   ·   
Settings saved. Starting game...	Einstellungen gespeichert. Spiel startet...
Could not restart the game. Press Play to try again.	Das Spiel konnte nicht neu gestartet werden. Drücke Spielen, um es erneut zu versuchen.
Wait for the current install to finish.	Warte, bis die laufende Installation fertig ist.
Wait for the install to finish.	Warte, bis die Installation fertig ist.
The game files are not ready: see the Play page.	Die Spieldateien sind nicht bereit: siehe Seite Spielen.
Installing game files	Spieldateien werden installiert
No game folder was given: start the game with --game_data_root.	Kein Spielordner angegeben: starte das Spiel mit --game_data_root.
Game package	Spielpaket
Title ID: 584108A4. This port requires your own Xbox Live Arcade game package (Install Game). Title Update #1 is optional (Install Title Update) and plays the updated game version 0.0.2.3; removing it returns to version 0.0.1.3. Settings, saves and achievements are kept either way. No game files or Title Update files are included with this port.	Title ID: 584108A4. Diese Portierung benötigt dein eigenes Xbox-Live-Arcade-Spielpaket (Spiel installieren). Title Update #1 ist optional (Title Update installieren) und spielt die aktualisierte Spielversion 0.0.2.3; nach dem Entfernen läuft wieder Version 0.0.1.3. Einstellungen, Spielstände und Erfolge bleiben in beiden Fällen erhalten. Diese Portierung enthält keine Spiel- oder Title-Update-Dateien.
Select the Super Street Fighter II Turbo HD Remix Xbox Live Arcade package	Wähle das Xbox-Live-Arcade-Paket von Super Street Fighter II Turbo HD Remix
Select the Super Street Fighter II Turbo HD Remix Title Update #1 package	Wähle das Title-Update-#1-Paket von Super Street Fighter II Turbo HD Remix
Xbox 360 package	Xbox-360-Paket
All files	Alle Dateien
Could not open the file picker. Install xdg-desktop-portal, zenity, or kdialog.	Die Dateiauswahl konnte nicht geöffnet werden. Installiere xdg-desktop-portal, zenity oder kdialog.
Reading package...	Paket wird gelesen...
Install failed: 	Installation fehlgeschlagen: 
. 	. 
Display mode	Anzeigemodus
How the game starts. Borderless Fullscreen fills the monitor. F11 switches while playing.	Wie das Spiel startet. Randloses Vollbild füllt den Monitor. F11 wechselt während des Spiels.
Windowed	Fenster
Borderless Fullscreen	Randloses Vollbild
Window size	Fenstergröße
The game window's size in Windowed mode.	Die Größe des Spielfensters im Fenstermodus.
Monitor	Monitor
The display the game opens on.	Der Bildschirm, auf dem das Spiel öffnet.
Aspect Ratio	Seitenverhältnis
Sets the game's target rendering format and the Window size choices.	Legt das Zielformat für das Rendering und die Auswahl der Fenstergrößen fest.
16:9 Original	16:9 Original
21:9 Ultrawide	21:9 Ultrawide
32:9 Super Ultrawide	32:9 Super Ultrawide
VSync	VSync
On prevents tearing. Off allows it, for the lowest latency and G-Sync/FreeSync.	An verhindert Tearing. Aus erlaubt es, für die geringste Latenz und G-Sync/FreeSync.
Off	Aus
On	An
Presentation	Darstellung
Controls how the rendered image fits a window or display with a different aspect ratio.	Legt fest, wie das gerenderte Bild in ein Fenster oder einen Bildschirm mit anderem Seitenverhältnis passt.
Letterbox	Letterbox
Stretch	Strecken
Fight Area	Kampfbereich
Original keeps the game's original fight framing. Fill 16:9 expands the fight area to use the full 16:9 frame and removes the black borders from Character Select and VS.	Original behält den ursprünglichen Bildausschnitt des Kampfes. 16:9 füllen erweitert den Kampfbereich auf das ganze 16:9-Bild und entfernt die schwarzen Ränder aus Charakterauswahl und VS.
Original	Original
Fill 16:9	16:9 füllen
Default	Standard
   (	   (
 on screen)	 auf dem Bildschirm)
Display 	Bildschirm 
 (not connected)	 (nicht verbunden)
 (primary)	 (primär)
Graphics card	Grafikkarte
Selects which GPU renders the game and restarts the game window.	Wählt die GPU, die das Spiel rendert, und startet das Spielfenster neu.
Render resolution	Renderauflösung
Draws the game at a multiple of its own picture, then scales it to the window. Higher is sharper and costs more GPU time. Window size is separate.	Zeichnet das Spiel in einem Vielfachen seines eigenen Bildes und skaliert es dann auf das Fenster. Höher ist schärfer und kostet mehr GPU-Zeit. Die Fenstergröße ist davon getrennt.
 — Recommended for 1440p	 — Empfohlen für 1440p
Internal render resolution	Interne Renderauflösung
Renders the game internally at a lower resolution, then scales it to the selected render resolution. Lower values improve GPU performance but reduce image sharpness.	Rendert das Spiel intern in niedrigerer Auflösung und skaliert es dann auf die gewählte Renderauflösung. Niedrigere Werte verbessern die GPU-Leistung, verringern aber die Bildschärfe.
100% Native	100 % Nativ
75% Performance	75 % Leistung
50% Low-end	50 % Schwache Hardware
Internal render resolution: 	Interne Renderauflösung: 
Anti-aliasing	Kantenglättung
Smooths jagged edges after the frame is drawn. Extreme is softer but cleaner.	Glättet gezackte Kanten, nachdem das Bild gezeichnet ist. Extrem ist weicher, aber sauberer.
FXAA	FXAA
FXAA Extreme	FXAA Extrem
Multisampling	Multisampling
Any parts of the scene the game draws with multisampling cannot be turned off. 2× MSAA is fastest; try 4× only if the 2× parts show graphics problems.	Teile der Szene, die das Spiel mit Multisampling zeichnet, lassen sich nicht abschalten. 2× MSAA ist am schnellsten; versuche 4× nur, wenn die 2×-Teile Grafikfehler zeigen.
2× MSAA	2× MSAA
4× MSAA (Compatibility)	4× MSAA (Kompatibilität)
Texture filtering	Texturfilterung
Anisotropic filtering keeps textures sharp at oblique angles. Game leaves it to the game.	Anisotrope Filterung hält Texturen in schrägen Winkeln scharf. Spiel überlässt es dem Spiel.
Game	Spiel
Skip intro	Intro überspringen
Enable Akuma	Akuma aktivieren
Unlocks the original Akuma on Character Select without the secret input sequence.	Schaltet den originalen Akuma in der Charakterauswahl ohne die geheime Eingabe frei.
Enable Evil Ryu and Violent Ken	Evil Ryu und Violent Ken aktivieren
Adds Evil Ryu and Violent Ken as selectable fighters. The original roster stays available.	Fügt Evil Ryu und Violent Ken als wählbare Kämpfer hinzu. Die originale Auswahl bleibt verfügbar.
Akuma bug fixes	Akuma-Fehlerbehebungen
Experimental. Fixes HD Remix Akuma bugs documented by designer David Sirlin: red fireball startup, Dragon Punch startup and the Raging Demon escape after blockstun. Classic Akuma and online matches stay original.	Experimentell. Behebt von Designer David Sirlin dokumentierte Fehler des HD-Remix-Akuma: Anlauf des roten Feuerballs, Anlauf des Dragon Punch und das Entkommen aus dem Raging Demon nach Blockstun. Classic Akuma und Online-Matches bleiben original.
Evil Ryu and Violent Ken are unavailable: required character files are missing or damaged. Reinstall this release.	Evil Ryu und Violent Ken sind nicht verfügbar: benötigte Charakterdateien fehlen oder sind beschädigt. Installiere diese Version neu.
Evil Ryu is unavailable: required character files are missing or damaged. Reinstall this release.	Evil Ryu ist nicht verfügbar: benötigte Charakterdateien fehlen oder sind beschädigt. Installiere diese Version neu.
Violent Ken is unavailable: required character files are missing or damaged. Reinstall this release.	Violent Ken ist nicht verfügbar: benötigte Charakterdateien fehlen oder sind beschädigt. Installiere diese Version neu.
Start directly at the title screen	Direkt beim Titelbildschirm starten
Frame rate in title	Bildrate im Titel
Shows the game's frame rate in the window title: Super Street Fighter II Turbo HD Remix | FPS: 60.00	Zeigt die Bildrate des Spiels im Fenstertitel: Super Street Fighter II Turbo HD Remix | FPS: 60.00
Render resolution in title	Renderauflösung im Titel
Shows the game's render resolution in the window title	Zeigt die Renderauflösung des Spiels im Fenstertitel
Frame counter	Bildzähler
Shows the game's frame rate in the corner. F2 switches it while playing.	Zeigt die Bildrate des Spiels in der Ecke. F2 schaltet sie während des Spiels um.
Hidden	Ausgeblendet
Shown	Angezeigt
Infinite Time	Unendliche Zeit
Prevents the fight timer from decreasing. F10 toggles it while playing.	Verhindert, dass der Kampf-Timer abläuft. F10 schaltet es während des Spiels um.
Infinite Time is disabled while Online play is enabled.	Unendliche Zeit ist deaktiviert, solange Online-Spiel aktiviert ist.
Infinite Time: On	Unendliche Zeit: An
Infinite Time: Off	Unendliche Zeit: Aus
Netplay Determinism Test	Netzwerk-Determinismustest
Developer: runs rollback save/load/resimulation checks during Local Versus matches.	Entwickler: führt Rollback-Prüfungen für Speichern, Laden und Neusimulation in lokalen Versus-Matches durch.
Netplay Test	Netzwerktest
Developer: plays one Local Versus fight against another instance of the game over UDP. Host waits for a peer; Join connects to Peer Address. Both instances must be the same game version.	Entwickler: spielt einen lokalen Versus-Kampf gegen eine andere Instanz des Spiels über UDP. Host wartet auf einen Partner; Beitreten verbindet sich mit der Partneradresse. Beide Instanzen müssen dieselbe Spielversion haben.
Host	Host
Join	Beitreten
Peer Address	Partneradresse
IPv4 address of the Host instance. Shown only when Join is selected.	IPv4-Adresse der Host-Instanz. Nur angezeigt, wenn Beitreten gewählt ist.
Local player names	Lokale Spielernamen
Names shown in Local Match. Online Match uses your Online name.	Namen im lokalen Match. Das Online-Match verwendet deinen Online-Namen.
Player 1	Spieler 1
Player 2	Spieler 2
Up to 15 characters.	Bis zu 15 Zeichen.
Enter a name.	Gib einen Namen ein.
Maximum 15 characters.	Höchstens 15 Zeichen.
Name is too long for the game (15-byte limit).	Name ist zu lang für das Spiel (Grenze 15 Byte).
That name has a character that cannot be used.	Dieser Name enthält ein unzulässiges Zeichen.
Online play	Online-Spiel
Lets the game's own Online Match menu create and join matches. Players meet through the online service; the fight itself runs directly between your PCs.	Lässt das Online-Match-Menü des Spiels Matches erstellen und beitreten. Spieler treffen sich über den Onlinedienst; der Kampf selbst läuft direkt zwischen euren PCs.
Online name	Online-Name
What other players see: up to 16 letters, digits, - or _.	Was andere Spieler sehen: bis zu 16 Buchstaben, Ziffern, - oder _.
Ping display	Ping-Anzeige
Shows the round trip to the other player in game. F3 switches it while playing.	Zeigt die Umlaufzeit zum anderen Spieler im Spiel. F3 schaltet sie während des Spiels um.
Run the Connection test on the Online page before playing online.	Führe vor dem Online-Spiel den Verbindungstest auf der Online-Seite aus.
Connection test required	Verbindungstest erforderlich
Install the game to see its achievements.	Installiere das Spiel, um seine Erfolge zu sehen.
The achievements could not be read from the game files.	Die Erfolge konnten nicht aus den Spieldateien gelesen werden.
%d / %d unlocked	%d / %d freigeschaltet
%d / %d unlocked     %d / %d G	%d / %d freigeschaltet     %d / %d G
UNLOCKED	FREIGESCHALTET
Controller	Controller
Automatic: Xbox controllers work without setup.	Automatisch: Xbox-Controller funktionieren ohne Einrichtung.
Keyboard	Tastatur
Use the keyboard for gameplay controls together with the controller.	Nutze die Tastatur zusätzlich zum Controller zum Spielen.
Keyboard defaults	Tastatur-Standard
Puts the keyboard controls back to their standard layout.	Setzt die Tastatursteuerung auf die Standardbelegung zurück.
Reset to defaults	Auf Standard zurücksetzen
Put every key back to its default?	Alle Tasten auf Standard zurücksetzen?
Reset	Zurücksetzen
Keyboard controls reset to defaults.	Tastatursteuerung auf Standard zurückgesetzt.
Keyboard controls	Tastatursteuerung
Click a key, then press the new one. Esc cancels.	Klicke auf eine Taste und drücke dann die neue. Esc bricht ab.
That key cannot be used.	Diese Taste kann nicht verwendet werden.
Left bumper	Linke Schultertaste
Right bumper	Rechte Schultertaste
Left trigger	Linker Trigger
Right trigger	Rechter Trigger
Left stick up	Linker Stick oben
Left stick down	Linker Stick unten
Left stick left	Linker Stick links
Left stick right	Linker Stick rechts
Left stick press	Linker Stick drücken
Right stick up	Rechter Stick oben
Right stick down	Rechter Stick unten
Right stick left	Rechter Stick links
Right stick right	Rechter Stick rechts
Right stick press	Rechter Stick drücken
D-pad up	Steuerkreuz oben
D-pad down	Steuerkreuz unten
D-pad left	Steuerkreuz links
D-pad right	Steuerkreuz rechts
View / Back	Ansicht / Zurück
Menu / Start	Menü / Start
None	Keine
 or 	 oder 
Show this launcher	Diesen Launcher anzeigen
Off starts the game directly. Hold Shift while starting to bring it back.	Aus startet das Spiel direkt. Halte beim Start Umschalt, um ihn wieder anzuzeigen.
At startup	Beim Start
Reset settings	Einstellungen zurücksetzen
Put every setting back to its default.	Setzt alle Einstellungen auf Standard zurück.
Reset all settings	Alle Einstellungen zurücksetzen
Put every setting back to its default?	Alle Einstellungen auf Standard zurücksetzen?
Settings reset to defaults.	Einstellungen auf Standard zurückgesetzt.
Press a key...  (Esc cancels)	Drücke eine Taste...  (Esc bricht ab)
(none)	(keine)
Cancel	Abbrechen
Confirm	Bestätigen
Back	Zurück
Quit	Beenden
Save	Speichern
PLAY	SPIELEN
Settings saved.	Einstellungen gespeichert.
Could not save the settings.	Die Einstellungen konnten nicht gespeichert werden.
Game files	Spieldateien
Where the game data is read from.	Von wo die Spieldaten gelesen werden.
Open game folder	Spielordner öffnen
Saves and settings	Spielstände und Einstellungen
Open data folder	Datenordner öffnen
Saves and settings are stored in the previous system folder, because moving them into the portable user_data folder failed. It is tried again at the next start	Spielstände und Einstellungen liegen im bisherigen Systemordner, weil das Verschieben in den portablen Ordner user_data fehlschlug. Beim nächsten Start wird es erneut versucht
Saves and settings are stored in the system user data folder, because the portable user_data folder is not writable	Spielstände und Einstellungen liegen im Benutzerdatenordner des Systems, weil der portable Ordner user_data nicht beschreibbar ist
Saves and settings are stored in the folder given by --user_data_root	Spielstände und Einstellungen liegen im mit --user_data_root angegebenen Ordner
Saves and settings are stored in the portable user_data folder	Spielstände und Einstellungen liegen im portablen Ordner user_data
Settings file	Einstellungsdatei
Your launcher choices, as plain text. Loaded after ssf2t_hd_remix.toml.	Deine Launcher-Einstellungen als Klartext. Wird nach ssf2t_hd_remix.toml geladen.
Show settings file	Einstellungsdatei anzeigen
Diagnostics	Diagnose
Detailed logging	Ausführliche Protokolle
Keeps logs for normal sessions. Crash diagnostics are always preserved.	Behält Protokolle normaler Sitzungen. Absturzdiagnosen bleiben immer erhalten.
Logs folder	Protokollordner
Open the folder containing session and crash logs	Öffnet den Ordner mit Sitzungs- und Absturzprotokollen
Open logs folder	Protokollordner öffnen
Port version	Version der Portierung
Libraries	Bibliotheken
Xbox Live Arcade, title 584108A4, game version 	Xbox Live Arcade, Titel 584108A4, Spielversion 
 (Title Update #1)	 (Title Update #1)
Reinstall Game	Spiel neu installieren
Install Game	Spiel installieren
Remove Title Update	Title Update entfernen
Install Title Update	Title Update installieren
Extracting game files...	Spieldateien werden entpackt...
Verifying installation...	Installation wird geprüft...
Finishing...	Wird abgeschlossen...
Extracting the Title Update...	Title Update wird entpackt...
Verifying the Title Update...	Title Update wird geprüft...
Game installed	Spiel installiert
Press Play to start the game.	Drücke Spielen, um das Spiel zu starten.
Install cancelled	Installation abgebrochen
The game files were not changed.	Die Spieldateien wurden nicht geändert.
No game folder	Kein Spielordner
Start the game with --game_data_root to choose where the game files go.	Starte das Spiel mit --game_data_root, um festzulegen, wohin die Spieldateien kommen.
Game folder not empty	Spielordner nicht leer
The game folder holds other files, so it was not replaced.	Der Spielordner enthält andere Dateien und wurde daher nicht ersetzt.
Could not open the file	Die Datei konnte nicht geöffnet werden
Check that the file exists and that it is not in use.	Prüfe, ob die Datei existiert und nicht verwendet wird.
Not an Xbox 360 package	Kein Xbox-360-Paket
The selected file is not an Xbox 360 content package.	Die gewählte Datei ist kein Xbox-360-Inhaltspaket.
Wrong package	Falsches Paket
This is not a Super Street Fighter II Turbo HD Remix package.	Dies ist kein Paket von Super Street Fighter II Turbo HD Remix.
Unsupported package	Nicht unterstütztes Paket
This package uses a layout the installer cannot read.	Dieses Paket hat einen Aufbau, den das Installationsprogramm nicht lesen kann.
Damaged package	Beschädigtes Paket
The package is damaged or incomplete. Check the file and try again.	Das Paket ist beschädigt oder unvollständig. Prüfe die Datei und versuche es erneut.
Not enough disk space	Nicht genug Speicherplatz
Free up space next to the game files and try again.	Gib Speicher neben den Spieldateien frei und versuche es erneut.
Could not write the game files	Die Spieldateien konnten nicht geschrieben werden
Check that the game folder is writable and not in use.	Prüfe, ob der Spielordner beschreibbar ist und nicht verwendet wird.
Incompatible online builds. Update both games.	Inkompatible Online-Versionen. Aktualisiert beide Spiele.
The game title updates do not match.	Die Spielupdates stimmen nicht überein.
The lobby is no longer available.	Die Lobby ist nicht mehr verfügbar.
The opponent disconnected.	Die Verbindung zum Gegner wurde getrennt.
Invitation expired or lobby unavailable.	Einladung abgelaufen oder Lobby nicht verfügbar.
Leave this lobby? If you host it, the other players will be disconnected.	Lobby verlassen? Wenn du der Gastgeber bist, werden die anderen Spieler getrennt.
Leave and join	Verlassen und beitreten
Different version of the game	Andere Spielversion
This port requires the supported Super Street Fighter II Turbo HD Remix Xbox Live Arcade release, game version 0.0.1.3.	Diese Portierung benötigt die unterstützte Xbox-Live-Arcade-Version von Super Street Fighter II Turbo HD Remix, Spielversion 0.0.1.3.
Game files missing	Spieldateien fehlen
The package does not contain the game files this port needs.	Das Paket enthält nicht die Spieldateien, die diese Portierung braucht.
Not the game package	Nicht das Spielpaket
This package is neither the game nor its Title Update. Install the Xbox Live Arcade game package, or Title Update #1.	Dieses Paket ist weder das Spiel noch sein Title Update. Installiere das Xbox-Live-Arcade-Spielpaket oder Title Update #1.
Unsupported Title Update	Nicht unterstütztes Title Update
This port supports Super Street Fighter II Turbo HD Remix Title Update #1, which updates the game to version 0.0.2.3.	Diese Portierung unterstützt Title Update #1 von Super Street Fighter II Turbo HD Remix, das das Spiel auf Version 0.0.2.3 aktualisiert.
This is a Title Update package	Dies ist ein Title-Update-Paket
Use Install Title Update to install it.	Verwende Title Update installieren, um es zu installieren.
This is the Xbox Live Arcade game package	Dies ist das Xbox-Live-Arcade-Spielpaket
Use Install Game to install it.	Verwende Spiel installieren, um es zu installieren.
Install failed	Installation fehlgeschlagen
\nDetected game version: 	\nErkannte Spielversion: 
\nExpected game version: 	\nErwartete Spielversion: 
unknown	unbekannt
Title Update #1 installed	Title Update #1 installiert
Game package installed	Spielpaket installiert
Now install the Xbox Live Arcade game package the same way.	Installiere jetzt auf dieselbe Weise das Xbox-Live-Arcade-Spielpaket.
See the Play page for the files that are still needed.	Siehe Seite Spielen für die noch benötigten Dateien.
Title Update #1 not installed	Title Update #1 nicht installiert
There was nothing to remove.	Es gab nichts zu entfernen.
Title Update #1 removed	Title Update #1 entfernt
The game is back to version 	Das Spiel ist wieder auf Version 
. Click Install Title Update to reinstall it.	. Klicke auf Title Update installieren, um es neu zu installieren.
Install the game package to play.	Installiere das Spielpaket, um zu spielen.
Title Update not playable here	Title Update hier nicht spielbar
Remove it to play GAME VER 	Zum Spielen entfernen: GAME VER 
 · TITLE ID 	 · TITLE ID 
Ready to play · Title Update #1	Spielbereit · Title Update #1
Ready to play	Spielbereit
GAME VER 	GAME VER 
Game package needed	Spielpaket benötigt
Title Update #1 installed · GAME VER target 	Title Update #1 installiert · GAME VER Ziel 
Different Title Update	Anderes Title Update
TITLE UPDATE 	TITLE UPDATE 
 · TARGET 	 · ZIEL 
Install the game package to play. Title Update #1 is optional.	Installiere das Spielpaket, um zu spielen. Title Update #1 ist optional.
This port needs game version 	Diese Portierung benötigt Spielversion 
; Title Update #1 (	; Title Update #1 (
) is optional.	) ist optional.
The installed default.xex is 	Die installierte default.xex ist 
not a supported game executable	keine unterstützte Spieldatei
version 	version 
, CRC32 	, CRC32 
The installed default.xexp 	Die installierte default.xexp 
is not a supported Title Update	ist kein unterstütztes Title Update
updates the game to 	aktualisiert das Spiel auf 
. Click Remove Title Update, or install the supported Title Update #1 over it. 	. Klicke auf Title Update entfernen oder installiere darüber das unterstützte Title Update #1. 
The Title Update is installed and will be kept. Click Install Game and select the Xbox Live Arcade game package. 	Das Title Update ist installiert und bleibt erhalten. Klicke auf Spiel installieren und wähle das Xbox-Live-Arcade-Spielpaket. 
This port requires your own Super Street Fighter II Turbo HD Remix Xbox Live Arcade game package, installed with Install Game. Title Update #1 is optional and is installed with Install Title Update.	Diese Portierung benötigt dein eigenes Xbox-Live-Arcade-Spielpaket von Super Street Fighter II Turbo HD Remix, installiert mit Spiel installieren. Title Update #1 ist optional und wird mit Title Update installieren installiert.
This copy of the program cannot run the installed Title Update. Click Remove Title Update to play game version 	Diese Kopie des Programms kann das installierte Title Update nicht ausführen. Klicke auf Title Update entfernen, um diese Spielversion zu spielen: 
The game executable loaded as version 	Die Spieldatei wurde als Version geladen: 
, but the installed game files call for version 	, aber die installierten Spieldateien verlangen Version 
. Reinstall the game package from the launcher's Play page.	. Installiere das Spielpaket über die Seite Spielen des Launchers neu.
Checking for updates	Suche nach Updates
Update available	Update verfügbar
Downloading installation files	Installationsdateien werden heruntergeladen
Elapsed time	Verstrichene Zeit
Installation failed	Installation fehlgeschlagen
Could not start the installed game. Open Installation to repair it.	Das installierte Spiel konnte nicht gestartet werden. Öffne die Installation, um es zu reparieren.
Compiling HD Remix Enhanced	HD Remix Enhanced wird kompiliert
Validating your original game and Title Update	Originalspiel und Titelupdate werden geprüft
Generating recompiled code from your game	Code aus deinen Dateien wird erzeugt
Preparing the pinned Linux toolchain	Linux-Buildwerkzeuge werden vorbereitet
Extracting the Linux toolchain	Linux-Buildwerkzeuge werden entpackt
Preparing CMake and Ninja	CMake und Ninja werden vorbereitet
Preparing LLVM 20.1.8	LLVM 20.1.8 wird vorbereitet
Build ready	Kompilierung abgeschlossen
Downloading update	Update wird heruntergeladen
Verifying update	Update wird geprüft
Update ready	Update bereit
Update check failed	Update-Suche fehlgeschlagen
Update failed	Update fehlgeschlagen
Release notes	Versionshinweise
Contacting GitHub...	Verbinde mit GitHub...
Version 	Version 
 is available	 ist verfügbar
You are using 	Du verwendest 
UPDATE NOW	JETZT AKTUALISIEREN
Automatic installation is not available.	Automatische Installation ist nicht verfügbar.
Downloading update 	Update wird heruntergeladen: 
Checking the download and preparing the files.	Download wird geprüft und Dateien werden vorbereitet.
 is ready. The launcher will restart.	 ist bereit. Der Launcher startet neu.
RESTART TO UPDATE	NEU STARTEN ZUM AKTUALISIEREN
Check your connection and try again.	Prüfe deine Verbindung und versuche es erneut.
RETRY	ERNEUT VERSUCHEN
The update helper is missing from this installation. Reinstall this release to enable automatic updates.	Der Update-Helfer fehlt in dieser Installation. Installiere diese Version neu, um automatische Updates zu aktivieren.
Automatic installation is available in the AppImage build.	Automatische Installation ist in der AppImage-Version verfügbar.
Automatic installation is not available in this build.	Automatische Installation ist in dieser Version nicht verfügbar.
The release response is too large.	Die Antwort zur Version ist zu groß.
This build's version could not be read.	Die Version dieses Programms konnte nicht gelesen werden.
The update address is not secure.	Die Update-Adresse ist nicht sicher.
The update response could not be read.	Die Update-Antwort konnte nicht gelesen werden.
The updater has no package name for this build.	Der Updater hat keinen Paketnamen für diese Version.
The latest release does not include 	Die neueste Version enthält nicht 
The update package address is not secure.	Die Adresse des Update-Pakets ist nicht sicher.
The update package has an invalid size.	Das Update-Paket hat eine ungültige Größe.
The checksum address is not secure.	Die Adresse der Prüfsumme ist nicht sicher.
The update check could not start.	Die Update-Suche konnte nicht starten.
The update check failed.	Die Update-Suche ist fehlgeschlagen.
The published checksum file does not match its own digest.	Die veröffentlichte Prüfsummendatei passt nicht zu ihrem eigenen Hash.
The published checksum file is not valid.	Die veröffentlichte Prüfsummendatei ist ungültig.
The release does not provide a trusted SHA-256 checksum.	Die Version liefert keine vertrauenswürdige SHA-256-Prüfsumme.
The update download is incomplete.	Der Update-Download ist unvollständig.
The downloaded update does not match its SHA-256 checksum.	Das heruntergeladene Update passt nicht zu seiner SHA-256-Prüfsumme.
Cannot write the update manifest.	Das Update-Manifest kann nicht geschrieben werden.
The update download could not start.	Der Update-Download konnte nicht starten.
The update download failed.	Der Update-Download ist fehlgeschlagen.
The update helper is missing from this installation.	Der Update-Helfer fehlt in dieser Installation.
The update helper is only used on Windows.	Der Update-Helfer wird nur unter Windows verwendet.
Cannot find a temporary folder for the update.	Kein temporärer Ordner für das Update gefunden.
Cannot find a free temporary folder for the update.	Kein freier temporärer Ordner für das Update gefunden.
The update workspace cannot be inside the installation.	Der Update-Arbeitsbereich darf nicht in der Installation liegen.
Cannot create the update workspace.	Der Update-Arbeitsbereich kann nicht erstellt werden.
Not a valid web address.	Keine gültige Webadresse.
Could not start the download.	Der Download konnte nicht gestartet werden.
Could not reach the server. Check your internet connection and try again.	Der Server ist nicht erreichbar. Prüfe deine Internetverbindung und versuche es erneut.
The server answered 	Der Server antwortete 
Cancelled.	Abgebrochen.
The download was interrupted.	Der Download wurde unterbrochen.
curl is needed to download. Install it with your package manager.	Zum Herunterladen wird curl benötigt. Installiere es mit deinem Paketmanager.
The download failed. Check your internet connection and try again.	Der Download ist fehlgeschlagen. Prüfe deine Internetverbindung und versuche es erneut.
Cannot write 	Kann nicht schreiben: 
The request headers are not valid.	Die Header der Anfrage sind ungültig.
Only web addresses can be downloaded.	Nur Webadressen können heruntergeladen werden.
The server took too long to answer.	Der Server hat zu lange nicht geantwortet.
The server sent more data than expected.	Der Server hat mehr Daten als erwartet gesendet.
The download address is not allowed.	Die Download-Adresse ist nicht erlaubt.
The server sent an invalid redirect.	Der Server hat eine ungültige Weiterleitung gesendet.
The server redirected too many times.	Der Server hat zu oft weitergeleitet.
Could not prepare the program environment.	Die Programmumgebung konnte nicht vorbereitet werden.
Could not start the program (	Das Programm konnte nicht gestartet werden (
).	).
The launcher process could not be opened.	Der Launcher-Prozess konnte nicht geöffnet werden.
The launcher did not exit in time.	Der Launcher wurde nicht rechtzeitig beendet.
Waiting for the launcher failed.	Das Warten auf den Launcher ist fehlgeschlagen.
Automatic updates are only available in the Linux AppImage build.	Automatische Updates gibt es nur in der Linux-AppImage-Version.
The downloaded AppImage or the installed AppImage is missing.	Das heruntergeladene oder das installierte AppImage fehlt.
The update was downloaded over the installed AppImage.	Das Update wurde über das installierte AppImage heruntergeladen.
Cannot find a free temporary name next to the installed AppImage.	Kein freier temporärer Name neben dem installierten AppImage.
Cannot write the updated AppImage next to the installed one.	Das aktualisierte AppImage kann nicht neben das installierte geschrieben werden.
Cannot read the installed AppImage.	Das installierte AppImage kann nicht gelesen werden.
Cannot make the updated AppImage executable.	Das aktualisierte AppImage kann nicht ausführbar gemacht werden.
The updated AppImage could not be verified.	Das aktualisierte AppImage konnte nicht geprüft werden.
Cannot back up the installed AppImage.	Das installierte AppImage kann nicht gesichert werden.
Cannot replace the installed AppImage.	Das installierte AppImage kann nicht ersetzt werden.
 The previous AppImage could not be restored.	 Das vorherige AppImage konnte nicht wiederhergestellt werden.
The release response is missing 	In der Antwort zur Version fehlt 
The release response has an invalid 	Die Antwort zur Version hat ein ungültiges Feld: 
The release response is not a JSON object.	Die Antwort zur Version ist kein JSON-Objekt.
The release tag is not a semantic version: 	Der Versions-Tag ist keine semantische Version: 
The release response has an invalid assets list.	Die Antwort zur Version hat eine ungültige Dateiliste.
The release response has an invalid asset.	Die Antwort zur Version hat eine ungültige Datei.
The release response has an asset without a size.	Die Antwort zur Version hat eine Datei ohne Größe.
The release response has an asset with an invalid size.	Die Antwort zur Version hat eine Datei mit ungültiger Größe.
Share this code so another player can add you.	Teile diesen Code, damit ein anderer Spieler dich hinzufügen kann.
Checks that you can reach the online service and that other players can reach you. Takes a few seconds.	Prüft, ob du den Onlinedienst erreichst und andere Spieler dich erreichen. Dauert ein paar Sekunden.
Cannot reach the online service right now. Run the Connection test for details.	Der Onlinedienst ist gerade nicht erreichbar. Führe den Verbindungstest für Details aus.
No friends yet. Add someone with their friend code.	Noch keine Freunde. Füge jemanden mit seinem Freundescode hinzu.
Infinite Time was turned off because Online play is on.	Unendliche Zeit wurde ausgeschaltet, weil Online-Spiel aktiv ist.
Other players see 	Andere Spieler sehen 
Game versions do not match	Spielversionen stimmen nicht überein
New friend request	Neue Freundschaftsanfrage
 wants to be your friend	 möchte dein Freund sein
     Accept	     Annehmen
Decline	Ablehnen
Your friend code	Dein Freundescode
Not available right now	Gerade nicht verfügbar
Secret characters	Geheime Charaktere
Akuma, Evil Ryu and Violent Ken are in an Online Match only when both players have them on. Turn them on in Gameplay.	Akuma, Evil Ryu und Violent Ken sind nur dann im Online-Match, wenn beide Spieler sie aktiviert haben. Aktiviere sie unter Spiel.
Available	Verfügbar
Disabled locally	Lokal deaktiviert
Disabled by opponent	Vom Gegner deaktiviert
Unsupported by opponent	Vom Gegner nicht unterstützt
Unsupported by the service	Vom Dienst nicht unterstützt
Waiting for opponent	Warte auf Gegner
Enabled locally	Lokal aktiviert
Connecting...	Verbinde...
Copy	Kopieren
Friend code copied.	Freundescode kopiert.
Could not copy the friend code.	Der Freundescode konnte nicht kopiert werden.
Connection test	Verbindungstest
Testing...	Teste...
Run test	Test starten
Settings	Einstellungen
Friends	Freunde
Lobby	Lobby
Show me in Lobby	Mich in der Lobby zeigen
Turn on to let other players of this game see your Online name in the Lobby and send you a friend request.	Aktiviere es, damit andere Spieler dieses Spiels deinen Online-Namen in der Lobby sehen und dir eine Freundschaftsanfrage senden können.
Other players of this game can see your Online name, status, platform and game version in the Lobby and send you a friend request. Nothing else about you is shown.	Andere Spieler dieses Spiels sehen deinen Online-Namen, Status, Plattform und Spielversion in der Lobby und können dir eine Freundschaftsanfrage senden. Sonst wird nichts über dich angezeigt.
Players in the Lobby	Spieler in der Lobby
Could not refresh the Lobby.	Die Lobby konnte nicht aktualisiert werden.
The online service does not have the public Lobby yet.	Der Onlinedienst hat die öffentliche Lobby noch nicht.
Cannot read the Lobby right now.	Die Lobby kann gerade nicht gelesen werden.
Looking for players...	Suche Spieler...
No players are in the Lobby right now.	Gerade ist niemand in der Lobby.
Add friend	Freund hinzufügen
Friend	Freund
Request sent	Anfrage gesendet
Add a friend	Einen Freund hinzufügen
Their friend code, for example ABCD-EFGH.	Sein Freundescode, zum Beispiel ABCD-EFGH.
Send request	Anfrage senden
That is not a valid friend code.	Das ist kein gültiger Freundescode.
Your request is waiting for an answer.	Deine Anfrage wartet auf eine Antwort.
Cancel request	Anfrage zurückziehen
Remove	Entfernen
Player	Spieler
If Windows asks whether to allow network access, choose Allow access so other players can connect to you.	Wenn Windows nach Netzwerkzugriff fragt, wähle Zugriff zulassen, damit andere Spieler sich mit dir verbinden können.
Ping: 	Ping: 
Ping: --	Ping: --
Toggle ping display	Ping-Anzeige umschalten
Toggle frame counter	Bildzähler umschalten
Invite a friend	Einen Freund einladen
Invite a friend##invite_picker	Einen Freund einladen##invite_picker
No friends yet. Add them on the launcher's Online page.	Noch keine Freunde. Füge sie auf der Online-Seite des Launchers hinzu.
A  Invite     B  Back	A  Einladen     B  Zurück
Online Match invite##invite_prompt	Einladung zum Online-Match##invite_prompt
 invited you to an Online Match.	 hat dich zu einem Online-Match eingeladen.
Accept	Annehmen
A  Choose     B  Later	A  Wählen     B  Später
A  Select     B  Cancel	A  Wählen     B  Abbrechen
Unlock progress is saved automatically	Der Freischaltfortschritt wird automatisch gespeichert
Achievements##overlay	Erfolge##overlay
B  Back	B  Zurück
Reconnecting	Neu verbinden
Connecting	Verbinden
 · 	 · 
In game · 	Im Spiel · 
Connected · 	Verbunden · 
Connecting · 	Verbinde · 
Offline	Offline
Online Match	Online-Match
In game	Im Spiel
 · v	 · v
Game versions do not match.	Spielversionen stimmen nicht überein.
No player has that friend code.	Kein Spieler hat diesen Freundescode.
That player is not your friend.	Dieser Spieler ist nicht dein Freund.
Your friend is not online.	Dein Freund ist nicht online.
One of you is already in a match.	Einer von euch ist schon in einem Match.
Too many requests. Try again in a moment.	Zu viele Anfragen. Versuche es gleich noch einmal.
The online service needs a different version of the game.	Der Onlinedienst braucht eine andere Spielversion.
The online service did not accept this game.	Der Onlinedienst hat dieses Spiel nicht akzeptiert.
Unable to reach online service.	Onlinedienst nicht erreichbar.
The connection through the online service is not available.	Die Verbindung über den Onlinedienst ist nicht verfügbar.
The online service refused the request (	Der Onlinedienst hat die Anfrage abgelehnt (
Online identity is unavailable.	Die Online-Identität ist nicht verfügbar.
You are now friends.	Ihr seid jetzt Freunde.
Friend request sent.	Freundschaftsanfrage gesendet.
Invite sent to 	Einladung gesendet an 
The match was closed.	Das Match wurde geschlossen.
 wants to be your friend.	 möchte dein Freund sein.
 is now your friend.	 ist jetzt dein Freund.
Create an Online Match first.	Erstelle zuerst ein Online-Match.
Connecting to 	Verbinde mit 
Connected with 	Verbunden mit 
 disconnected.	 hat die Verbindung getrennt.
 left the match.	 hat das Match verlassen.
The connection to 	Die Verbindung zu 
 was lost.	 ging verloren.
SESSION ENDED	SITZUNG BEENDET
NETWORK ERROR	NETZWERKFEHLER
The other player left the lobby.	Der andere Spieler hat die Lobby verlassen.
The online session has ended.	Die Online-Sitzung wurde beendet.
The connection to the other player was lost.	Die Verbindung zum anderen Spieler wurde unterbrochen.
Communication timed out.	Zeitüberschreitung bei der Kommunikation.
Connection lost. Reconnecting...	Verbindung verloren. Verbinde neu...
A selected fighter is unavailable to one of the players.	Ein gewählter Kämpfer ist für einen der Spieler nicht verfügbar.
The match lost synchronization. Please join a new match.	Die Partie ist nicht mehr synchron. Tritt einer neuen Partie bei.
The opponent did not finish connecting.	Der Gegner hat die Verbindung nicht abgeschlossen.
The players could not agree on the fighters or initial match state.	Die Spieler konnten sich nicht auf die Kämpfer oder den Ausgangszustand der Partie einigen.
Not connected to the online service.	Nicht mit dem Onlinedienst verbunden.
That is your own friend code.	Das ist dein eigener Freundescode.
Already friends.	Bereits befreundet.
Friend request already pending.	Freundschaftsanfrage steht bereits aus.
Could not connect to 	Keine Verbindung möglich mit 
: their connection details never arrived.	: die Verbindungsdaten kamen nie an.
: the online service is out of date.	: der Onlinedienst ist veraltet.
: no direct connection between your networks.	: keine direkte Verbindung zwischen euren Netzwerken.
Your friend	Dein Freund
Cannot reach the online service. Check your internet connection.	Der Onlinedienst ist nicht erreichbar. Prüfe deine Internetverbindung.
 Direct peer connectivity will be verified when joining a match.	 Die direkte Verbindung wird beim Beitreten zu einem Match geprüft.
The online service answered unexpectedly.	Der Onlinedienst hat unerwartet geantwortet.
Online service	Onlinedienst
Your online identity could not be created.	Deine Online-Identität konnte nicht erstellt werden.
 ms	 ms
Connected.	Verbunden.
 on UDP port 	 auf UDP-Port 
Direct connections	Direkte Verbindungen
Cannot open UDP port 	UDP-Port kann nicht geöffnet werden: 
. Another program may already be using it, or network security may be blocking it.	. Ein anderes Programm nutzt ihn vielleicht schon, oder die Netzwerksicherheit blockiert ihn.
Not checked.	Nicht geprüft.
May be blocked by your network or firewall	Wird vielleicht von deinem Netzwerk oder deiner Firewall blockiert
UDP endpoint available	UDP-Endpunkt verfügbar
, but your network's NAT type could not be confirmed (only one STUN server answered).	, aber der NAT-Typ deines Netzwerks konnte nicht bestätigt werden (nur ein STUN-Server antwortete).
UDP endpoint available through your router	UDP-Endpunkt über deinen Router verfügbar
Your router may stop some players from connecting to you.	Dein Router hindert manche Spieler vielleicht daran, sich mit dir zu verbinden.
Router configuration	Router-Konfiguration
Another router is in front of yours (often your provider's), so it cannot be opened automatically.	Vor deinem Router steht ein weiterer (oft der deines Anbieters), daher kann er nicht automatisch geöffnet werden.
Automatic setup is not available on your router.	Automatische Einrichtung ist auf deinem Router nicht verfügbar.
Relay	Relay
Available. A match that cannot connect directly connects through the online service.	Verfügbar. Ein Match, das sich nicht direkt verbinden kann, läuft über den Onlinedienst.
Not ready: the online service did not accept this game	Nicht bereit: der Onlinedienst hat dieses Spiel nicht akzeptiert
Not ready: cannot reach the online service	Nicht bereit: Onlinedienst nicht erreichbar
Ready for online play	Bereit für das Online-Spiel
Limited: the multiplayer UDP port could not be opened	Eingeschränkt: der Mehrspieler-UDP-Port konnte nicht geöffnet werden
Probably ready: your network's NAT type could not be fully tested	Wahrscheinlich bereit: der NAT-Typ deines Netzwerks konnte nicht vollständig getestet werden
Limited: direct connections may be blocked by your network	Eingeschränkt: direkte Verbindungen werden vielleicht von deinem Netzwerk blockiert
Limited: some players may not be able to connect to you	Eingeschränkt: manche Spieler können sich vielleicht nicht mit dir verbinden
ONLINE UNAVAILABLE	ONLINE NICHT VERFÜGBAR
Unable to connect to the online service.	Keine Verbindung zum Onlinedienst möglich.
Cannot read the release fixture.	Die Testdatei zur Version kann nicht gelesen werden.
Checking for updates...	Suche nach Updates...
Downloading update...	Update wird heruntergeladen...
The update test checksum is not valid.	Die Test-Prüfsumme des Updates ist ungültig.
The update job contains an invalid path.	Der Update-Auftrag enthält einen ungültigen Pfad.
The update job contains an invalid argument.	Der Update-Auftrag enthält ein ungültiges Argument.
Cannot write the update job.	Der Update-Auftrag kann nicht geschrieben werden.
Cannot read the downloaded update.	Das heruntergeladene Update kann nicht gelesen werden.
The downloaded update is too large.	Das heruntergeladene Update ist zu groß.
Cannot create the update staging folder.	Der Bereitstellungsordner des Updates kann nicht erstellt werden.
The downloaded update is not a valid ZIP archive.	Das heruntergeladene Update ist kein gültiges ZIP-Archiv.
The update archive holds too many files.	Das Update-Archiv enthält zu viele Dateien.
The update archive is damaged.	Das Update-Archiv ist beschädigt.
The update archive holds an entry without a name.	Das Update-Archiv enthält einen Eintrag ohne Namen.
The update archive contains an unsafe path (	Das Update-Archiv enthält einen unsicheren Pfad (
The update archive contains a protected path: 	Das Update-Archiv enthält einen geschützten Pfad: 
The update archive contains the same path twice: 	Das Update-Archiv enthält denselben Pfad zweimal: 
The update archive uses an unsupported entry.	Das Update-Archiv verwendet einen nicht unterstützten Eintrag.
The update archive contains a symbolic link: 	Das Update-Archiv enthält einen symbolischen Link: 
The update archive is too large when unpacked.	Das Update-Archiv ist entpackt zu groß.
The update archive contains a path outside the staging folder.	Das Update-Archiv enthält einen Pfad außerhalb des Bereitstellungsordners.
Cannot write the update file 	Die Update-Datei kann nicht geschrieben werden: 
The update does not contain 	Das Update enthält nicht 
The update staging folder is missing.	Der Bereitstellungsordner des Updates fehlt.
The update staging folder contains a symbolic link.	Der Bereitstellungsordner des Updates enthält einen symbolischen Link.
The update staging folder contains an unsupported file.	Der Bereitstellungsordner des Updates enthält eine nicht unterstützte Datei.
The update staging folder contains an unsafe path (	Der Bereitstellungsordner des Updates enthält einen unsicheren Pfad (
The update staging folder contains a protected path: 	Der Bereitstellungsordner des Updates enthält einen geschützten Pfad: 
The update staging folder is too large.	Der Bereitstellungsordner des Updates ist zu groß.
Cannot read the update staging folder.	Der Bereitstellungsordner des Updates kann nicht gelesen werden.
The update archive is empty.	Das Update-Archiv ist leer.
The updater requires an invalid file: 	Der Updater verlangt eine ungültige Datei: 
The update is missing 	Im Update fehlt 
The update staging folder contains an unsafe path.	Der Bereitstellungsordner des Updates enthält einen unsicheren Pfad.
empty path	leerer Pfad
absolute path	absoluter Pfad
drive-qualified path	Pfad mit Laufwerksangabe
path too long	Pfad zu lang
empty path segment	leerer Pfadabschnitt
path traversal	Pfad verlässt den Ordner
path segment too long	Pfadabschnitt zu lang
invalid character in path	ungültiges Zeichen im Pfad
invalid path segment ending	ungültiges Ende eines Pfadabschnitts
reserved path name	reservierter Pfadname
Cannot read 	Kann nicht lesen: 
unexpected text after the JSON value	unerwarteter Text nach dem JSON-Wert
unexpected end of JSON	unerwartetes Ende des JSON
invalid JSON literal	ungültiges JSON-Literal
JSON nesting is too deep	JSON zu tief verschachtelt
expected ':' after a JSON object key	':' nach einem JSON-Objektschlüssel erwartet
duplicate JSON object key	doppelter JSON-Objektschlüssel
expected ',' or '}' in a JSON object	',' oder '}' in einem JSON-Objekt erwartet
expected ',' or ']' in a JSON array	',' oder ']' in einem JSON-Array erwartet
expected a JSON string	JSON-Zeichenkette erwartet
invalid UTF-8 in a JSON string	ungültiges UTF-8 in einer JSON-Zeichenkette
control character in a JSON string	Steuerzeichen in einer JSON-Zeichenkette
unfinished escape in a JSON string	unvollständiges Escape in einer JSON-Zeichenkette
unpaired high surrogate in a JSON string	einzelnes hohes Surrogat in einer JSON-Zeichenkette
invalid low surrogate in a JSON string	ungültiges niedriges Surrogat in einer JSON-Zeichenkette
unpaired low surrogate in a JSON string	einzelnes niedriges Surrogat in einer JSON-Zeichenkette
invalid escape in a JSON string	ungültiges Escape in einer JSON-Zeichenkette
unfinished JSON string	unvollständige JSON-Zeichenkette
unfinished unicode escape in a JSON string	unvollständiges Unicode-Escape in einer JSON-Zeichenkette
invalid unicode escape in a JSON string	ungültiges Unicode-Escape in einer JSON-Zeichenkette
invalid JSON number	ungültige JSON-Zahl
Online Match invite	Einladung zum Online-Match
Lobby chat	Lobby-Chat
Waiting for an opponent.	Warte auf einen Gegner.
Mute opponent	Gegner stummschalten
Wait a moment before sending another message.	Warte kurz, bevor du eine weitere Nachricht sendest.
Enter a single line of text.	Gib eine einzelne Textzeile ein.
Message could not be sent.	Die Nachricht konnte nicht gesendet werden.
System default	Systemstandard
Lobby voice	Lobby-Sprachchat
Voice is unavailable in this lobby.	Sprachchat ist in dieser Lobby nicht verfügbar.
Enable voice	Sprachchat aktivieren
Connecting to voice...	Verbinde Sprachchat...
Voice connection failed. Turn voice off and on to retry.	Sprachverbindung fehlgeschlagen. Schalte den Sprachchat aus und wieder ein, um es erneut zu versuchen.
Hold F8 to talk.	Halte F8 zum Sprechen.
Voice volume	Sprachlautstärke
Microphone	Mikrofon
Audio output	Audioausgabe
Voice settings - F9	Spracheinstellungen - F9
is speaking	spricht
Microphone on	Mikrofon an
New lobby message - F7	Neue Lobby-Nachricht - F7
Error reading entries.	Fehler beim Lesen der Einträge.
Vanquish the Computer	Vanquish the Computer
Beat Arcade Mode.	Beat Arcade Mode.
Sheng Long is in Another Castle	Sheng Long is in Another Castle
Beat Akuma in Arcade Mode.	Beat Akuma in Arcade Mode.
Here Comes A New Challenger	Here Comes A New Challenger
Played 5 Ranked Matches online.	Played 5 Ranked Matches online.
Play 5 Ranked Matches online.	Play 5 Ranked Matches online.
SF 20th Anniversary!	SF 20th Anniversary!
Won 20 Ranked Matches Online.	Won 20 Ranked Matches Online.
Win 20 Ranked Matches Online.	Win 20 Ranked Matches Online.
Playing To Win	Playing To Win
Won 100 Ranked Matches Online.	Won 100 Ranked Matches Online.
Win 100 Ranked Matches Online.	Win 100 Ranked Matches Online.
Master of All Things	Master of All Things
Won With Every Character in an Online Ranked Match.	Won With Every Character in an Online Ranked Match.
Win With Every Character in an Online Ranked Match.	Win With Every Character in an Online Ranked Match.
Training for Perfection	Training for Perfection
5 Perfect Rounds in Arcade Mode (Any Difficulty Level, no challengers)	5 Perfect Rounds in Arcade Mode (Any Difficulty Level, no challengers)
Throwing is Cheap	Throwing is Cheap
Threw your Opponent ten times in a single game.	Threw your Opponent ten times in a single game.
Throw your Opponent ten times in a single game.	Throw your Opponent ten times in a single game.
Super Finisher	Super Finisher
Got one Super Finish in Arcade Mode.	Got one Super Finish in Arcade Mode.
Get one Super Finish in Arcade Mode.	Get one Super Finish in Arcade Mode.
Blinding Speed	Blinding Speed
Defeated an opponent in under 15 seconds in single player arcade mode.	Defeated an opponent in under 15 seconds in single player arcade mode.
Defeat an opponent in under 15 seconds in single player arcade mode.	Defeat an opponent in under 15 seconds in single player arcade mode.
Combomaniac	Combomaniac
Performed a combo of 7 hits or more.	Performed a combo of 7 hits or more.
Perform a combo of 7 hits or more.	Perform a combo of 7 hits or more.
Sagat's Scar	Sagat's Scar
Defeated Sagat with Ryu's fierce shoryuken.	Defeated Sagat with Ryu's fierce shoryuken.
Defeat Sagat with Ryu's fierce shoryuken.	Defeat Sagat with Ryu's fierce shoryuken.
Achievement Unlocked	Erfolg freigeschaltet
Bug Report	Fehlerbericht
Size	Größe
Last written	Zuletzt geschrieben
View selected log	Gewähltes Protokoll ansehen
This report is no longer available online.	Dieser Bericht ist online nicht mehr verfügbar.
Report a problem and send it with one game log.	Melde ein Problem und sende es mit einem Spielprotokoll.
No personal user data is intentionally included.	Persönliche Benutzerdaten werden nicht absichtlich mitgesendet.
Before anything is sent, the launcher takes addresses, user and computer names, private folders, passwords, online secrets and other players' details out of the selected log. Automatic filtering cannot promise to catch everything, so open the preview if you want to check what goes out.	Vor dem Senden entfernt der Launcher Adressen, Benutzer- und Computernamen, private Ordner, Passwörter, Online-Geheimnisse und Daten anderer Spieler aus dem gewählten Protokoll. Automatisches Filtern kann nicht alles garantieren, öffne also die Vorschau, wenn du prüfen willst, was gesendet wird.
The online service you use cannot take reports yet, so this version cannot send one.	Dein Onlinedienst nimmt noch keine Berichte an, daher kann diese Version keine senden.
A report has an update	Ein Bericht wurde aktualisiert
Its status changed since you last looked.	Sein Status hat sich seit deinem letzten Besuch geändert.
Show	Anzeigen
1. Report the problem	1. Problem melden
2. Choose one game log	2. Ein Spielprotokoll wählen
3. Preview what will be sent	3. Vorschau des Gesendeten
4. Send	4. Senden
Please describe the problem, minimum 10 characters	Beschreibe das Problem, mindestens 10 Zeichen
What were you doing, what went wrong, and does it happen every time?	Was hast du gemacht, was ging schief, und passiert es jedes Mal?
No game log is available yet, so a report cannot be sent. Start the game once and try again. With Detailed logging off on the About page, only sessions that crashed keep a log.	Noch kein Spielprotokoll vorhanden, daher kann kein Bericht gesendet werden. Starte das Spiel einmal und versuche es erneut. Mit ausgeschalteten ausführlichen Protokollen auf der Info-Seite behalten nur abgestürzte Sitzungen ein Protokoll.
There is no game log to send.	Es gibt kein Spielprotokoll zum Senden.
The newest logs of the game, most recent first. Only the one you choose is sent.	Die neuesten Protokolle des Spiels, die jüngsten zuerst. Nur das gewählte wird gesendet.
Current session	Aktuelle Sitzung
Last gameplay	Letzte Spielsitzung
Gameplay session	Spielsitzung
Launcher only	Nur Launcher
Send this log	Dieses Protokoll senden
That log could not be read. Choose another one and try again.	Dieses Protokoll konnte nicht gelesen werden. Wähle ein anderes und versuche es erneut.
Selected log	Gewähltes Protokoll
Preview	Vorschau
Shows exactly what will be sent, after the privacy filter.	Zeigt genau, was nach dem Datenschutzfilter gesendet wird.
Open preview	Vorschau öffnen
Close preview	Vorschau schließen
Send report	Bericht senden
Sends the selected log after the privacy filter is applied.	Sendet das gewählte Protokoll nach Anwendung des Datenschutzfilters.
Sending...	Wird gesendet...
Sending your report...	Dein Bericht wird gesendet...
This takes a few seconds.	Das dauert ein paar Sekunden.
Report sent successfully	Bericht erfolgreich gesendet
Report ID:	Berichts-ID:
Copy report ID	Berichts-ID kopieren
Report ID copied.	Berichts-ID kopiert.
The report was sent, but it could not be added to My reports on this PC.	Der Bericht wurde gesendet, konnte aber nicht zu Meine Berichte auf diesem PC hinzugefügt werden.
Too many reports were sent recently	Zu viele Berichte in letzter Zeit gesendet
Daily report limit reached	Tageslimit für Berichte erreicht
Please try again later	Bitte versuche es später erneut
Cannot reach the online service	Onlinedienst nicht erreichbar
Check your connection and press Send report again; your text is kept.	Prüfe deine Verbindung und drücke erneut Bericht senden; dein Text bleibt erhalten.
The report was not accepted	Der Bericht wurde nicht angenommen
Change the description or choose another log, then send it again.	Ändere die Beschreibung oder wähle ein anderes Protokoll und sende erneut.
The online service cannot take reports yet	Der Onlinedienst nimmt noch keine Berichte an
Direct reports need a newer online service. Your text is kept; try again after the service is updated.	Direkte Berichte brauchen einen neueren Onlinedienst. Dein Text bleibt erhalten; versuche es nach dem Update des Dienstes erneut.
The online service could not take the report	Der Onlinedienst konnte den Bericht nicht annehmen
This is not your fault. Try again in a few minutes; your text is kept.	Das ist nicht deine Schuld. Versuche es in ein paar Minuten erneut; dein Text bleibt erhalten.
Description	Beschreibung
Game image	Spielabbild
Platform	Plattform
Operating system	Betriebssystem
Runtime	Laufzeit
Log shortened to its end	Protokoll auf sein Ende gekürzt
Log after privacy filtering	Protokoll nach dem Datenschutzfilter
My reports	Meine Berichte
No reports sent from this PC	Keine Berichte von diesem PC gesendet
Only reports sent from this PC are listed here.	Hier stehen nur Berichte, die von diesem PC gesendet wurden.
Checking...	Prüfe...
Refresh	Aktualisieren
Could not check for updates. The last known status is shown.	Updates konnten nicht abgefragt werden. Der letzte bekannte Status wird angezeigt.
The online service cannot update report statuses yet.	Der Onlinedienst kann den Status von Berichten noch nicht aktualisieren.
Updated	Aktualisiert
Hide details	Details ausblenden
View details	Details ansehen
Report ID	Berichts-ID
Submitted	Gesendet
Status	Status
Status updated	Status aktualisiert
Fixed in version	Behoben in Version
Message from developer	Nachricht vom Entwickler
New reply	Neue Antwort
A report has a new reply	Ein Bericht hat eine neue Antwort
The developer replied to one of your reports.	Der Entwickler hat auf einen deiner Berichte geantwortet.
Loading...	Lädt...
Hide report	Bericht ausblenden
What was sent	Was gesendet wurde
Could not load the report. Try again in a moment.	Der Bericht konnte nicht geladen werden. Versuche es gleich noch einmal.
Remove from this PC	Von diesem PC entfernen
Removes it from this list only. The report stays with the developer.	Entfernt ihn nur aus dieser Liste. Der Bericht bleibt beim Entwickler.
Remove this report from this PC?	Diesen Bericht von diesem PC entfernen?
Open	Offen
Investigating	Wird untersucht
Fixed	Behoben
Cannot reproduce	Nicht reproduzierbar
Duplicate	Duplikat
Not a bug	Kein Fehler
Closed	Geschlossen
Tournament	Turnier
Tournament invite	Turniereinladung
 invited you to a tournament.	 hat dich zu einem Turnier eingeladen.
Tournament requires an Epic sign-in.	Das Turnier erfordert eine Epic-Anmeldung.
Single elimination · First to 2 wins	K.-o.-System · Wer zuerst 2 Siege hat
Create 4-player tournament	Turnier für 4 Spieler erstellen
Create 8-player tournament	Turnier für 8 Spieler erstellen
Connecting to Epic…	Verbinde mit Epic…
Leave tournament	Turnier verlassen
The lobby must be full to start.	Die Lobby muss voll sein, um zu starten.
Withdraw before leaving an active tournament.	Gib auf, bevor du ein laufendes Turnier verlässt.
Waiting to update the bracket.	Warte auf die Aktualisierung des Turnierbaums.
That player is still connected.	Dieser Spieler ist noch verbunden.
Tournament lobby closed.	Turnier-Lobby geschlossen.
Start tournament	Turnier starten
Invite friends	Freunde einladen
Final	Finale
Semifinals	Halbfinale
Quarterfinals	Viertelfinale
Conflicting results	Widersprüchliche Ergebnisse
Confrontation interrupted	Begegnung unterbrochen
Forfeit	Aufgabe
Champion	Champion
Ready for confrontation	Bereit für die Begegnung
Play confrontation	Begegnung spielen
Open Multiplayer > Tournament to start your confrontation.	Öffne Mehrspieler > Turnier, um deine Begegnung zu starten.
Withdraw	Aufgeben
Download size: 	Downloadgröße: 
What's new	Neuerungen
Updates	Updates
Automatic updates	Automatische Updates
Checks for a new version when the launcher opens and downloads it. It is installed only when you restart to update, never during a match.	Sucht beim Öffnen des Launchers nach einer neuen Version und lädt sie herunter. Installiert wird sie nur, wenn du zum Aktualisieren neu startest, nie während eines Matches.
Installed version	Installierte Version
Available version	Verfügbare Version
Update channel	Update-Kanal
Update status	Update-Status
Check for updates	Nach Updates suchen
Looks for a new version now.	Sucht jetzt nach einer neuen Version.
Check now	Jetzt suchen
Updates are not set up in this build.	Updates sind in dieser Version nicht eingerichtet.
You have the latest version.	Du hast die neueste Version.
Not checked yet.	Noch nicht geprüft.
Automatic updates are off.	Automatische Updates sind aus.
This version changes online play: you meet online only players on the same version.	Diese Version ändert das Online-Spiel: du triffst online nur Spieler mit derselben Version.
 with Title Update #1 (	 mit Title Update #1 (
This port requires your own Super Street Fighter II Turbo HD Remix Xbox Live Arcade game package, installed with Install Game, and its Title Update #1, installed with Install Title Update.	Diese Portierung benötigt dein eigenes Xbox-Live-Arcade-Spielpaket von Super Street Fighter II Turbo HD Remix, installiert mit Spiel installieren, und dessen Title Update #1, installiert mit Title Update installieren.
HD Remix Enhanced plays with Title Update #1 (	HD Remix Enhanced läuft mit Title Update #1 (
). Click Install Title Update and select its package.	). Klicke auf Title Update installieren und wähle sein Paket.
Title Update #1 needed	Title Update #1 benötigt
Install Title Update #1 to play · GAME VER 	Installiere Title Update #1, um zu spielen · GAME VER 
Install the game package and Title Update #1 to play.	Installiere das Spielpaket und Title Update #1, um zu spielen.
Done.	Fertig.
Nobody found with that name.	Niemand mit diesem Namen gefunden.
That is you.	Das bist du.
Create an Online Match room first.	Erstelle zuerst einen Online-Match-Raum.
That room is no longer open.	Dieser Raum ist nicht mehr offen.
Not available right now.	Gerade nicht verfügbar.
Friend requests are managed in the Epic Games launcher.	Freundschaftsanfragen werden im Epic Games Launcher verwaltet.
Casual rooms	Freie Lobbys
Capacity	Kapazität
Private room	Private Lobby
Create room	Lobby erstellen
Room	Lobby
Enter queue	Warteschlange beitreten
Leave queue	Warteschlange verlassen
Leave room	Lobby verlassen
Rejoin queue after losing	Nach Niederlage erneut anstellen
Assign fighters	Kämpfer zuweisen
Watching	Zuschauer
In queue	In der Warteschlange
Fighting	Im Kampf
Waiting for challenger	Wartet auf Herausforderer
Epic player	Epic-Spieler
Speaking	Spricht
Volume	Lautstärke
Epic player found.	Epic-Spieler gefunden.
Wait a moment before searching again.	Warte einen Moment, bevor du erneut suchst.
Epic player search is unavailable.	Die Epic-Spielersuche ist nicht verfügbar.
Exact Epic display name	Exakter Epic-Anzeigename
Search	Suchen
Epic friendship help	Hilfe zu Epic-Freunden
Manage friendships and pending requests in the Epic Games Mobile App or the Epic Games Launcher on Windows.	Verwalte Freunde und offene Anfragen in der Epic Games Mobile App oder im Epic Games Launcher unter Windows.
Epic could not do that.	Epic konnte das nicht ausführen.
No friends yet. Add them from the Friends list (F6).	Noch keine Freunde. Füge sie über die Freundesliste (F6) hinzu.
Players	Spieler
Epic Social Overlay	Epic-Social-Overlay
Invite	Einladen
Retry	Erneut versuchen
Friends are available with Online play on and an Epic account that shares its friends list.	Freunde sind verfügbar, wenn Online-Spiel an ist und dein Epic-Konto seine Freundesliste teilt.
wants to be your friend	möchte dein Freund sein
request sent	Anfrage gesendet
No friends yet.	Noch keine Freunde.
B  Close	B  Schließen
Opponent	Gegner
Send	Senden
Mute	Stumm
CPU opponent colors	Farben des CPU-Gegners
Changes the CPU's colors in offline matches.	Ändert die Farben der CPU in Offline-Matches.
HD Remix Default	HD-Remix-Standard
Classic SFII Colors	Klassische SFII-Farben
Random Colors	Zufällige Farben
Epic account	Epic-Konto
Not signed in. The Epic sign-in page opens when you play with Online play on.	Nicht angemeldet. Die Epic-Anmeldeseite öffnet sich, wenn du mit aktiviertem Online-Spiel spielst.
Switch account	Konto wechseln
The Epic sign-in page opens the next time you play, to choose another account.	Die Epic-Anmeldeseite öffnet sich beim nächsten Spielen, um ein anderes Konto zu wählen.
Choose the account on the Epic sign-in page when you press Play.	Wähle das Konto auf der Epic-Anmeldeseite, wenn du Spielen drückst.
Sign out	Abmelden
Sign out of your Epic account on this PC?	Auf diesem PC von deinem Epic-Konto abmelden?
Signed out. The next online start asks for an Epic account.	Abgemeldet. Der nächste Online-Start fragt nach einem Epic-Konto.
Could not save the sign-out. Check that the user data folder can be written.	Die Abmeldung konnte nicht gespeichert werden. Prüfe, ob der Benutzerdatenordner beschreibbar ist.
Connection profile	Verbindungsprofil
Used when you create the match; the other player gets the same. Competitive: delay 1, rollback 8. Balanced: delay 2, rollback 8. High Latency: delay 3, rollback 12, for distant players.	Wird beim Erstellen des Matches verwendet; der andere Spieler bekommt dasselbe. Competitive: Delay 1, Rollback 8. Balanced: Delay 2, Rollback 8. High Latency: Delay 3, Rollback 12, für weit entfernte Spieler.
Competitive	Competitive
Balanced	Balanced
High Latency	High Latency
Input delay (this PC)	Eingabeverzögerung (dieser PC)
Competitive only. 0 answers sooner and corrects more often; the profile's own value is 1.	Nur Competitive. 0 reagiert früher und korrigiert öfter; der Profilwert ist 1.
Profile (1)	Profil (1)
Connection route	Verbindungsweg
Auto connects directly when both networks allow it and through Epic's relay otherwise. Direct and Relay force one of them; both players should choose the same.	Auto verbindet direkt, wenn beide Netzwerke es erlauben, sonst über das Relay von Epic. Direct und Relay erzwingen eines davon; beide Spieler sollten dasselbe wählen.
Auto	Auto
Direct	Direct
Voice chat	Sprachchat
Lets lobbies offer voice. In a lobby, F9 turns your voice on and picks the microphone, output and volume; hold F8 to talk.	Erlaubt Lobbys, Sprachchat anzubieten. In einer Lobby schaltet F9 deine Stimme ein und wählt Mikrofon, Ausgabe und Lautstärke; halte F8 zum Sprechen.
Friends and invites	Freunde und Einladungen
In game: Shift+F3 opens the Epic overlay, F6 the friends list and invites, F7 the lobby chat and F9 voice.	Im Spiel: Umschalt+F3 öffnet das Epic-Overlay, F6 die Freundesliste und Einladungen, F7 den Lobby-Chat und F9 den Sprachchat.
In game: F6 opens the friends list and invites, F7 the lobby chat and F9 voice.	Im Spiel: F6 öffnet die Freundesliste und Einladungen, F7 den Lobby-Chat und F9 den Sprachchat.
Online play signs in with your Epic Games account and remembers it. Only your Epic display name is shown to other players.	Das Online-Spiel meldet sich mit deinem Epic-Games-Konto an und merkt es sich. Anderen Spielern wird nur dein Epic-Anzeigename gezeigt.
Repair available	Reparatur verfügbar
 will be installed again.	 wird erneut installiert.
REPAIR NOW	JETZT REPARIEREN
Check installation	Installation prüfen
Compares the port's files with the list its package installed.	Vergleicht die Dateien der Portierung mit der Liste, die ihr Paket installiert hat.
Check files	Dateien prüfen
Installation	Installation
Repair installation	Installation reparieren
Downloads this version again and replaces the port's files. Saves, settings, the Epic sign-in and the game files are kept.	Lädt diese Version erneut herunter und ersetzt die Dateien der Portierung. Spielstände, Einstellungen, die Epic-Anmeldung und die Spieldateien bleiben erhalten.
Repair	Reparieren
This copy has no file list to check (a development build or an AppImage).	Diese Kopie hat keine Dateiliste zum Prüfen (Entwicklerversion oder AppImage).
The file list could not be read.	Die Dateiliste konnte nicht gelesen werden.
 files checked: all intact.	 Dateien geprüft: alle intakt.
 of 	 von 
 files missing or damaged: 	 Dateien fehlen oder sind beschädigt: 
RecompLauncher installs the updates of this copy.	RecompLauncher installiert die Updates dieser Kopie.
Credits	Mitwirkende
Special Thanks	Besonderer Dank
Thank you for the original native recompilation that laid the foundation for this project.	Vielen Dank für die ursprüngliche native Neukompilierung, die den Grundstein für dieses Projekt gelegt hat.
Thank you for GGPO-Next and its contribution to rollback netcode and cross-platform online play.	Vielen Dank für GGPO-Next und seinen Beitrag zum Rollback-Netcode und zum plattformübergreifenden Online-Spiel.
HD Remix Enhanced	HD Remix Enhanced
BTr-RJ	BTr-RJ
Saulob	Saulob
Rollback netcode	Rollback-Netcode
GGPO-Next 1.1.0 by irregularthanis	GGPO-Next 1.1.0 von irregularthanis
Original GGPO	Originales GGPO
Tony Cannon, GroundStorm Studios	Tony Cannon, GroundStorm Studios
Recompiler and runtime	Recompiler und Laufzeit
ReXGlue SDK	ReXGlue SDK
Launcher interface	Launcher-Oberfläche
TRG Launcher by TekRantGaming	TRG Launcher von TekRantGaming
Online services	Onlinedienste
Epic Online Services	Epic Online Services
Install manifest	Installationsmanifest
RecompLauncher SDK	RecompLauncher SDK
Release and online patterns	Release- und Online-Muster
RedBaron_Recomp by BTr-RJ	RedBaron_Recomp von BTr-RJ
Super Street Fighter II Turbo HD Remix © Capcom	Super Street Fighter II Turbo HD Remix © Capcom
An unofficial fan project, not affiliated with or endorsed by Capcom or Epic Games. Street Fighter is a trademark of Capcom; Epic Online Services is a trademark of Epic Games, Inc. The licenses of the included libraries are in the licenses folder.	Ein inoffizielles Fanprojekt, weder mit Capcom oder Epic Games verbunden noch von ihnen unterstützt. Street Fighter ist eine Marke von Capcom; Epic Online Services ist eine Marke von Epic Games, Inc. Die Lizenzen der enthaltenen Bibliotheken liegen im Ordner licenses.
github.com/irregularthanis/ggpo-next	github.com/irregularthanis/ggpo-next
github.com/BTr-RJ/HDRemixEnhanced	github.com/BTr-RJ/HDRemixEnhanced
Original code (GPL-2.0)	Originalcode (GPL-2.0)
HD Remix Enhanced runs Super Street Fighter II Turbo HD Remix for Xbox Live Arcade natively on PC, with rollback online play. No game code or assets are included: the game runs from your own game files.	HD Remix Enhanced führt Super Street Fighter II Turbo HD Remix für Xbox Live Arcade nativ auf dem PC aus, mit Rollback-Online-Spiel. Kein Spielcode und keine Spielinhalte sind enthalten: das Spiel läuft mit deinen eigenen Spieldateien.
Language	Sprache
Game Language	Spielsprache
Launcher Language	Launcher-Sprache
The language of the game and of the online overlays while you play. Applied when the game starts.	Die Sprache des Spiels und der Online-Overlays während des Spiels. Wird beim Spielstart übernommen.
The language of the launcher, the installer and the updater. Applied at once.	Die Sprache des Launchers, des Installationsprogramms und des Updaters. Wird sofort übernommen.
Turn on Ranked and Online Match, and the in-game ping readout.	Schalte Ranglisten-Matches und Online-Match ein, und die Ping-Anzeige im Spiel.
Start playing.	Spiel starten.
Install, verify or repair your game files.	Spieldateien installieren, prüfen oder reparieren.
The game files are not ready: see Installation.	Die Spieldateien sind noch nicht bereit. Siehe Installation.
Original Game Package	Originales Spielpaket
Required for a new installation.	Für eine Neuinstallation erforderlich.
Title Update	Titel-Update
Supply your own copy of Title Update #1 (0.0.2.3) if it is missing or damaged.	Wähle deine Kopie von Titel-Update Nr. 1 (0.0.2.3), wenn es fehlt oder beschädigt ist.
Title Update #1 is required to play offline and online.	Titel-Update Nr. 1 ist für Offline- und Online-Spiele erforderlich.
Install or repair	Installieren oder reparieren
Validate installation	Installation prüfen
Choose file	Datei wählen
Change file	Datei wechseln
Clear selection	Auswahl löschen
Game files verified	Spieldateien geprüft
Select your Original Game Package to install or repair the game files.	Wähle dein originales Spielpaket zur Installation oder Reparatur aus.
Title Update #1 required	Titel-Update Nr. 1 erforderlich
Select your Title Update #1 package (0.0.2.3).	Wähle dein Paket für Titel-Update Nr. 1 (0.0.2.3).
Compiling update locally	Update wird lokal erstellt
ONLINE	ONLINE
GRAPHICS	GRAFIK
CONTROLS	STEUERUNG
AUDIO & VOICE	TON & SPRACHE
ENHANCED	ERWEITERUNGEN
INSTALLATION	INSTALLATION
UPDATES	UPDATES
ABOUT	INFO
Audio & Voice	Ton und Sprache
Enhanced	Erweiterungen
LB/RB  Sections     Up/Down  Focus     A  Select     Esc  Back	LB/RB  Bereiche     Up/Down  Fokus     A  Wählen     Esc  Zurück
Not connected	Nicht verbunden
Open installation	Installation öffnen
Set up game	Spiel einrichten
Update settings	Update-Einstellungen
Installation mode and storage	Installation und Speicher
Back to installation	Zurück zur Installation
Portable installation	Portable Installation
Standard installation	Standardinstallation
Open installation folder	Installationsordner öffnen
Requires MSVC x64, Windows SDK 26100, LLVM 20, CMake and Ninja.	Erfordert MSVC x64, Windows SDK 26100, LLVM 20, CMake und Ninja.
Open HDRemixEnhanced.exe from the ZIP to change installation mode.	Zum Moduswechsel HDRemixEnhanced.exe aus dem entpackten ZIP öffnen.
Choose portable folder	Portablen Ordner wählen
Available space	Freier Speicher
Destination already exists. No files were replaced.	Ziel vorhanden. Keine Dateien ersetzt.
This folder is not writable.	Ordner nicht beschreibbar.
Copy installed game, saves and settings	Spiel, Spielstände und Einstellungen kopieren
The original installation stays in place.	Die ursprüngliche Installation bleibt erhalten.
Copy and restart	Kopieren und neu starten
Create and restart	Erstellen und neu starten
Verifying files	Dateien werden geprüft
Storage	Speicher
Measuring files...	Größe wird berechnet…
Game and runtime	Spiel und Laufzeitdateien
Build tools	Buildwerkzeuge
Temporary update files	Temporäre Updatedateien
Reusable caches	Wiederverwendbare Caches
Installation and session logs	Installations- und Sitzungsprotokolle
Recoverable	Freigebbarer Speicher
Only installation logs over 30 days old are removed. Reusable caches stay.	Nur Installationsprotokolle über 30 Tage werden gelöscht. Caches bleiben erhalten.
Clean old logs	Alte Protokolle löschen
Not enough free disk space.	Nicht genug Speicherplatz.
Choose a different folder.	Anderen Ordner wählen.
Copy failed. Check permissions, free space and path length.	Kopieren fehlgeschlagen. Rechte, Speicher und Pfadlänge prüfen.
File verification failed.	Dateiprüfung fehlgeschlagen.
Copy cancelled.	Kopieren abgebrochen.
Cannot copy links or inaccessible files.	Links oder unzugängliche Dateien können nicht kopiert werden.
No installed runtime to copy.	Keine Installation zum Kopieren.
Installation status	Installationsstatus
Checks the installed game files and reuses verified files.	Prüft die installierten Spieldateien und verwendet bestätigte Dateien erneut.
No file selected	Keine Datei ausgewählt
Soundtrack changes apply the next time you start the game.	Änderungen am Soundtrack gelten ab dem nächsten Spielstart.
Create pack	Paket erstellen
Create and select	Erstellen und auswählen
Edit pack	Paket bearbeiten
Close editor	Editor schließen
Pack name	Paketname
Rename pack	Paket umbenennen
Delete pack	Paket löschen
Delete this pack and its audio?	Dieses Paket samt Audiodateien löschen?
Export ZIP	ZIP exportieren
Open exports folder	Exportordner öffnen
ZIP saved in custom_music/exports.	ZIP in custom_music/exports gespeichert.
Replace track	Titel ersetzen
Restore original track	Originaltitel wiederherstellen
Track volume	Titellautstärke
Loop start (ms)	Schleifenstart (ms)
Loop end (ms)	Schleifenende (ms)
Set both to zero to loop the whole file.	Für die ganze Datei beide Werte auf null setzen.
Invalid loop	Ungültige Schleife
Stop preview	Vorschau stoppen
Save track	Titel speichern
Track saved.	Titel gespeichert.
Pack saved.	Paket gespeichert.
Pack removed.	Paket entfernt.
Saved	Gespeichert
Custom	Angepasst
track	Titel
Character select	Charakterauswahl
Fight intro	Kampfbeginn
Results	Ergebnisse
Title / menus / lobby	Titel / Menüs / Lobby
Training	Training
Build files	Build-Dateien
Installation data	Installationsdaten
Generated code	Generierter Code
Intermediate files	Zwischendateien
Refresh storage	Neu messen
Include build tools	Build-Werkzeuge einschließen
Repair or updates may download the tools again.	Reparaturen oder Updates können die Werkzeuge erneut herunterladen.
The next build will regenerate these files. Your game and saves stay installed.	Der nächste Build erstellt diese Dateien neu. Spiel und Spielstände bleiben erhalten.
Shared files are excluded from the estimate.	Gemeinsam genutzte Dateien sind nicht mitgerechnet.
Confirm cleanup	Bereinigung bestätigen
Clean build files	Build-Dateien bereinigen
Cleanup complete.	Bereinigung abgeschlossen.
Some files are in use. Close the game and try again.	Dateien werden verwendet. Spiel schließen und erneut versuchen.
Working...	In Bearbeitung...
Ready	Bereit
Unavailable	Nicht verfügbar
Invalid file	Ungültige Datei
Missing	Fehlt
Open character folder	Charakterordner öffnen
Import character files	Charakterdateien importieren
Enable Evil Ryu	Evil Ryu aktivieren
Enable Violent Ken	Violent Ken aktivieren
When available	Wenn verfügbar
Use a local v0.4.0 ZIP	Lokale ZIP-Datei der v0.4.0 verwenden
Character repair failed. Reinstall the official package. See About > Diagnostics.	Charakterreparatur fehlgeschlagen. Installiere das offizielle Paket erneut. Siehe Info > Diagnose.
Check character files	Charakterdateien prüfen
Copy your required character files here. Enabling the option alone does not install them.	Erforderliche Charakterdateien hierher kopieren. Die Option installiert keine Dateien.
Online play requires compatible files on both sides.	Online brauchen beide Spieler kompatible Dateien.
Off discards normal session logs. Crash, setup and update reports may remain.	Bei Aus werden normale Sitzungsprotokolle verworfen. Fehler-, Installations- und Updateberichte können erhalten bleiben.
The last launch did not finish. Try Play or repair the installation.	Der letzte Start war unvollständig. Erneut starten oder Installation reparieren.
Open Marquee once with --ssf2t_show_launcher=true.	Marquee einmal mit --ssf2t_show_launcher=true öffnen.
bgm_03 (low health)	bgm_03 (wenig Energie)
bgm_05 (low health)	bgm_05 (wenig Energie)
bgm_07 (low health)	bgm_07 (wenig Energie)
bgm_13 (low health)	bgm_13 (wenig Energie)
Classic Arcade player color	Spielerfarbe im Classic Arcade
Use the classic color for your fighter in Classic Arcade.	Verwende die klassische Farbe deines Kämpfers im Classic Arcade.
File logging	Dateiprotokollierung
Essential	Wesentlich
Detailed	Ausführlich
Applies on next launch.	Wirksam ab dem nächsten Start.
Off writes no project logs. The system may keep its own reports.	Aus verhindert Projektprotokolle. Das System kann eigene Berichte speichern.
Essential keeps failures and setup reports. Detailed also keeps session logs.	Wesentlich speichert Fehler- und Installationsberichte. Ausführlich speichert auch Sitzungsprotokolle.
Custom Soundtrack	Eigener Soundtrack
Custom Music	Eigene Musik
Soundtrack Pack	Musikpaket
Original Soundtrack	Originalmusik
Import Soundtrack Pack	Musikpaket importieren
Open Soundtrack Packs Folder	Musikordner öffnen
Refresh Soundtrack Packs	Musikpakete aktualisieren
Invalid soundtrack pack	Ungültiges Musikpaket
Replace soundtrack pack?	Musikpaket ersetzen?
Music volume	Musiklautstärke
tracks	Titel
Game audio	Spielton
Adjust music and sound effects in the game's options.	Stelle Musik und Soundeffekte in den Spieloptionen ein.
Choose the microphone and speakers in the voice panel during an online session.	Wähle Mikrofon und Lautsprecher im Sprachmenü während einer Online-Sitzung.
Version status	Versionsstatus
View release	Version anzeigen
Repair and recovery	Reparatur und Wiederherstellung
Akuma, Evil Ryu and Violent Ken are in an Online Match only when both players have them on. Turn them on in Enhanced.	Akuma, Evil Ryu und Violent Ken sind im Online-Match nur verfügbar, wenn beide Spieler sie unter Erweiterungen aktiviert haben.
Mute game audio	Spielton stummschalten
Silence the game without changing voice chat.	Schaltet den Spielton stumm, ohne den Sprachchat zu ändern.
Save States	Spielzustände
Quick Save	Schnellspeichern
Quick Load	Schnellladen
Slot %d	Speicherplatz %d
Empty	Leer
Invalid state	Ungültiger Spielzustand
Load	Laden
Cancel loading	Laden abbrechen
Stage %d - Campaign %d - Difficulty %d	Stage %d - Kampagne %d - Schwierigkeit %d
Arcade only.	Nur Arcade.
Loading state...	Spielzustand wird geladen...
Could not initialize the saved fight resources.	Die Ressourcen des gespeicherten Kampfes konnten nicht geladen werden.
Could not restore the saved fight state.	Der gespeicherte Kampf konnte nicht wiederhergestellt werden.
Offline Arcade: F4 opens slots. Back + Start opens slots with a controller.	Offline-Arcade: F4 öffnet die Speicherplätze. Am Controller: Back + Start.
Open the save-state slots.	Öffnet die Speicherplätze für Spielzustände.
Saves to the Quick Save slot.	Speichert im Schnellspeicherplatz.
Loads the Quick Save slot. Disabled online.	Lädt den Schnellspeicherplatz. Online deaktiviert.
Save States are available in Arcade.	Spielzustände sind im Arcade-Modus verfügbar.
Arcade campaign recording started.	Aufzeichnung der Arcade-Kampagne gestartet.
Saving state...	Spielzustand wird gespeichert...
State saved.	Spielzustand gespeichert.
Reading state...	Spielzustand wird gelesen...
Preparing Arcade...	Arcade wird vorbereitet...
Restoring Arcade...	Arcade wird wiederhergestellt...
State loaded.	Spielzustand geladen.
Loading cancelled.	Laden abgebrochen.
Save States are disabled during online sessions.	Spielzustände sind während Online-Sitzungen deaktiviert.
A save-state operation is already in progress.	Ein Speichervorgang läuft bereits.
Start an Arcade campaign before saving.	Starte vor dem Speichern eine Arcade-Kampagne.
The restored state did not match. Loading was stopped.	Der wiederhergestellte Zustand stimmt nicht überein. Das Laden wurde gestoppt.
This state is incompatible with the current game, architecture or gameplay settings.	Dieser Spielzustand ist mit dem aktuellen Spiel, der Architektur oder den Einstellungen nicht kompatibel.
Gameplay settings changed. Start a new campaign before saving.	Die Spieleinstellungen wurden geändert. Starte vor dem Speichern eine neue Kampagne.
Could not initialize a repeatable Arcade campaign.	Die Arcade-Kampagne konnte nicht für die Wiederherstellung vorbereitet werden.
Save-state integrity check failed	Integritätsprüfung des Spielzustands fehlgeschlagen
Save-state slot is empty or unreadable	Der Speicherplatz ist leer oder nicht lesbar
Choose different keys for Save States, Quick Save and Quick Load.	Wähle unterschiedliche Tasten für Spielzustände, Schnellspeichern und Schnellladen.

Reach the main menu before loading a state.	Öffne das Hauptmenü, bevor du einen Spielzustand lädst.
)DEDE";

}  // namespace ssf2t::localization
