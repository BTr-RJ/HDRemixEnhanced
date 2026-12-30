// Italian (it-IT) text of the launcher, the installer, the updater and the in-game overlays. Each row is the English
// text, a tab and its translation, in the order and with the placeholders of pt_br_ui_text.cpp. A row equal to the
// English text keeps it (names, technical terms); a text missing here shows in English.
namespace ssf2t::localization {

extern const char kItUiTextTsv[];

const char kItUiTextTsv[] = R"ITIT(Play	Gioca
Check the game files and start playing.	Controlla i file del gioco e inizia a giocare.
Display	Schermo
Window, monitor and how the picture fits your screen.	Finestra, monitor e adattamento dell'immagine allo schermo.
Graphics	Grafica
Graphics card, render resolution, anti-aliasing and texture filtering.	Scheda video, risoluzione di rendering, antialiasing e filtro delle texture.
Gameplay	Gioco
Language, and what the window shows while you play.	Lingua, e cosa mostra la finestra mentre giochi.
Online	Online
Add friends and see who is online. Play them from Multiplayer > Online Match.	Aggiungi amici e vedi chi è online. Sfidali da Multigiocatore > Partita online.
Achievements	Obiettivi
Your achievements on this PC.	I tuoi obiettivi su questo PC.
Controls	Comandi
Controller and keyboard.	Controller e tastiera.
About	Info
About this port, and where your files and settings live.	Informazioni su questo port, e dove si trovano file e impostazioni.
Play applies the changes. Save keeps them without starting.	Gioca applica le modifiche. Salva le mantiene senza avviare.
Enter  Play     Alt+F4  Quit     Ctrl+S  Save	Invio  Gioca     Alt+F4  Esci     Ctrl+S  Salva
PC PORT   ·   	PC PORT   ·   
Settings saved. Starting game...	Impostazioni salvate. Avvio del gioco...
Could not restart the game. Press Play to try again.	Impossibile riavviare il gioco. Premi Gioca per riprovare.
Wait for the current install to finish.	Attendi la fine dell'installazione in corso.
Wait for the install to finish.	Attendi la fine dell'installazione.
The game files are not ready: see the Play page.	I file del gioco non sono pronti: vedi la pagina Gioca.
Installing game files	Installazione dei file del gioco
No game folder was given: start the game with --game_data_root.	Nessuna cartella del gioco indicata: avvia il gioco con --game_data_root.
Game package	Pacchetto del gioco
Title ID: 584108A4. This port requires your own Xbox Live Arcade game package (Install Game). Title Update #1 is optional (Install Title Update) and plays the updated game version 0.0.2.3; removing it returns to version 0.0.1.3. Settings, saves and achievements are kept either way. No game files or Title Update files are included with this port.	Title ID: 584108A4. Questo port richiede il tuo pacchetto Xbox Live Arcade del gioco (Installa gioco). Il Title Update #1 è facoltativo (Installa Title Update) e avvia la versione aggiornata 0.0.2.3 del gioco; rimuoverlo riporta alla versione 0.0.1.3. Impostazioni, salvataggi e obiettivi vengono mantenuti in entrambi i casi. Con questo port non è incluso alcun file del gioco o del Title Update.
Select the Super Street Fighter II Turbo HD Remix Xbox Live Arcade package	Seleziona il pacchetto Xbox Live Arcade di Super Street Fighter II Turbo HD Remix
Select the Super Street Fighter II Turbo HD Remix Title Update #1 package	Seleziona il pacchetto Title Update #1 di Super Street Fighter II Turbo HD Remix
Xbox 360 package	Pacchetto Xbox 360
All files	Tutti i file
Could not open the file picker. Install xdg-desktop-portal, zenity, or kdialog.	Impossibile aprire la selezione dei file. Installa xdg-desktop-portal, zenity o kdialog.
Reading package...	Lettura del pacchetto...
Install failed: 	Installazione non riuscita: 
. 	. 
Display mode	Modalità di visualizzazione
How the game starts. Borderless Fullscreen fills the monitor. F11 switches while playing.	Come si avvia il gioco. Schermo intero senza bordi riempie il monitor. F11 cambia durante il gioco.
Windowed	Finestra
Borderless Fullscreen	Schermo intero senza bordi
Window size	Dimensione finestra
The game window's size in Windowed mode.	La dimensione della finestra del gioco in modalità Finestra.
Monitor	Monitor
The display the game opens on.	Lo schermo su cui si apre il gioco.
Aspect Ratio	Proporzioni
Sets the game's target rendering format and the Window size choices.	Imposta il formato di rendering del gioco e le scelte di dimensione della finestra.
16:9 Original	16:9 Originale
21:9 Ultrawide	21:9 Ultrawide
32:9 Super Ultrawide	32:9 Super Ultrawide
VSync	VSync
On prevents tearing. Off allows it, for the lowest latency and G-Sync/FreeSync.	Attivo evita il tearing. Disattivo lo consente, per la latenza minima e G-Sync/FreeSync.
Off	Disattivo
On	Attivo
Presentation	Presentazione
Controls how the rendered image fits a window or display with a different aspect ratio.	Regola come l'immagine si adatta a una finestra o a uno schermo con proporzioni diverse.
Letterbox	Bande nere
Stretch	Allunga
Fight Area	Area di combattimento
Original keeps the game's original fight framing. Fill 16:9 expands the fight area to use the full 16:9 frame and removes the black borders from Character Select and VS.	Originale mantiene l'inquadratura originale del combattimento. Riempi 16:9 estende l'area di combattimento a tutto il quadro 16:9 e toglie i bordi neri da selezione personaggi e VS.
Original	Originale
Fill 16:9	Riempi 16:9
Default	Predefinito
   (	   (
 on screen)	 sullo schermo)
Display 	Schermo 
 (not connected)	 (non collegato)
 (primary)	 (principale)
Graphics card	Scheda video
Selects which GPU renders the game and restarts the game window.	Sceglie la GPU che disegna il gioco e riavvia la finestra del gioco.
Render resolution	Risoluzione di rendering
Draws the game at a multiple of its own picture, then scales it to the window. Higher is sharper and costs more GPU time. Window size is separate.	Disegna il gioco a un multiplo della sua immagine, poi la adatta alla finestra. Più alta è più nitida e richiede più GPU. La dimensione della finestra è separata.
 — Recommended for 1440p	 — Consigliato per 1440p
Internal render resolution	Risoluzione di rendering interna
Renders the game internally at a lower resolution, then scales it to the selected render resolution. Lower values improve GPU performance but reduce image sharpness.	Disegna il gioco internamente a una risoluzione più bassa, poi la adatta alla risoluzione di rendering scelta. Valori bassi migliorano le prestazioni della GPU ma riducono la nitidezza.
100% Native	100% Nativa
75% Performance	75% Prestazioni
50% Low-end	50% PC modesti
Internal render resolution: 	Risoluzione di rendering interna: 
Anti-aliasing	Antialiasing
Smooths jagged edges after the frame is drawn. Extreme is softer but cleaner.	Ammorbidisce i bordi seghettati dopo il disegno dell'immagine. Estremo è più morbido ma più pulito.
FXAA	FXAA
FXAA Extreme	FXAA Estremo
Multisampling	Multisampling
Any parts of the scene the game draws with multisampling cannot be turned off. 2× MSAA is fastest; try 4× only if the 2× parts show graphics problems.	Le parti della scena che il gioco disegna con multisampling non possono essere disattivate. 2× MSAA è il più veloce; prova 4× solo se le parti a 2× mostrano problemi grafici.
2× MSAA	2× MSAA
4× MSAA (Compatibility)	4× MSAA (Compatibilità)
Texture filtering	Filtro delle texture
Anisotropic filtering keeps textures sharp at oblique angles. Game leaves it to the game.	Il filtro anisotropico mantiene nitide le texture viste di sbieco. Gioco lascia la scelta al gioco.
Game	Gioco
Skip intro	Salta intro
Enable Akuma	Attiva Akuma
Unlocks the original Akuma on Character Select without the secret input sequence.	Sblocca l'Akuma originale nella selezione dei personaggi senza la sequenza segreta.
Enable Evil Ryu and Violent Ken	Attiva Evil Ryu e Violent Ken
Adds Evil Ryu and Violent Ken as selectable fighters. The original roster stays available.	Aggiunge Evil Ryu e Violent Ken come lottatori selezionabili. Il roster originale resta disponibile.
Akuma bug fixes	Correzioni di Akuma
Experimental. Fixes HD Remix Akuma bugs documented by designer David Sirlin: red fireball startup, Dragon Punch startup and the Raging Demon escape after blockstun. Classic Akuma and online matches stay original.	Sperimentale. Corregge i bug dell'Akuma di HD Remix documentati dal designer David Sirlin: avvio della palla di fuoco rossa, avvio del Dragon Punch e la fuga dal Raging Demon dopo la parata. Akuma Classic e le partite online restano originali.
Evil Ryu and Violent Ken are unavailable: required character files are missing or damaged. Reinstall this release.	Evil Ryu e Violent Ken non sono disponibili: file dei personaggi richiesti mancanti o danneggiati. Reinstalla questa versione.
Evil Ryu is unavailable: required character files are missing or damaged. Reinstall this release.	Evil Ryu non è disponibile: file del personaggio richiesti mancanti o danneggiati. Reinstalla questa versione.
Violent Ken is unavailable: required character files are missing or damaged. Reinstall this release.	Violent Ken non è disponibile: file del personaggio richiesti mancanti o danneggiati. Reinstalla questa versione.
Start directly at the title screen	Avvia direttamente dalla schermata del titolo
Frame rate in title	Frame rate nel titolo
Shows the game's frame rate in the window title: Super Street Fighter II Turbo HD Remix | FPS: 60.00	Mostra il frame rate del gioco nel titolo della finestra: Super Street Fighter II Turbo HD Remix | FPS: 60.00
Render resolution in title	Risoluzione nel titolo
Shows the game's render resolution in the window title	Mostra la risoluzione di rendering del gioco nel titolo della finestra
Frame counter	Contatore frame
Shows the game's frame rate in the corner. F2 switches it while playing.	Mostra il frame rate del gioco nell'angolo. F2 lo cambia durante il gioco.
Hidden	Nascosto
Shown	Visibile
Infinite Time	Tempo infinito
Prevents the fight timer from decreasing. F10 toggles it while playing.	Impedisce al timer del combattimento di scendere. F10 lo cambia durante il gioco.
Infinite Time is disabled while Online play is enabled.	Il tempo infinito è disattivato mentre il gioco online è attivo.
Infinite Time: On	Tempo infinito: attivo
Infinite Time: Off	Tempo infinito: disattivo
Netplay Determinism Test	Test di determinismo di rete
Developer: runs rollback save/load/resimulation checks during Local Versus matches.	Sviluppatore: esegue controlli di salvataggio, caricamento e ri-simulazione del rollback durante le partite Versus locali.
Netplay Test	Test di rete
Developer: plays one Local Versus fight against another instance of the game over UDP. Host waits for a peer; Join connects to Peer Address. Both instances must be the same game version.	Sviluppatore: gioca un combattimento Versus locale contro un'altra istanza del gioco via UDP. Host attende un altro giocatore; Unisciti si collega all'indirizzo indicato. Entrambe le istanze devono avere la stessa versione del gioco.
Host	Host
Join	Unisciti
Peer Address	Indirizzo dell'altro giocatore
IPv4 address of the Host instance. Shown only when Join is selected.	Indirizzo IPv4 dell'istanza Host. Mostrato solo quando è scelto Unisciti.
Local player names	Nomi dei giocatori locali
Names shown in Local Match. Online Match uses your Online name.	Nomi mostrati nella Partita locale. La Partita online usa il tuo nome online.
Player 1	Giocatore 1
Player 2	Giocatore 2
Up to 15 characters.	Fino a 15 caratteri.
Enter a name.	Inserisci un nome.
Maximum 15 characters.	Massimo 15 caratteri.
Name is too long for the game (15-byte limit).	Nome troppo lungo per il gioco (limite di 15 byte).
That name has a character that cannot be used.	Quel nome contiene un carattere non utilizzabile.
Online play	Gioco online
Lets the game's own Online Match menu create and join matches. Players meet through the online service; the fight itself runs directly between your PCs.	Permette al menu Partita online del gioco di creare e unirsi alle partite. I giocatori si incontrano tramite il servizio online; il combattimento si svolge direttamente tra i vostri PC.
Online name	Nome online
What other players see: up to 16 letters, digits, - or _.	Ciò che vedono gli altri giocatori: fino a 16 lettere, cifre, - o _.
Ping display	Indicatore del ping
Shows the round trip to the other player in game. F3 switches it while playing.	Mostra il tempo di andata e ritorno verso l'altro giocatore. F3 lo cambia durante il gioco.
Run the Connection test on the Online page before playing online.	Esegui il test di connessione nella pagina Online prima di giocare online.
Connection test required	Test di connessione richiesto
Install the game to see its achievements.	Installa il gioco per vedere i suoi obiettivi.
The achievements could not be read from the game files.	Impossibile leggere gli obiettivi dai file del gioco.
%d / %d unlocked	%d / %d sbloccati
%d / %d unlocked     %d / %d G	%d / %d sbloccati     %d / %d G
UNLOCKED	SBLOCCATO
Controller	Controller
Automatic: Xbox controllers work without setup.	Automatico: i controller Xbox funzionano senza configurazione.
Keyboard	Tastiera
Use the keyboard for gameplay controls together with the controller.	Usa la tastiera per i comandi di gioco insieme al controller.
Keyboard defaults	Tastiera predefinita
Puts the keyboard controls back to their standard layout.	Riporta i comandi da tastiera alla disposizione standard.
Reset to defaults	Ripristina predefiniti
Put every key back to its default?	Riportare ogni tasto al valore predefinito?
Reset	Ripristina
Keyboard controls reset to defaults.	Comandi da tastiera ripristinati.
Keyboard controls	Comandi da tastiera
Click a key, then press the new one. Esc cancels.	Fai clic su un tasto, poi premi quello nuovo. Esc annulla.
That key cannot be used.	Quel tasto non può essere usato.
Left bumper	Dorsale sinistro
Right bumper	Dorsale destro
Left trigger	Grilletto sinistro
Right trigger	Grilletto destro
Left stick up	Levetta sinistra su
Left stick down	Levetta sinistra giù
Left stick left	Levetta sinistra a sinistra
Left stick right	Levetta sinistra a destra
Left stick press	Pressione levetta sinistra
Right stick up	Levetta destra su
Right stick down	Levetta destra giù
Right stick left	Levetta destra a sinistra
Right stick right	Levetta destra a destra
Right stick press	Pressione levetta destra
D-pad up	Croce direzionale su
D-pad down	Croce direzionale giù
D-pad left	Croce direzionale sinistra
D-pad right	Croce direzionale destra
View / Back	Visualizza / Indietro
Menu / Start	Menu / Start
None	Nessuno
 or 	 o 
Show this launcher	Mostra questo launcher
Off starts the game directly. Hold Shift while starting to bring it back.	Disattivo avvia il gioco direttamente. Tieni premuto Maiusc all'avvio per farlo ricomparire.
At startup	All'avvio
Reset settings	Ripristina impostazioni
Put every setting back to its default.	Riporta ogni impostazione al valore predefinito.
Reset all settings	Ripristina tutte le impostazioni
Put every setting back to its default?	Riportare ogni impostazione al valore predefinito?
Settings reset to defaults.	Impostazioni ripristinate.
Press a key...  (Esc cancels)	Premi un tasto...  (Esc annulla)
(none)	(nessuno)
Cancel	Annulla
Confirm	Conferma
Back	Indietro
Quit	Esci
Save	Salva
PLAY	GIOCA
Settings saved.	Impostazioni salvate.
Could not save the settings.	Impossibile salvare le impostazioni.
Game files	File del gioco
Where the game data is read from.	Da dove vengono letti i dati del gioco.
Open game folder	Apri cartella del gioco
Saves and settings	Salvataggi e impostazioni
Open data folder	Apri cartella dei dati
Saves and settings are stored in the previous system folder, because moving them into the portable user_data folder failed. It is tried again at the next start	Salvataggi e impostazioni sono nella vecchia cartella di sistema, perché lo spostamento nella cartella portatile user_data non è riuscito. Si riproverà al prossimo avvio
Saves and settings are stored in the system user data folder, because the portable user_data folder is not writable	Salvataggi e impostazioni sono nella cartella dei dati utente del sistema, perché la cartella portatile user_data non è scrivibile
Saves and settings are stored in the folder given by --user_data_root	Salvataggi e impostazioni sono nella cartella indicata da --user_data_root
Saves and settings are stored in the portable user_data folder	Salvataggi e impostazioni sono nella cartella portatile user_data
Settings file	File delle impostazioni
Your launcher choices, as plain text. Loaded after ssf2t_hd_remix.toml.	Le tue scelte del launcher, in testo semplice. Caricato dopo ssf2t_hd_remix.toml.
Show settings file	Mostra file delle impostazioni
Diagnostics	Diagnostica
Detailed logging	Log dettagliati
Keeps logs for normal sessions. Crash diagnostics are always preserved.	Conserva i log delle sessioni normali. La diagnostica dei crash viene sempre conservata.
Logs folder	Cartella dei log
Open the folder containing session and crash logs	Apre la cartella con i log di sessione e dei crash
Open logs folder	Apri cartella dei log
Port version	Versione del port
Libraries	Librerie
Xbox Live Arcade, title 584108A4, game version 	Xbox Live Arcade, titolo 584108A4, versione del gioco 
 (Title Update #1)	 (Title Update #1)
Reinstall Game	Reinstalla gioco
Install Game	Installa gioco
Remove Title Update	Rimuovi Title Update
Install Title Update	Installa Title Update
Extracting game files...	Estrazione dei file del gioco...
Verifying installation...	Verifica dell'installazione...
Finishing...	Completamento...
Extracting the Title Update...	Estrazione del Title Update...
Verifying the Title Update...	Verifica del Title Update...
Game installed	Gioco installato
Press Play to start the game.	Premi Gioca per avviare il gioco.
Install cancelled	Installazione annullata
The game files were not changed.	I file del gioco non sono stati modificati.
No game folder	Nessuna cartella del gioco
Start the game with --game_data_root to choose where the game files go.	Avvia il gioco con --game_data_root per scegliere dove vanno i file del gioco.
Game folder not empty	Cartella del gioco non vuota
The game folder holds other files, so it was not replaced.	La cartella del gioco contiene altri file, quindi non è stata sostituita.
Could not open the file	Impossibile aprire il file
Check that the file exists and that it is not in use.	Controlla che il file esista e non sia in uso.
Not an Xbox 360 package	Non è un pacchetto Xbox 360
The selected file is not an Xbox 360 content package.	Il file selezionato non è un pacchetto di contenuti Xbox 360.
Wrong package	Pacchetto errato
This is not a Super Street Fighter II Turbo HD Remix package.	Questo non è un pacchetto di Super Street Fighter II Turbo HD Remix.
Unsupported package	Pacchetto non supportato
This package uses a layout the installer cannot read.	Questo pacchetto usa una struttura che l'installer non sa leggere.
Damaged package	Pacchetto danneggiato
The package is damaged or incomplete. Check the file and try again.	Il pacchetto è danneggiato o incompleto. Controlla il file e riprova.
Not enough disk space	Spazio su disco insufficiente
Free up space next to the game files and try again.	Libera spazio accanto ai file del gioco e riprova.
Could not write the game files	Impossibile scrivere i file del gioco
Check that the game folder is writable and not in use.	Controlla che la cartella del gioco sia scrivibile e non in uso.
Incompatible online builds. Update both games.	Versioni online incompatibili. Aggiorna entrambi i giochi.
The game title updates do not match.	Gli aggiornamenti del gioco non corrispondono.
The lobby is no longer available.	La sala non è più disponibile.
The opponent disconnected.	L'avversario si è disconnesso.
Invitation expired or lobby unavailable.	Invito scaduto o sala non disponibile.
Leave this lobby? If you host it, the other players will be disconnected.	Uscire dalla sala? Se la ospiti, gli altri giocatori verranno disconnessi.
Leave and join	Esci ed entra
Different version of the game	Versione del gioco diversa
This port requires the supported Super Street Fighter II Turbo HD Remix Xbox Live Arcade release, game version 0.0.1.3.	Questo port richiede la versione Xbox Live Arcade supportata di Super Street Fighter II Turbo HD Remix, versione del gioco 0.0.1.3.
Game files missing	File del gioco mancanti
The package does not contain the game files this port needs.	Il pacchetto non contiene i file del gioco di cui questo port ha bisogno.
Not the game package	Non è il pacchetto del gioco
This package is neither the game nor its Title Update. Install the Xbox Live Arcade game package, or Title Update #1.	Questo pacchetto non è né il gioco né il suo Title Update. Installa il pacchetto Xbox Live Arcade del gioco, o il Title Update #1.
Unsupported Title Update	Title Update non supportato
This port supports Super Street Fighter II Turbo HD Remix Title Update #1, which updates the game to version 0.0.2.3.	Questo port supporta il Title Update #1 di Super Street Fighter II Turbo HD Remix, che aggiorna il gioco alla versione 0.0.2.3.
This is a Title Update package	Questo è un pacchetto Title Update
Use Install Title Update to install it.	Usa Installa Title Update per installarlo.
This is the Xbox Live Arcade game package	Questo è il pacchetto Xbox Live Arcade del gioco
Use Install Game to install it.	Usa Installa gioco per installarlo.
Install failed	Installazione non riuscita
\nDetected game version: 	\nVersione del gioco rilevata: 
\nExpected game version: 	\nVersione del gioco prevista: 
unknown	sconosciuta
Title Update #1 installed	Title Update #1 installato
Game package installed	Pacchetto del gioco installato
Now install the Xbox Live Arcade game package the same way.	Ora installa allo stesso modo il pacchetto Xbox Live Arcade del gioco.
See the Play page for the files that are still needed.	Vedi la pagina Gioca per i file ancora necessari.
Title Update #1 not installed	Title Update #1 non installato
There was nothing to remove.	Non c'era nulla da rimuovere.
Title Update #1 removed	Title Update #1 rimosso
The game is back to version 	Il gioco è tornato alla versione 
. Click Install Title Update to reinstall it.	. Fai clic su Installa Title Update per reinstallarlo.
Install the game package to play.	Installa il pacchetto del gioco per giocare.
Title Update not playable here	Title Update non giocabile qui
Remove it to play GAME VER 	Rimuovilo per giocare a GAME VER 
 · TITLE ID 	 · TITLE ID 
Ready to play · Title Update #1	Pronto per giocare · Title Update #1
Ready to play	Pronto per giocare
GAME VER 	GAME VER 
Game package needed	Serve il pacchetto del gioco
Title Update #1 installed · GAME VER target 	Title Update #1 installato · GAME VER di destinazione 
Different Title Update	Title Update diverso
TITLE UPDATE 	TITLE UPDATE 
 · TARGET 	 · DESTINAZIONE 
Install the game package to play. Title Update #1 is optional.	Installa il pacchetto del gioco per giocare. Il Title Update #1 è facoltativo.
This port needs game version 	Questo port richiede la versione del gioco 
; Title Update #1 (	; il Title Update #1 (
) is optional.	) è facoltativo.
The installed default.xex is 	Il default.xex installato è 
not a supported game executable	un eseguibile del gioco non supportato
version 	versione 
, CRC32 	, CRC32 
The installed default.xexp 	Il default.xexp installato 
is not a supported Title Update	non è un Title Update supportato
updates the game to 	aggiorna il gioco a 
. Click Remove Title Update, or install the supported Title Update #1 over it. 	. Fai clic su Rimuovi Title Update, o installa sopra il Title Update #1 supportato. 
The Title Update is installed and will be kept. Click Install Game and select the Xbox Live Arcade game package. 	Il Title Update è installato e verrà mantenuto. Fai clic su Installa gioco e scegli il pacchetto Xbox Live Arcade del gioco. 
This port requires your own Super Street Fighter II Turbo HD Remix Xbox Live Arcade game package, installed with Install Game. Title Update #1 is optional and is installed with Install Title Update.	Questo port richiede il tuo pacchetto Xbox Live Arcade di Super Street Fighter II Turbo HD Remix, installato con Installa gioco. Il Title Update #1 è facoltativo e si installa con Installa Title Update.
This copy of the program cannot run the installed Title Update. Click Remove Title Update to play game version 	Questa copia del programma non può avviare il Title Update installato. Fai clic su Rimuovi Title Update per giocare alla versione del gioco 
The game executable loaded as version 	L'eseguibile del gioco è stato caricato come versione 
, but the installed game files call for version 	, ma i file del gioco installati richiedono la versione 
. Reinstall the game package from the launcher's Play page.	. Reinstalla il pacchetto del gioco dalla pagina Gioca del launcher.
Checking for updates	Ricerca aggiornamenti
Update available	Aggiornamento disponibile
Downloading installation files	Download dei file di installazione
Elapsed time	Tempo trascorso
Installation failed	Installazione non riuscita
Could not start the installed game. Open Installation to repair it.	Impossibile avviare il gioco installato. Apri Installazione per ripararlo.
Compiling HD Remix Enhanced	Compilazione di HD Remix Enhanced
Validating your original game and Title Update	Verifica del gioco originale e del Title Update
Generating recompiled code from your game	Generazione del codice dai tuoi file
Preparing the pinned Linux toolchain	Preparazione degli strumenti di compilazione Linux
Extracting the Linux toolchain	Estrazione degli strumenti di compilazione Linux
Preparing CMake and Ninja	Preparazione di CMake e Ninja
Preparing LLVM 20.1.8	Preparazione di LLVM 20.1.8
Build ready	Compilazione completata
Downloading update	Download dell'aggiornamento
Verifying update	Verifica dell'aggiornamento
Update ready	Aggiornamento pronto
Update check failed	Ricerca aggiornamenti non riuscita
Update failed	Aggiornamento non riuscito
Release notes	Note di rilascio
Contacting GitHub...	Connessione a GitHub...
Version 	Versione 
 is available	 è disponibile
You are using 	Stai usando 
UPDATE NOW	AGGIORNA ORA
Automatic installation is not available.	L'installazione automatica non è disponibile.
Downloading update 	Download dell'aggiornamento 
Checking the download and preparing the files.	Verifica del download e preparazione dei file.
 is ready. The launcher will restart.	 è pronta. Il launcher verrà riavviato.
RESTART TO UPDATE	RIAVVIA PER AGGIORNARE
Check your connection and try again.	Controlla la connessione e riprova.
RETRY	RIPROVA
The update helper is missing from this installation. Reinstall this release to enable automatic updates.	L'assistente di aggiornamento manca in questa installazione. Reinstalla questa versione per attivare gli aggiornamenti automatici.
Automatic installation is available in the AppImage build.	L'installazione automatica è disponibile nella versione AppImage.
Automatic installation is not available in this build.	L'installazione automatica non è disponibile in questa versione.
The release response is too large.	La risposta della release è troppo grande.
This build's version could not be read.	Impossibile leggere la versione di questo programma.
The update address is not secure.	L'indirizzo di aggiornamento non è sicuro.
The update response could not be read.	Impossibile leggere la risposta di aggiornamento.
The updater has no package name for this build.	L'aggiornamento non ha un nome di pacchetto per questa versione.
The latest release does not include 	L'ultima release non include 
The update package address is not secure.	L'indirizzo del pacchetto di aggiornamento non è sicuro.
The update package has an invalid size.	Il pacchetto di aggiornamento ha una dimensione non valida.
The checksum address is not secure.	L'indirizzo del checksum non è sicuro.
The update check could not start.	Impossibile avviare la ricerca aggiornamenti.
The update check failed.	La ricerca aggiornamenti non è riuscita.
The published checksum file does not match its own digest.	Il file dei checksum pubblicato non corrisponde al proprio hash.
The published checksum file is not valid.	Il file dei checksum pubblicato non è valido.
The release does not provide a trusted SHA-256 checksum.	La release non fornisce un checksum SHA-256 affidabile.
The update download is incomplete.	Il download dell'aggiornamento è incompleto.
The downloaded update does not match its SHA-256 checksum.	L'aggiornamento scaricato non corrisponde al suo checksum SHA-256.
Cannot write the update manifest.	Impossibile scrivere il manifesto di aggiornamento.
The update download could not start.	Impossibile avviare il download dell'aggiornamento.
The update download failed.	Il download dell'aggiornamento non è riuscito.
The update helper is missing from this installation.	L'assistente di aggiornamento manca in questa installazione.
The update helper is only used on Windows.	L'assistente di aggiornamento si usa solo su Windows.
Cannot find a temporary folder for the update.	Nessuna cartella temporanea trovata per l'aggiornamento.
Cannot find a free temporary folder for the update.	Nessuna cartella temporanea libera trovata per l'aggiornamento.
The update workspace cannot be inside the installation.	L'area di lavoro dell'aggiornamento non può stare nell'installazione.
Cannot create the update workspace.	Impossibile creare l'area di lavoro dell'aggiornamento.
Not a valid web address.	Indirizzo web non valido.
Could not start the download.	Impossibile avviare il download.
Could not reach the server. Check your internet connection and try again.	Server non raggiungibile. Controlla la connessione internet e riprova.
The server answered 	Il server ha risposto 
Cancelled.	Annullato.
The download was interrupted.	Il download è stato interrotto.
curl is needed to download. Install it with your package manager.	Per scaricare serve curl. Installalo con il tuo gestore di pacchetti.
The download failed. Check your internet connection and try again.	Il download non è riuscito. Controlla la connessione internet e riprova.
Cannot write 	Impossibile scrivere 
The request headers are not valid.	Le intestazioni della richiesta non sono valide.
Only web addresses can be downloaded.	Si possono scaricare solo indirizzi web.
The server took too long to answer.	Il server ha impiegato troppo a rispondere.
The server sent more data than expected.	Il server ha inviato più dati del previsto.
The download address is not allowed.	L'indirizzo di download non è consentito.
The server sent an invalid redirect.	Il server ha inviato un reindirizzamento non valido.
The server redirected too many times.	Il server ha reindirizzato troppe volte.
Could not prepare the program environment.	Impossibile preparare l'ambiente del programma.
Could not start the program (	Impossibile avviare il programma (
).	).
The launcher process could not be opened.	Impossibile aprire il processo del launcher.
The launcher did not exit in time.	Il launcher non si è chiuso in tempo.
Waiting for the launcher failed.	L'attesa del launcher non è riuscita.
Automatic updates are only available in the Linux AppImage build.	Gli aggiornamenti automatici sono disponibili solo nella versione AppImage per Linux.
The downloaded AppImage or the installed AppImage is missing.	Manca l'AppImage scaricata o quella installata.
The update was downloaded over the installed AppImage.	L'aggiornamento è stato scaricato sopra l'AppImage installata.
Cannot find a free temporary name next to the installed AppImage.	Nessun nome temporaneo libero accanto all'AppImage installata.
Cannot write the updated AppImage next to the installed one.	Impossibile scrivere l'AppImage aggiornata accanto a quella installata.
Cannot read the installed AppImage.	Impossibile leggere l'AppImage installata.
Cannot make the updated AppImage executable.	Impossibile rendere eseguibile l'AppImage aggiornata.
The updated AppImage could not be verified.	Impossibile verificare l'AppImage aggiornata.
Cannot back up the installed AppImage.	Impossibile fare il backup dell'AppImage installata.
Cannot replace the installed AppImage.	Impossibile sostituire l'AppImage installata.
 The previous AppImage could not be restored.	 Impossibile ripristinare l'AppImage precedente.
The release response is missing 	Nella risposta della release manca 
The release response has an invalid 	La risposta della release ha un campo non valido: 
The release response is not a JSON object.	La risposta della release non è un oggetto JSON.
The release tag is not a semantic version: 	Il tag della release non è una versione semantica: 
The release response has an invalid assets list.	La risposta della release ha un elenco di file non valido.
The release response has an invalid asset.	La risposta della release ha un file non valido.
The release response has an asset without a size.	La risposta della release ha un file senza dimensione.
The release response has an asset with an invalid size.	La risposta della release ha un file con dimensione non valida.
Share this code so another player can add you.	Condividi questo codice perché un altro giocatore possa aggiungerti.
Checks that you can reach the online service and that other players can reach you. Takes a few seconds.	Verifica che tu raggiunga il servizio online e che gli altri giocatori raggiungano te. Richiede qualche secondo.
Cannot reach the online service right now. Run the Connection test for details.	Il servizio online non è raggiungibile ora. Esegui il test di connessione per i dettagli.
No friends yet. Add someone with their friend code.	Ancora nessun amico. Aggiungi qualcuno con il suo codice amico.
Infinite Time was turned off because Online play is on.	Il tempo infinito è stato disattivato perché il gioco online è attivo.
Other players see 	Gli altri giocatori vedono 
Game versions do not match	Le versioni del gioco non corrispondono
New friend request	Nuova richiesta di amicizia
 wants to be your friend	 vuole essere tuo amico
     Accept	     Accetta
Decline	Rifiuta
Your friend code	Il tuo codice amico
Not available right now	Non disponibile ora
Secret characters	Personaggi segreti
Akuma, Evil Ryu and Violent Ken are in an Online Match only when both players have them on. Turn them on in Gameplay.	Akuma, Evil Ryu e Violent Ken sono in una Partita online solo se entrambi i giocatori li hanno attivati. Attivali in Gioco.
Available	Disponibile
Disabled locally	Disattivato in locale
Disabled by opponent	Disattivato dall'avversario
Unsupported by opponent	Non supportato dall'avversario
Unsupported by the service	Non supportato dal servizio
Waiting for opponent	In attesa dell'avversario
Enabled locally	Attivato in locale
Connecting...	Connessione...
Copy	Copia
Friend code copied.	Codice amico copiato.
Could not copy the friend code.	Impossibile copiare il codice amico.
Connection test	Test di connessione
Testing...	Test in corso...
Run test	Avvia test
Settings	Impostazioni
Friends	Amici
Lobby	Lobby
Show me in Lobby	Mostrami nella lobby
Turn on to let other players of this game see your Online name in the Lobby and send you a friend request.	Attivalo per far vedere il tuo nome online nella lobby agli altri giocatori di questo gioco e ricevere richieste di amicizia.
Other players of this game can see your Online name, status, platform and game version in the Lobby and send you a friend request. Nothing else about you is shown.	Gli altri giocatori di questo gioco vedono nella lobby il tuo nome online, stato, piattaforma e versione del gioco e possono inviarti una richiesta di amicizia. Nient'altro su di te viene mostrato.
Players in the Lobby	Giocatori nella lobby
Could not refresh the Lobby.	Impossibile aggiornare la lobby.
The online service does not have the public Lobby yet.	Il servizio online non ha ancora la lobby pubblica.
Cannot read the Lobby right now.	Impossibile leggere la lobby ora.
Looking for players...	Ricerca giocatori...
No players are in the Lobby right now.	Nessun giocatore nella lobby al momento.
Add friend	Aggiungi amico
Friend	Amico
Request sent	Richiesta inviata
Add a friend	Aggiungi un amico
Their friend code, for example ABCD-EFGH.	Il suo codice amico, per esempio ABCD-EFGH.
Send request	Invia richiesta
That is not a valid friend code.	Non è un codice amico valido.
Your request is waiting for an answer.	La tua richiesta attende una risposta.
Cancel request	Annulla richiesta
Remove	Rimuovi
Player	Giocatore
If Windows asks whether to allow network access, choose Allow access so other players can connect to you.	Se Windows chiede di consentire l'accesso alla rete, scegli Consenti accesso perché gli altri giocatori possano collegarsi a te.
Ping: 	Ping: 
Ping: --	Ping: --
Toggle ping display	Mostra/nascondi il ping
Toggle frame counter	Mostra/nascondi il contatore frame
Invite a friend	Invita un amico
Invite a friend##invite_picker	Invita un amico##invite_picker
No friends yet. Add them on the launcher's Online page.	Ancora nessun amico. Aggiungili nella pagina Online del launcher.
A  Invite     B  Back	A  Invita     B  Indietro
Online Match invite##invite_prompt	Invito a una Partita online##invite_prompt
 invited you to an Online Match.	 ti ha invitato a una Partita online.
Accept	Accetta
A  Choose     B  Later	A  Scegli     B  Più tardi
A  Select     B  Cancel	A  Scegli     B  Annulla
Unlock progress is saved automatically	I progressi degli sblocchi vengono salvati automaticamente
Achievements##overlay	Obiettivi##overlay
B  Back	B  Indietro
Reconnecting	Riconnessione
Connecting	Connessione
 · 	 · 
In game · 	In gioco · 
Connected · 	Connesso · 
Connecting · 	Connessione · 
Offline	Offline
Online Match	Partita online
In game	In gioco
 · v	 · v
Game versions do not match.	Le versioni del gioco non corrispondono.
No player has that friend code.	Nessun giocatore ha quel codice amico.
That player is not your friend.	Quel giocatore non è tuo amico.
Your friend is not online.	Il tuo amico non è online.
One of you is already in a match.	Uno di voi è già in una partita.
Too many requests. Try again in a moment.	Troppe richieste. Riprova tra un momento.
The online service needs a different version of the game.	Il servizio online richiede un'altra versione del gioco.
The online service did not accept this game.	Il servizio online non ha accettato questo gioco.
Unable to reach online service.	Impossibile raggiungere il servizio online.
The connection through the online service is not available.	La connessione tramite il servizio online non è disponibile.
The online service refused the request (	Il servizio online ha rifiutato la richiesta (
Online identity is unavailable.	L'identità online non è disponibile.
You are now friends.	Ora siete amici.
Friend request sent.	Richiesta di amicizia inviata.
Invite sent to 	Invito inviato a 
The match was closed.	La partita è stata chiusa.
 wants to be your friend.	 vuole essere tuo amico.
 is now your friend.	 ora è tuo amico.
Create an Online Match first.	Crea prima una Partita online.
Connecting to 	Connessione a 
Connected with 	Connesso con 
 disconnected.	 si è disconnesso.
 left the match.	 ha lasciato la partita.
The connection to 	La connessione con 
 was lost.	 si è interrotta.
SESSION ENDED	SESSIONE TERMINATA
NETWORK ERROR	ERRORE DI RETE
The other player left the lobby.	L’altro giocatore ha lasciato la sala.
The online session has ended.	La sessione online è terminata.
The connection to the other player was lost.	La connessione con l’altro giocatore è stata persa.
Communication timed out.	Il tempo di comunicazione è scaduto.
Connection lost. Reconnecting...	Connessione persa. Riconnessione...
A selected fighter is unavailable to one of the players.	Un combattente selezionato non è disponibile per uno dei giocatori.
The match lost synchronization. Please join a new match.	La partita ha perso la sincronizzazione. Unisciti a un’altra partita.
The opponent did not finish connecting.	L’avversario non ha completato la connessione.
The players could not agree on the fighters or initial match state.	I giocatori non hanno trovato un accordo sui combattenti o sullo stato iniziale della partita.
Not connected to the online service.	Non connesso al servizio online.
That is your own friend code.	È il tuo codice amico.
Already friends.	Siete già amici.
Friend request already pending.	Richiesta di amicizia già in attesa.
Could not connect to 	Impossibile collegarsi a 
: their connection details never arrived.	: i suoi dati di connessione non sono mai arrivati.
: the online service is out of date.	: il servizio online non è aggiornato.
: no direct connection between your networks.	: nessuna connessione diretta tra le vostre reti.
Your friend	Il tuo amico
Cannot reach the online service. Check your internet connection.	Impossibile raggiungere il servizio online. Controlla la connessione internet.
 Direct peer connectivity will be verified when joining a match.	 La connessione diretta tra giocatori verrà verificata entrando in una partita.
The online service answered unexpectedly.	Il servizio online ha risposto in modo inatteso.
Online service	Servizio online
Your online identity could not be created.	Impossibile creare la tua identità online.
 ms	 ms
Connected.	Connesso.
 on UDP port 	 sulla porta UDP 
Direct connections	Connessioni dirette
Cannot open UDP port 	Impossibile aprire la porta UDP 
. Another program may already be using it, or network security may be blocking it.	. Un altro programma potrebbe già usarla, oppure la sicurezza di rete la blocca.
Not checked.	Non verificato.
May be blocked by your network or firewall	Potrebbe essere bloccato dalla tua rete o dal firewall
UDP endpoint available	Endpoint UDP disponibile
, but your network's NAT type could not be confirmed (only one STUN server answered).	, ma il tipo di NAT della tua rete non è stato confermato (ha risposto un solo server STUN).
UDP endpoint available through your router	Endpoint UDP disponibile tramite il tuo router
Your router may stop some players from connecting to you.	Il tuo router potrebbe impedire ad alcuni giocatori di collegarsi a te.
Router configuration	Configurazione del router
Another router is in front of yours (often your provider's), so it cannot be opened automatically.	Davanti al tuo c'è un altro router (spesso quello del provider), quindi non può essere aperto automaticamente.
Automatic setup is not available on your router.	La configurazione automatica non è disponibile sul tuo router.
Relay	Relay
Available. A match that cannot connect directly connects through the online service.	Disponibile. Una partita che non si collega direttamente passa per il servizio online.
Not ready: the online service did not accept this game	Non pronto: il servizio online non ha accettato questo gioco
Not ready: cannot reach the online service	Non pronto: impossibile raggiungere il servizio online
Ready for online play	Pronto per il gioco online
Limited: the multiplayer UDP port could not be opened	Limitato: impossibile aprire la porta UDP multigiocatore
Probably ready: your network's NAT type could not be fully tested	Probabilmente pronto: il tipo di NAT della tua rete non è stato testato del tutto
Limited: direct connections may be blocked by your network	Limitato: le connessioni dirette potrebbero essere bloccate dalla tua rete
Limited: some players may not be able to connect to you	Limitato: alcuni giocatori potrebbero non riuscire a collegarsi a te
ONLINE UNAVAILABLE	ONLINE NON DISPONIBILE
Unable to connect to the online service.	Impossibile connettersi al servizio online.
Cannot read the release fixture.	Impossibile leggere il file di prova della release.
Checking for updates...	Ricerca aggiornamenti...
Downloading update...	Download dell'aggiornamento...
The update test checksum is not valid.	Il checksum di prova dell'aggiornamento non è valido.
The update job contains an invalid path.	Il lavoro di aggiornamento contiene un percorso non valido.
The update job contains an invalid argument.	Il lavoro di aggiornamento contiene un argomento non valido.
Cannot write the update job.	Impossibile scrivere il lavoro di aggiornamento.
Cannot read the downloaded update.	Impossibile leggere l'aggiornamento scaricato.
The downloaded update is too large.	L'aggiornamento scaricato è troppo grande.
Cannot create the update staging folder.	Impossibile creare la cartella di preparazione dell'aggiornamento.
The downloaded update is not a valid ZIP archive.	L'aggiornamento scaricato non è un archivio ZIP valido.
The update archive holds too many files.	L'archivio di aggiornamento contiene troppi file.
The update archive is damaged.	L'archivio di aggiornamento è danneggiato.
The update archive holds an entry without a name.	L'archivio di aggiornamento contiene una voce senza nome.
The update archive contains an unsafe path (	L'archivio di aggiornamento contiene un percorso non sicuro (
The update archive contains a protected path: 	L'archivio di aggiornamento contiene un percorso protetto: 
The update archive contains the same path twice: 	L'archivio di aggiornamento contiene lo stesso percorso due volte: 
The update archive uses an unsupported entry.	L'archivio di aggiornamento usa una voce non supportata.
The update archive contains a symbolic link: 	L'archivio di aggiornamento contiene un collegamento simbolico: 
The update archive is too large when unpacked.	L'archivio di aggiornamento è troppo grande una volta estratto.
The update archive contains a path outside the staging folder.	L'archivio di aggiornamento contiene un percorso fuori dalla cartella di preparazione.
Cannot write the update file 	Impossibile scrivere il file di aggiornamento 
The update does not contain 	L'aggiornamento non contiene 
The update staging folder is missing.	Manca la cartella di preparazione dell'aggiornamento.
The update staging folder contains a symbolic link.	La cartella di preparazione dell'aggiornamento contiene un collegamento simbolico.
The update staging folder contains an unsupported file.	La cartella di preparazione dell'aggiornamento contiene un file non supportato.
The update staging folder contains an unsafe path (	La cartella di preparazione dell'aggiornamento contiene un percorso non sicuro (
The update staging folder contains a protected path: 	La cartella di preparazione dell'aggiornamento contiene un percorso protetto: 
The update staging folder is too large.	La cartella di preparazione dell'aggiornamento è troppo grande.
Cannot read the update staging folder.	Impossibile leggere la cartella di preparazione dell'aggiornamento.
The update archive is empty.	L'archivio di aggiornamento è vuoto.
The updater requires an invalid file: 	L'aggiornamento richiede un file non valido: 
The update is missing 	All'aggiornamento manca 
The update staging folder contains an unsafe path.	La cartella di preparazione dell'aggiornamento contiene un percorso non sicuro.
empty path	percorso vuoto
absolute path	percorso assoluto
drive-qualified path	percorso con unità
path too long	percorso troppo lungo
empty path segment	segmento di percorso vuoto
path traversal	risalita nel percorso
path segment too long	segmento di percorso troppo lungo
invalid character in path	carattere non valido nel percorso
invalid path segment ending	fine del segmento di percorso non valida
reserved path name	nome di percorso riservato
Cannot read 	Impossibile leggere 
unexpected text after the JSON value	testo inatteso dopo il valore JSON
unexpected end of JSON	fine inattesa del JSON
invalid JSON literal	letterale JSON non valido
JSON nesting is too deep	annidamento JSON troppo profondo
expected ':' after a JSON object key	':' atteso dopo una chiave di oggetto JSON
duplicate JSON object key	chiave di oggetto JSON duplicata
expected ',' or '}' in a JSON object	',' o '}' atteso in un oggetto JSON
expected ',' or ']' in a JSON array	',' o ']' atteso in un array JSON
expected a JSON string	stringa JSON attesa
invalid UTF-8 in a JSON string	UTF-8 non valido in una stringa JSON
control character in a JSON string	carattere di controllo in una stringa JSON
unfinished escape in a JSON string	escape incompleto in una stringa JSON
unpaired high surrogate in a JSON string	surrogato alto isolato in una stringa JSON
invalid low surrogate in a JSON string	surrogato basso non valido in una stringa JSON
unpaired low surrogate in a JSON string	surrogato basso isolato in una stringa JSON
invalid escape in a JSON string	escape non valido in una stringa JSON
unfinished JSON string	stringa JSON incompleta
unfinished unicode escape in a JSON string	escape unicode incompleto in una stringa JSON
invalid unicode escape in a JSON string	escape unicode non valido in una stringa JSON
invalid JSON number	numero JSON non valido
Online Match invite	Invito a una Partita online
Lobby chat	Chat della lobby
Waiting for an opponent.	In attesa di un avversario.
Mute opponent	Silenzia avversario
Wait a moment before sending another message.	Attendi un momento prima di inviare un altro messaggio.
Enter a single line of text.	Inserisci una sola riga di testo.
Message could not be sent.	Impossibile inviare il messaggio.
System default	Predefinito di sistema
Lobby voice	Voce della lobby
Voice is unavailable in this lobby.	La voce non è disponibile in questa lobby.
Enable voice	Attiva voce
Connecting to voice...	Connessione alla voce...
Voice connection failed. Turn voice off and on to retry.	Connessione vocale non riuscita. Disattiva e riattiva la voce per riprovare.
Hold F8 to talk.	Tieni premuto F8 per parlare.
Voice volume	Volume voce
Microphone	Microfono
Audio output	Uscita audio
Voice settings - F9	Impostazioni voce - F9
is speaking	sta parlando
Microphone on	Microfono attivo
New lobby message - F7	Nuovo messaggio nella lobby - F7
Error reading entries.	Errore nella lettura delle voci.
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
Achievement Unlocked	Obiettivo sbloccato
Bug Report	Segnalazione bug
Size	Dimensione
Last written	Ultima scrittura
View selected log	Vedi il log selezionato
This report is no longer available online.	Questa segnalazione non è più disponibile online.
Report a problem and send it with one game log.	Segnala un problema e invialo con un log del gioco.
No personal user data is intentionally included.	Nessun dato personale viene incluso intenzionalmente.
Before anything is sent, the launcher takes addresses, user and computer names, private folders, passwords, online secrets and other players' details out of the selected log. Automatic filtering cannot promise to catch everything, so open the preview if you want to check what goes out.	Prima di inviare, il launcher toglie dal log selezionato indirizzi, nomi utente e computer, cartelle private, password, segreti online e dati di altri giocatori. Il filtro automatico non può garantire tutto, quindi apri l'anteprima se vuoi controllare cosa viene inviato.
The online service you use cannot take reports yet, so this version cannot send one.	Il servizio online che usi non accetta ancora segnalazioni, quindi questa versione non può inviarne.
A report has an update	Una segnalazione è stata aggiornata
Its status changed since you last looked.	Il suo stato è cambiato dall'ultima volta che l'hai vista.
Show	Mostra
1. Report the problem	1. Segnala il problema
2. Choose one game log	2. Scegli un log del gioco
3. Preview what will be sent	3. Anteprima di ciò che sarà inviato
4. Send	4. Invia
Please describe the problem, minimum 10 characters	Descrivi il problema, minimo 10 caratteri
What were you doing, what went wrong, and does it happen every time?	Cosa stavi facendo, cosa è andato storto, e succede ogni volta?
No game log is available yet, so a report cannot be sent. Start the game once and try again. With Detailed logging off on the About page, only sessions that crashed keep a log.	Non c'è ancora un log del gioco, quindi non si può inviare una segnalazione. Avvia il gioco una volta e riprova. Con i log dettagliati disattivati nella pagina Info, solo le sessioni andate in crash conservano un log.
There is no game log to send.	Non c'è un log del gioco da inviare.
The newest logs of the game, most recent first. Only the one you choose is sent.	I log più recenti del gioco, dal più nuovo. Viene inviato solo quello che scegli.
Current session	Sessione attuale
Last gameplay	Ultima partita
Gameplay session	Sessione di gioco
Launcher only	Solo launcher
Send this log	Invia questo log
That log could not be read. Choose another one and try again.	Impossibile leggere quel log. Scegline un altro e riprova.
Selected log	Log selezionato
Preview	Anteprima
Shows exactly what will be sent, after the privacy filter.	Mostra esattamente cosa sarà inviato, dopo il filtro della privacy.
Open preview	Apri anteprima
Close preview	Chiudi anteprima
Send report	Invia segnalazione
Sends the selected log after the privacy filter is applied.	Invia il log selezionato dopo l'applicazione del filtro della privacy.
Sending...	Invio...
Sending your report...	Invio della segnalazione...
This takes a few seconds.	Ci vuole qualche secondo.
Report sent successfully	Segnalazione inviata
Report ID:	ID segnalazione:
Copy report ID	Copia ID segnalazione
Report ID copied.	ID segnalazione copiato.
The report was sent, but it could not be added to My reports on this PC.	La segnalazione è stata inviata, ma non è stato possibile aggiungerla a Le mie segnalazioni su questo PC.
Too many reports were sent recently	Troppe segnalazioni inviate di recente
Daily report limit reached	Limite giornaliero di segnalazioni raggiunto
Please try again later	Riprova più tardi
Cannot reach the online service	Impossibile raggiungere il servizio online
Check your connection and press Send report again; your text is kept.	Controlla la connessione e premi di nuovo Invia segnalazione; il tuo testo viene conservato.
The report was not accepted	La segnalazione non è stata accettata
Change the description or choose another log, then send it again.	Modifica la descrizione o scegli un altro log, poi inviala di nuovo.
The online service cannot take reports yet	Il servizio online non accetta ancora segnalazioni
Direct reports need a newer online service. Your text is kept; try again after the service is updated.	Le segnalazioni dirette richiedono un servizio online più recente. Il tuo testo viene conservato; riprova dopo l'aggiornamento del servizio.
The online service could not take the report	Il servizio online non ha potuto ricevere la segnalazione
This is not your fault. Try again in a few minutes; your text is kept.	Non è colpa tua. Riprova tra qualche minuto; il tuo testo viene conservato.
Description	Descrizione
Game image	Immagine del gioco
Platform	Piattaforma
Operating system	Sistema operativo
Runtime	Ambiente di esecuzione
Log shortened to its end	Log ridotto alla parte finale
Log after privacy filtering	Log dopo il filtro della privacy
My reports	Le mie segnalazioni
No reports sent from this PC	Nessuna segnalazione inviata da questo PC
Only reports sent from this PC are listed here.	Qui sono elencate solo le segnalazioni inviate da questo PC.
Checking...	Verifica...
Refresh	Aggiorna
Could not check for updates. The last known status is shown.	Impossibile verificare gli aggiornamenti. Viene mostrato l'ultimo stato noto.
The online service cannot update report statuses yet.	Il servizio online non può ancora aggiornare lo stato delle segnalazioni.
Updated	Aggiornato
Hide details	Nascondi dettagli
View details	Vedi dettagli
Report ID	ID segnalazione
Submitted	Inviata
Status	Stato
Status updated	Stato aggiornato
Fixed in version	Corretto nella versione
Message from developer	Messaggio dello sviluppatore
New reply	Nuova risposta
A report has a new reply	Una segnalazione ha una nuova risposta
The developer replied to one of your reports.	Lo sviluppatore ha risposto a una delle tue segnalazioni.
Loading...	Caricamento...
Hide report	Nascondi segnalazione
What was sent	Cosa è stato inviato
Could not load the report. Try again in a moment.	Impossibile caricare la segnalazione. Riprova tra un momento.
Remove from this PC	Rimuovi da questo PC
Removes it from this list only. The report stays with the developer.	La toglie solo da questo elenco. La segnalazione resta allo sviluppatore.
Remove this report from this PC?	Rimuovere questa segnalazione da questo PC?
Open	Aperta
Investigating	In analisi
Fixed	Corretto
Cannot reproduce	Non riproducibile
Duplicate	Duplicato
Not a bug	Non è un bug
Closed	Chiusa
Tournament	Torneo
Tournament invite	Invito a un torneo
 invited you to a tournament.	 ti ha invitato a un torneo.
Tournament requires an Epic sign-in.	Il torneo richiede l'accesso a Epic.
Single elimination · First to 2 wins	Eliminazione diretta · Vince chi arriva a 2
Create 4-player tournament	Crea torneo a 4 giocatori
Create 8-player tournament	Crea torneo a 8 giocatori
Connecting to Epic…	Connessione a Epic…
Leave tournament	Lascia il torneo
The lobby must be full to start.	La lobby deve essere piena per iniziare.
Withdraw before leaving an active tournament.	Ritirati prima di lasciare un torneo in corso.
Waiting to update the bracket.	In attesa dell'aggiornamento del tabellone.
That player is still connected.	Quel giocatore è ancora connesso.
Tournament lobby closed.	Lobby del torneo chiusa.
Start tournament	Avvia torneo
Invite friends	Invita amici
Final	Finale
Semifinals	Semifinali
Quarterfinals	Quarti di finale
Conflicting results	Risultati in conflitto
Confrontation interrupted	Scontro interrotto
Forfeit	Sconfitta a tavolino
Champion	Campione
Ready for confrontation	Pronto per lo scontro
Play confrontation	Gioca lo scontro
Open Multiplayer > Tournament to start your confrontation.	Apri Multigiocatore > Torneo per iniziare il tuo scontro.
Withdraw	Ritirati
Download size: 	Dimensione del download: 
What's new	Novità
Updates	Aggiornamenti
Automatic updates	Aggiornamenti automatici
Checks for a new version when the launcher opens and downloads it. It is installed only when you restart to update, never during a match.	Cerca una nuova versione all'apertura del launcher e la scarica. Viene installata solo quando riavvii per aggiornare, mai durante una partita.
Installed version	Versione installata
Available version	Versione disponibile
Update channel	Canale di aggiornamento
Update status	Stato dell'aggiornamento
Check for updates	Cerca aggiornamenti
Looks for a new version now.	Cerca subito una nuova versione.
Check now	Cerca ora
Updates are not set up in this build.	Gli aggiornamenti non sono configurati in questa versione.
You have the latest version.	Hai l'ultima versione.
Not checked yet.	Non ancora verificato.
Automatic updates are off.	Gli aggiornamenti automatici sono disattivati.
This version changes online play: you meet online only players on the same version.	Questa versione cambia il gioco online: online incontri solo giocatori con la stessa versione.
 with Title Update #1 (	 con il Title Update #1 (
This port requires your own Super Street Fighter II Turbo HD Remix Xbox Live Arcade game package, installed with Install Game, and its Title Update #1, installed with Install Title Update.	Questo port richiede il tuo pacchetto Xbox Live Arcade di Super Street Fighter II Turbo HD Remix, installato con Installa gioco, e il suo Title Update #1, installato con Installa Title Update.
HD Remix Enhanced plays with Title Update #1 (	HD Remix Enhanced gira con il Title Update #1 (
). Click Install Title Update and select its package.	). Fai clic su Installa Title Update e scegli il suo pacchetto.
Title Update #1 needed	Serve il Title Update #1
Install Title Update #1 to play · GAME VER 	Installa il Title Update #1 per giocare · GAME VER 
Install the game package and Title Update #1 to play.	Installa il pacchetto del gioco e il Title Update #1 per giocare.
Done.	Fatto.
Nobody found with that name.	Nessuno trovato con quel nome.
That is you.	Sei tu.
Create an Online Match room first.	Crea prima una stanza di Partita online.
That room is no longer open.	Quella stanza non è più aperta.
Not available right now.	Non disponibile ora.
Friend requests are managed in the Epic Games launcher.	Le richieste di amicizia si gestiscono nell'Epic Games Launcher.
Casual rooms	Stanze amichevoli
Capacity	Capacità
Private room	Stanza privata
Create room	Crea stanza
Room	Stanza
Enter queue	Entra in coda
Leave queue	Esci dalla coda
Leave room	Esci dalla stanza
Rejoin queue after losing	Torna in coda dopo una sconfitta
Assign fighters	Assegna i combattenti
Watching	Spettatore
In queue	In coda
Fighting	In combattimento
Waiting for challenger	In attesa di uno sfidante
Epic player	Giocatore Epic
Speaking	Sta parlando
Volume	Volume
Epic player found.	Giocatore Epic trovato.
Wait a moment before searching again.	Attendi un momento prima di cercare di nuovo.
Epic player search is unavailable.	La ricerca dei giocatori Epic non è disponibile.
Exact Epic display name	Nome visualizzato Epic esatto
Search	Cerca
Epic friendship help	Aiuto per gli amici Epic
Manage friendships and pending requests in the Epic Games Mobile App or the Epic Games Launcher on Windows.	Gestisci amicizie e richieste in sospeso nell’app mobile di Epic Games o nel launcher di Epic Games su Windows.
Epic could not do that.	Epic non ha potuto farlo.
No friends yet. Add them from the Friends list (F6).	Ancora nessun amico. Aggiungili dalla lista amici (F6).
Players	Giocatori
Epic Social Overlay	Overlay social di Epic
Invite	Invita
Retry	Riprova
Friends are available with Online play on and an Epic account that shares its friends list.	Gli amici sono disponibili con il gioco online attivo e un account Epic che condivide la lista amici.
wants to be your friend	vuole essere tuo amico
request sent	richiesta inviata
No friends yet.	Ancora nessun amico.
B  Close	B  Chiudi
Opponent	Avversario
Send	Invia
Mute	Silenzia
CPU opponent colors	Colori dell'avversario CPU
Changes the CPU's colors in offline matches.	Cambia i colori della CPU nelle partite offline.
HD Remix Default	HD Remix predefiniti
Classic SFII Colors	Colori SFII classici
Random Colors	Colori casuali
Epic account	Account Epic
Not signed in. The Epic sign-in page opens when you play with Online play on.	Accesso non effettuato. La pagina di accesso Epic si apre quando giochi con il gioco online attivo.
Switch account	Cambia account
The Epic sign-in page opens the next time you play, to choose another account.	La pagina di accesso Epic si apre alla prossima partita, per scegliere un altro account.
Choose the account on the Epic sign-in page when you press Play.	Scegli l'account nella pagina di accesso Epic quando premi Gioca.
Sign out	Esci dall'account
Sign out of your Epic account on this PC?	Uscire dall'account Epic su questo PC?
Signed out. The next online start asks for an Epic account.	Disconnesso. Il prossimo avvio online chiederà un account Epic.
Could not save the sign-out. Check that the user data folder can be written.	Impossibile salvare l'uscita. Controlla che la cartella dei dati utente sia scrivibile.
Connection profile	Profilo di connessione
Used when you create the match; the other player gets the same. Competitive: delay 1, rollback 8. Balanced: delay 2, rollback 8. High Latency: delay 3, rollback 12, for distant players.	Usato quando crei la partita; l'altro giocatore riceve lo stesso. Competitive: delay 1, rollback 8. Balanced: delay 2, rollback 8. High Latency: delay 3, rollback 12, per giocatori lontani.
Competitive	Competitive
Balanced	Balanced
High Latency	High Latency
Input delay (this PC)	Ritardo input (questo PC)
Competitive only. 0 answers sooner and corrects more often; the profile's own value is 1.	Solo Competitive. 0 risponde prima e corregge più spesso; il valore del profilo è 1.
Profile (1)	Profilo (1)
Connection route	Percorso di connessione
Auto connects directly when both networks allow it and through Epic's relay otherwise. Direct and Relay force one of them; both players should choose the same.	Auto si collega direttamente quando entrambe le reti lo consentono, altrimenti tramite il relay di Epic. Direct e Relay ne impongono uno; entrambi i giocatori dovrebbero scegliere lo stesso.
Auto	Auto
Direct	Direct
Voice chat	Chat vocale
Lets lobbies offer voice. In a lobby, F9 turns your voice on and picks the microphone, output and volume; hold F8 to talk.	Permette alle lobby di offrire la voce. In una lobby, F9 attiva la tua voce e sceglie microfono, uscita e volume; tieni premuto F8 per parlare.
Friends and invites	Amici e inviti
In game: Shift+F3 opens the Epic overlay, F6 the friends list and invites, F7 the lobby chat and F9 voice.	In gioco: Maiusc+F3 apre l'overlay Epic, F6 la lista amici e gli inviti, F7 la chat della lobby e F9 la voce.
In game: F6 opens the friends list and invites, F7 the lobby chat and F9 voice.	In gioco: F6 apre la lista amici e gli inviti, F7 la chat della lobby e F9 la voce.
Online play signs in with your Epic Games account and remembers it. Only your Epic display name is shown to other players.	Il gioco online accede con il tuo account Epic Games e lo ricorda. Agli altri giocatori viene mostrato solo il tuo nome visualizzato Epic.
Repair available	Riparazione disponibile
 will be installed again.	 verrà installata di nuovo.
REPAIR NOW	RIPARA ORA
Check installation	Verifica installazione
Compares the port's files with the list its package installed.	Confronta i file del port con l'elenco installato dal suo pacchetto.
Check files	Verifica file
Installation	Installazione
Repair installation	Ripara installazione
Downloads this version again and replaces the port's files. Saves, settings, the Epic sign-in and the game files are kept.	Scarica di nuovo questa versione e sostituisce i file del port. Salvataggi, impostazioni, l'accesso Epic e i file del gioco vengono mantenuti.
Repair	Ripara
This copy has no file list to check (a development build or an AppImage).	Questa copia non ha un elenco di file da verificare (build di sviluppo o AppImage).
The file list could not be read.	Impossibile leggere l'elenco dei file.
 files checked: all intact.	 file verificati: tutti integri.
 of 	 su 
 files missing or damaged: 	 file mancanti o danneggiati: 
RecompLauncher installs the updates of this copy.	RecompLauncher installa gli aggiornamenti di questa copia.
Credits	Riconoscimenti
Special Thanks	Ringraziamenti speciali
Thank you for the original native recompilation that laid the foundation for this project.	Grazie per la ricompilazione nativa originale che ha gettato le basi di questo progetto.
Thank you for GGPO-Next and its contribution to rollback netcode and cross-platform online play.	Grazie per GGPO-Next e per il suo contributo al codice di rete con rollback e al gioco online multipiattaforma.
HD Remix Enhanced	HD Remix Enhanced
BTr-RJ	BTr-RJ
Saulob	Saulob
Rollback netcode	Netcode con rollback
GGPO-Next 1.1.0 by irregularthanis	GGPO-Next 1.1.0 di irregularthanis
Original GGPO	GGPO originale
Tony Cannon, GroundStorm Studios	Tony Cannon, GroundStorm Studios
Recompiler and runtime	Ricompilatore e runtime
ReXGlue SDK	ReXGlue SDK
Launcher interface	Interfaccia del launcher
TRG Launcher by TekRantGaming	TRG Launcher di TekRantGaming
Online services	Servizi online
Epic Online Services	Epic Online Services
Install manifest	Manifesto di installazione
RecompLauncher SDK	RecompLauncher SDK
Release and online patterns	Modelli di release e online
RedBaron_Recomp by BTr-RJ	RedBaron_Recomp di BTr-RJ
Super Street Fighter II Turbo HD Remix © Capcom	Super Street Fighter II Turbo HD Remix © Capcom
An unofficial fan project, not affiliated with or endorsed by Capcom or Epic Games. Street Fighter is a trademark of Capcom; Epic Online Services is a trademark of Epic Games, Inc. The licenses of the included libraries are in the licenses folder.	Un progetto amatoriale non ufficiale, non affiliato né approvato da Capcom o Epic Games. Street Fighter è un marchio di Capcom; Epic Online Services è un marchio di Epic Games, Inc. Le licenze delle librerie incluse sono nella cartella licenses.
github.com/irregularthanis/ggpo-next	github.com/irregularthanis/ggpo-next
github.com/BTr-RJ/HDRemixEnhanced	github.com/BTr-RJ/HDRemixEnhanced
Original code (GPL-2.0)	Codice originale (GPL-2.0)
HD Remix Enhanced runs Super Street Fighter II Turbo HD Remix for Xbox Live Arcade natively on PC, with rollback online play. No game code or assets are included: the game runs from your own game files.	HD Remix Enhanced esegue Super Street Fighter II Turbo HD Remix per Xbox Live Arcade in modo nativo su PC, con gioco online con rollback. Non è incluso codice né contenuto del gioco: il gioco funziona con i tuoi file.
Language	Lingua
Game Language	Lingua del gioco
Launcher Language	Lingua del launcher
The language of the game and of the online overlays while you play. Applied when the game starts.	La lingua del gioco e degli overlay online mentre giochi. Applicata all'avvio del gioco.
The language of the launcher, the installer and the updater. Applied at once.	La lingua del launcher, dell'installer e dell'aggiornamento. Applicata subito.
Turn on Ranked and Online Match, and the in-game ping readout.	Attiva le partite classificate e la Partita online, e l'indicatore del ping in gioco.
Start playing.	Avvia il gioco.
Install, verify or repair your game files.	Installa, verifica o ripara i file di gioco.
The game files are not ready: see Installation.	I file di gioco non sono pronti. Vai a Installazione.
Original Game Package	Pacchetto originale del gioco
Required for a new installation.	Obbligatorio per una nuova installazione.
Title Update	Aggiornamento del gioco
Supply your own copy of Title Update #1 (0.0.2.3) if it is missing or damaged.	Fornisci la tua copia dell’aggiornamento n. 1 (0.0.2.3) se manca o è danneggiata.
Title Update #1 is required to play offline and online.	L’aggiornamento n. 1 è richiesto per giocare offline e online.
Install or repair	Installa o ripara
Validate installation	Verifica installazione
Choose file	Scegli file
Change file	Cambia file
Clear selection	Cancella selezione
Game files verified	File di gioco verificati
Select your Original Game Package to install or repair the game files.	Seleziona il tuo pacchetto originale per installare o riparare il gioco.
Title Update #1 required	Aggiornamento n. 1 richiesto
Select your Title Update #1 package (0.0.2.3).	Seleziona il tuo pacchetto dell’aggiornamento n. 1 (0.0.2.3).
Compiling update locally	Compilazione locale dell’aggiornamento
ONLINE	ONLINE
GRAPHICS	GRAFICA
CONTROLS	COMANDI
AUDIO & VOICE	AUDIO E VOCE
ENHANCED	MIGLIORIE
INSTALLATION	INSTALLAZIONE
UPDATES	AGGIORNAMENTI
ABOUT	INFORMAZIONI
Audio & Voice	Audio e voce
Enhanced	Migliorie
LB/RB  Sections     Up/Down  Focus     A  Select     Esc  Back	LB/RB  Sezioni     Up/Down  Focus     A  Seleziona     Esc  Indietro
Not connected	Non connesso
Open installation	Apri installazione
Set up game	Configura gioco
Update settings	Impostazioni aggiornamenti
Installation mode and storage	Installazione e archiviazione
Back to installation	Torna all’installazione
Portable installation	Installazione portatile
Standard installation	Installazione standard
Open installation folder	Apri cartella di installazione
Requires MSVC x64, Windows SDK 26100, LLVM 20, CMake and Ninja.	Richiede MSVC x64, Windows SDK 26100, LLVM 20, CMake e Ninja.
Open HDRemixEnhanced.exe from the ZIP to change installation mode.	Apri HDRemixEnhanced.exe dallo ZIP estratto per cambiare modalità.
Choose portable folder	Scegli cartella portatile
Available space	Spazio disponibile
Destination already exists. No files were replaced.	Destinazione esistente. Nessun file sostituito.
This folder is not writable.	Cartella non scrivibile.
Copy installed game, saves and settings	Copia gioco, salvataggi e impostazioni
The original installation stays in place.	L’installazione originale viene mantenuta.
Copy and restart	Copia e riavvia
Create and restart	Crea e riavvia
Verifying files	Verifica dei file
Storage	Archiviazione
Measuring files...	Calcolo dimensioni…
Game and runtime	Gioco ed eseguibili
Build tools	Strumenti di compilazione
Temporary update files	File temporanei di aggiornamento
Reusable caches	Cache riutilizzabili
Installation and session logs	Log di installazione e sessione
Recoverable	Spazio recuperabile
Only installation logs over 30 days old are removed. Reusable caches stay.	Elimina solo i log di installazione di oltre 30 giorni. Conserva le cache.
Clean old logs	Rimuovi vecchi log
Not enough free disk space.	Spazio insufficiente.
Choose a different folder.	Scegli un’altra cartella.
Copy failed. Check permissions, free space and path length.	Copia fallita. Controlla permessi, spazio e percorso.
File verification failed.	Verifica del file fallita.
Copy cancelled.	Copia annullata.
Cannot copy links or inaccessible files.	Impossibile copiare link o file inaccessibili.
No installed runtime to copy.	Nessuna installazione da copiare.
Installation status	Stato dell’installazione
Checks the installed game files and reuses verified files.	Verifica i file di gioco installati e riutilizza quelli validi.
No file selected	Nessun file selezionato
Soundtrack changes apply the next time you start the game.	Le modifiche alla colonna sonora saranno applicate al prossimo avvio del gioco.
Create pack	Crea pacchetto
Create and select	Crea e seleziona
Edit pack	Modifica pacchetto
Close editor	Chiudi editor
Pack name	Nome pacchetto
Rename pack	Rinomina pacchetto
Delete pack	Elimina pacchetto
Delete this pack and its audio?	Eliminare il pacchetto e i suoi file audio?
Export ZIP	Esporta ZIP
Open exports folder	Apri cartella esportazioni
ZIP saved in custom_music/exports.	ZIP salvato in custom_music/exports.
Replace track	Sostituisci brano
Restore original track	Ripristina brano originale
Track volume	Volume brano
Loop start (ms)	Inizio ciclo (ms)
Loop end (ms)	Fine ciclo (ms)
Set both to zero to loop the whole file.	Imposta entrambi a zero per ripetere tutto il file.
Invalid loop	Ciclo non valido
Stop preview	Ferma anteprima
Save track	Salva brano
Track saved.	Brano salvato.
Pack saved.	Pacchetto salvato.
Pack removed.	Pacchetto eliminato.
Saved	Salvato
Custom	Personalizzato
track	brano
Character select	Scelta personaggio
Fight intro	Inizio incontro
Results	Risultati
Title / menus / lobby	Titolo / menu / sala
Training	Allenamento
Build files	File di compilazione
Installation data	Dati di installazione
Generated code	Codice generato
Intermediate files	File intermedi
Refresh storage	Aggiorna spazio
Include build tools	Includi strumenti di compilazione
Repair or updates may download the tools again.	Riparazioni o aggiornamenti possono scaricare nuovamente gli strumenti.
The next build will regenerate these files. Your game and saves stay installed.	La prossima compilazione ricreerà i file. Il gioco e i salvataggi restano installati.
Shared files are excluded from the estimate.	La stima esclude i file condivisi.
Confirm cleanup	Conferma pulizia
Clean build files	Pulisci file di compilazione
Cleanup complete.	Pulizia completata.
Some files are in use. Close the game and try again.	Alcuni file sono in uso. Chiudi il gioco e riprova.
Working...	Elaborazione...
Ready	Pronto
Unavailable	Non disponibile
Invalid file	File non valido
Missing	Mancante
Open character folder	Apri cartella personaggi
Import character files	Importa file dei personaggi
Enable Evil Ryu	Abilita Evil Ryu
Enable Violent Ken	Abilita Violent Ken
When available	Quando disponibile
Use a local v0.4.0 ZIP	Usa ZIP locale della v0.4.0
Character repair failed. Reinstall the official package. See About > Diagnostics.	Riparazione dei personaggi non riuscita. Reinstalla il pacchetto ufficiale. Vedi Informazioni > Diagnostica.
Check character files	Verifica file dei personaggi
Copy your required character files here. Enabling the option alone does not install them.	Copia qui i file richiesti per i personaggi. Attivare l’opzione non li installa.
Online play requires compatible files on both sides.	Per giocare online servono file compatibili da entrambe le parti.
Off discards normal session logs. Crash, setup and update reports may remain.	Se disattivato scarta i log normali. Possono restare report di errori, installazione e aggiornamento.
The last launch did not finish. Try Play or repair the installation.	Ultimo avvio incompleto. Riprova o ripara l’installazione.
Open Marquee once with --ssf2t_show_launcher=true.	Apri Marquee una volta con --ssf2t_show_launcher=true.
bgm_03 (low health)	bgm_03 (poca energia)
bgm_05 (low health)	bgm_05 (poca energia)
bgm_07 (low health)	bgm_07 (poca energia)
bgm_13 (low health)	bgm_13 (poca energia)
Classic Arcade player color	Colore del giocatore in Classic Arcade
Use the classic color for your fighter in Classic Arcade.	Usa il colore classico per il tuo lottatore in Classic Arcade.
File logging	Registrazione su file
Essential	Essenziale
Detailed	Dettagliato
Applies on next launch.	Si applica al prossimo avvio.
Off writes no project logs. The system may keep its own reports.	Disattivato blocca i registri del progetto. Il sistema può conservare i propri rapporti.
Essential keeps failures and setup reports. Detailed also keeps session logs.	Essenziale conserva i rapporti di errore e installazione. Dettagliato conserva anche i registri delle sessioni.
Custom Soundtrack	Colonna sonora personalizzata
Custom Music	Musica personalizzata
Soundtrack Pack	Pacchetto musicale
Original Soundtrack	Colonna sonora originale
Import Soundtrack Pack	Importa pacchetto musicale
Open Soundtrack Packs Folder	Apri cartella dei pacchetti
Refresh Soundtrack Packs	Aggiorna pacchetti
Invalid soundtrack pack	Pacchetto non valido
Replace soundtrack pack?	Sostituire il pacchetto?
Music volume	Volume musica
tracks	brani
Game audio	Audio di gioco
Adjust music and sound effects in the game's options.	Regola musica ed effetti sonori nelle opzioni di gioco.
Choose the microphone and speakers in the voice panel during an online session.	Scegli microfono e altoparlanti nel pannello vocale durante una sessione online.
Version status	Stato della versione
View release	Mostra versione
Repair and recovery	Riparazione e ripristino
Akuma, Evil Ryu and Violent Ken are in an Online Match only when both players have them on. Turn them on in Enhanced.	Akuma, Evil Ryu e Violent Ken sono disponibili online se entrambi i giocatori li attivano in Migliorie.
Mute game audio	Disattiva audio di gioco
Silence the game without changing voice chat.	Disattiva l’audio di gioco senza cambiare la chat vocale.
Save States	Stati salvati
Quick Save	Salvataggio rapido
Quick Load	Caricamento rapido
Slot %d	Slot %d
Empty	Vuoto
Invalid state	Stato non valido
Load	Carica
Cancel loading	Annulla caricamento
Stage %d - Campaign %d - Difficulty %d	Scenario %d - Campagna %d - Difficoltà %d
Arcade only.	Solo Arcade.
Loading state...	Caricamento stato...
Could not initialize the saved fight resources.	Impossibile inizializzare le risorse dello scontro salvato.
Could not restore the saved fight state.	Impossibile ripristinare lo scontro salvato.
Offline Arcade: F4 opens slots. Back + Start opens slots with a controller.	Arcade offline: F4 apre gli slot. Con il controller, usa Back + Start.
Open the save-state slots.	Apre gli slot degli stati salvati.
Saves to the Quick Save slot.	Salva nello slot rapido.
Loads the Quick Save slot. Disabled online.	Carica lo slot rapido. Disattivato online.
Save States are available in Arcade.	Gli stati salvati sono disponibili in Arcade.
Arcade campaign recording started.	Registrazione della campagna Arcade avviata.
Saving state...	Salvataggio dello stato...
State saved.	Stato salvato.
Reading state...	Lettura dello stato...
Preparing Arcade...	Preparazione di Arcade...
Restoring Arcade...	Ripristino di Arcade...
State loaded.	Stato caricato.
Loading cancelled.	Caricamento annullato.
Save States are disabled during online sessions.	Gli stati salvati sono disattivati durante le sessioni online.
A save-state operation is already in progress.	È già in corso un’operazione su uno stato salvato.
Start an Arcade campaign before saving.	Avvia una campagna Arcade prima di salvare.
The restored state did not match. Loading was stopped.	Lo stato ripristinato non corrisponde. Caricamento interrotto.
This state is incompatible with the current game, architecture or gameplay settings.	Questo stato non è compatibile con il gioco, l’architettura o le impostazioni attuali.
Gameplay settings changed. Start a new campaign before saving.	Le impostazioni di gioco sono cambiate. Avvia una nuova campagna prima di salvare.
Could not initialize a repeatable Arcade campaign.	Impossibile preparare la campagna Arcade per il ripristino.
Save-state integrity check failed	Verifica di integrità dello stato non riuscita
Save-state slot is empty or unreadable	Lo slot è vuoto o illeggibile
Choose different keys for Save States, Quick Save and Quick Load.	Scegli tasti diversi per gli stati, il salvataggio rapido e il caricamento rapido.

Reach the main menu before loading a state.	Accedi al menu principale prima di caricare uno stato.
)ITIT";

}  // namespace ssf2t::localization
