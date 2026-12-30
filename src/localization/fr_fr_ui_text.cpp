// French (fr-FR) text of the launcher, the installer, the updater and the in-game overlays. Each row is the English
// text, a tab and its translation, in the order and with the placeholders of pt_br_ui_text.cpp. A row equal to the
// English text keeps it (names, technical terms); a text missing here shows in English.
namespace ssf2t::localization {

extern const char kFrUiTextTsv[];

const char kFrUiTextTsv[] = R"FRFR(Play	Jouer
Check the game files and start playing.	Vérifiez les fichiers du jeu et commencez à jouer.
Display	Affichage
Window, monitor and how the picture fits your screen.	Fenêtre, écran et adaptation de l'image à votre écran.
Graphics	Graphismes
Graphics card, render resolution, anti-aliasing and texture filtering.	Carte graphique, résolution de rendu, anticrénelage et filtrage des textures.
Gameplay	Jouabilité
Language, and what the window shows while you play.	Langue, et ce que la fenêtre affiche pendant le jeu.
Online	En ligne
Add friends and see who is online. Play them from Multiplayer > Online Match.	Ajoutez des amis et voyez qui est en ligne. Affrontez-les depuis Multijoueur > Match en ligne.
Achievements	Succès
Your achievements on this PC.	Vos succès sur ce PC.
Controls	Commandes
Controller and keyboard.	Manette et clavier.
About	À propos
About this port, and where your files and settings live.	À propos de ce portage, et où se trouvent vos fichiers et réglages.
Play applies the changes. Save keeps them without starting.	Jouer applique les changements. Enregistrer les garde sans lancer le jeu.
Enter  Play     Alt+F4  Quit     Ctrl+S  Save	Entrée  Jouer     Alt+F4  Quitter     Ctrl+S  Enregistrer
PC PORT   ·   	PC PORT   ·   
Settings saved. Starting game...	Réglages enregistrés. Lancement du jeu...
Could not restart the game. Press Play to try again.	Impossible de relancer le jeu. Appuyez sur Jouer pour réessayer.
Wait for the current install to finish.	Attendez la fin de l'installation en cours.
Wait for the install to finish.	Attendez la fin de l'installation.
The game files are not ready: see the Play page.	Les fichiers du jeu ne sont pas prêts : voir la page Jouer.
Installing game files	Installation des fichiers du jeu
No game folder was given: start the game with --game_data_root.	Aucun dossier de jeu indiqué : lancez le jeu avec --game_data_root.
Game package	Paquet du jeu
Title ID: 584108A4. This port requires your own Xbox Live Arcade game package (Install Game). Title Update #1 is optional (Install Title Update) and plays the updated game version 0.0.2.3; removing it returns to version 0.0.1.3. Settings, saves and achievements are kept either way. No game files or Title Update files are included with this port.	Title ID : 584108A4. Ce portage nécessite votre propre paquet Xbox Live Arcade du jeu (Installer le jeu). Le Title Update #1 est facultatif (Installer le Title Update) et lance la version 0.0.2.3 du jeu ; le retirer revient à la version 0.0.1.3. Les réglages, sauvegardes et succès sont conservés dans les deux cas. Aucun fichier du jeu ni du Title Update n'est inclus avec ce portage.
Select the Super Street Fighter II Turbo HD Remix Xbox Live Arcade package	Sélectionnez le paquet Xbox Live Arcade de Super Street Fighter II Turbo HD Remix
Select the Super Street Fighter II Turbo HD Remix Title Update #1 package	Sélectionnez le paquet Title Update #1 de Super Street Fighter II Turbo HD Remix
Xbox 360 package	Paquet Xbox 360
All files	Tous les fichiers
Could not open the file picker. Install xdg-desktop-portal, zenity, or kdialog.	Impossible d'ouvrir le sélecteur de fichiers. Installez xdg-desktop-portal, zenity ou kdialog.
Reading package...	Lecture du paquet...
Install failed: 	Échec de l'installation : 
. 	. 
Display mode	Mode d'affichage
How the game starts. Borderless Fullscreen fills the monitor. F11 switches while playing.	Comment le jeu démarre. Plein écran sans bordure remplit l'écran. F11 bascule pendant le jeu.
Windowed	Fenêtré
Borderless Fullscreen	Plein écran sans bordure
Window size	Taille de la fenêtre
The game window's size in Windowed mode.	La taille de la fenêtre du jeu en mode Fenêtré.
Monitor	Écran
The display the game opens on.	L'écran sur lequel le jeu s'ouvre.
Aspect Ratio	Format d'image
Sets the game's target rendering format and the Window size choices.	Définit le format de rendu visé par le jeu et les choix de taille de fenêtre.
16:9 Original	16:9 Original
21:9 Ultrawide	21:9 Ultra-large
32:9 Super Ultrawide	32:9 Super ultra-large
VSync	VSync
On prevents tearing. Off allows it, for the lowest latency and G-Sync/FreeSync.	Activé empêche le déchirement. Désactivé l'autorise, pour la latence la plus faible et G-Sync/FreeSync.
Off	Désactivé
On	Activé
Presentation	Présentation
Controls how the rendered image fits a window or display with a different aspect ratio.	Règle comment l'image rendue s'adapte à une fenêtre ou un écran d'un autre format.
Letterbox	Bandes noires
Stretch	Étirer
Fight Area	Zone de combat
Original keeps the game's original fight framing. Fill 16:9 expands the fight area to use the full 16:9 frame and removes the black borders from Character Select and VS.	Original garde le cadrage de combat d'origine. Remplir 16:9 étend la zone de combat à tout le cadre 16:9 et retire les bordures noires de la sélection des personnages et de l'écran VS.
Original	Original
Fill 16:9	Remplir 16:9
Default	Par défaut
   (	   (
 on screen)	 à l'écran)
Display 	Écran 
 (not connected)	 (non connecté)
 (primary)	 (principal)
Graphics card	Carte graphique
Selects which GPU renders the game and restarts the game window.	Choisit le GPU qui affiche le jeu et redémarre la fenêtre du jeu.
Render resolution	Résolution de rendu
Draws the game at a multiple of its own picture, then scales it to the window. Higher is sharper and costs more GPU time. Window size is separate.	Dessine le jeu à un multiple de sa propre image, puis l'adapte à la fenêtre. Plus haut est plus net et demande plus au GPU. La taille de la fenêtre est séparée.
 — Recommended for 1440p	 — Recommandé pour 1440p
Internal render resolution	Résolution de rendu interne
Renders the game internally at a lower resolution, then scales it to the selected render resolution. Lower values improve GPU performance but reduce image sharpness.	Rend le jeu en interne à une résolution plus basse, puis l'adapte à la résolution de rendu choisie. Des valeurs basses améliorent les performances du GPU mais réduisent la netteté.
100% Native	100 % Natif
75% Performance	75 % Performance
50% Low-end	50 % Petite config
Internal render resolution: 	Résolution de rendu interne : 
Anti-aliasing	Anticrénelage
Smooths jagged edges after the frame is drawn. Extreme is softer but cleaner.	Lisse les bords crénelés une fois l'image dessinée. Extrême est plus doux mais plus propre.
FXAA	FXAA
FXAA Extreme	FXAA Extrême
Multisampling	Multiéchantillonnage
Any parts of the scene the game draws with multisampling cannot be turned off. 2× MSAA is fastest; try 4× only if the 2× parts show graphics problems.	Les parties de la scène que le jeu dessine en multiéchantillonnage ne peuvent pas être désactivées. 2× MSAA est le plus rapide ; essayez 4× seulement si les parties en 2× ont des problèmes graphiques.
2× MSAA	2× MSAA
4× MSAA (Compatibility)	4× MSAA (Compatibilité)
Texture filtering	Filtrage des textures
Anisotropic filtering keeps textures sharp at oblique angles. Game leaves it to the game.	Le filtrage anisotrope garde les textures nettes vues de biais. Jeu laisse le choix au jeu.
Game	Jeu
Skip intro	Passer l'intro
Enable Akuma	Activer Akuma
Unlocks the original Akuma on Character Select without the secret input sequence.	Débloque Akuma d'origine dans la sélection des personnages sans la séquence secrète.
Enable Evil Ryu and Violent Ken	Activer Evil Ryu et Violent Ken
Adds Evil Ryu and Violent Ken as selectable fighters. The original roster stays available.	Ajoute Evil Ryu et Violent Ken comme combattants jouables. La liste d'origine reste disponible.
Akuma bug fixes	Corrections d'Akuma
Experimental. Fixes HD Remix Akuma bugs documented by designer David Sirlin: red fireball startup, Dragon Punch startup and the Raging Demon escape after blockstun. Classic Akuma and online matches stay original.	Expérimental. Corrige les bugs d'Akuma de HD Remix documentés par le concepteur David Sirlin : démarrage de la boule de feu rouge, démarrage du Dragon Punch et l'échappatoire au Raging Demon après une garde. Akuma Classic et les matchs en ligne restent d'origine.
Evil Ryu and Violent Ken are unavailable: required character files are missing or damaged. Reinstall this release.	Evil Ryu et Violent Ken sont indisponibles : des fichiers de personnage requis sont absents ou endommagés. Réinstallez cette version.
Evil Ryu is unavailable: required character files are missing or damaged. Reinstall this release.	Evil Ryu est indisponible : des fichiers de personnage requis sont absents ou endommagés. Réinstallez cette version.
Violent Ken is unavailable: required character files are missing or damaged. Reinstall this release.	Violent Ken est indisponible : des fichiers de personnage requis sont absents ou endommagés. Réinstallez cette version.
Start directly at the title screen	Démarrer directement à l'écran titre
Frame rate in title	Images/s dans le titre
Shows the game's frame rate in the window title: Super Street Fighter II Turbo HD Remix | FPS: 60.00	Affiche les images par seconde du jeu dans le titre de la fenêtre : Super Street Fighter II Turbo HD Remix | FPS: 60.00
Render resolution in title	Résolution dans le titre
Shows the game's render resolution in the window title	Affiche la résolution de rendu du jeu dans le titre de la fenêtre
Frame counter	Compteur d'images
Shows the game's frame rate in the corner. F2 switches it while playing.	Affiche les images par seconde dans un coin. F2 le bascule pendant le jeu.
Hidden	Masqué
Shown	Affiché
Infinite Time	Temps infini
Prevents the fight timer from decreasing. F10 toggles it while playing.	Empêche le chrono du combat de diminuer. F10 le bascule pendant le jeu.
Infinite Time is disabled while Online play is enabled.	Le temps infini est désactivé quand le jeu en ligne est activé.
Infinite Time: On	Temps infini : activé
Infinite Time: Off	Temps infini : désactivé
Netplay Determinism Test	Test de déterminisme réseau
Developer: runs rollback save/load/resimulation checks during Local Versus matches.	Développeur : lance des vérifications de sauvegarde, chargement et resimulation du rollback pendant les matchs Versus locaux.
Netplay Test	Test réseau
Developer: plays one Local Versus fight against another instance of the game over UDP. Host waits for a peer; Join connects to Peer Address. Both instances must be the same game version.	Développeur : joue un combat Versus local contre une autre instance du jeu en UDP. Hôte attend un pair ; Rejoindre se connecte à l'adresse du pair. Les deux instances doivent avoir la même version du jeu.
Host	Hôte
Join	Rejoindre
Peer Address	Adresse du pair
IPv4 address of the Host instance. Shown only when Join is selected.	Adresse IPv4 de l'instance hôte. Affichée seulement quand Rejoindre est choisi.
Local player names	Noms des joueurs locaux
Names shown in Local Match. Online Match uses your Online name.	Noms affichés en Match local. Le Match en ligne utilise votre nom en ligne.
Player 1	Joueur 1
Player 2	Joueur 2
Up to 15 characters.	Jusqu'à 15 caractères.
Enter a name.	Saisissez un nom.
Maximum 15 characters.	15 caractères maximum.
Name is too long for the game (15-byte limit).	Nom trop long pour le jeu (limite de 15 octets).
That name has a character that cannot be used.	Ce nom contient un caractère interdit.
Online play	Jeu en ligne
Lets the game's own Online Match menu create and join matches. Players meet through the online service; the fight itself runs directly between your PCs.	Permet au menu Match en ligne du jeu de créer et rejoindre des matchs. Les joueurs se retrouvent via le service en ligne ; le combat lui-même se déroule directement entre vos PC.
Online name	Nom en ligne
What other players see: up to 16 letters, digits, - or _.	Ce que voient les autres joueurs : jusqu'à 16 lettres, chiffres, - ou _.
Ping display	Affichage du ping
Shows the round trip to the other player in game. F3 switches it while playing.	Affiche l'aller-retour vers l'autre joueur en jeu. F3 le bascule pendant le jeu.
Run the Connection test on the Online page before playing online.	Lancez le test de connexion sur la page En ligne avant de jouer en ligne.
Connection test required	Test de connexion requis
Install the game to see its achievements.	Installez le jeu pour voir ses succès.
The achievements could not be read from the game files.	Les succès n'ont pas pu être lus dans les fichiers du jeu.
%d / %d unlocked	%d / %d débloqués
%d / %d unlocked     %d / %d G	%d / %d débloqués     %d / %d G
UNLOCKED	DÉBLOQUÉ
Controller	Manette
Automatic: Xbox controllers work without setup.	Automatique : les manettes Xbox fonctionnent sans réglage.
Keyboard	Clavier
Use the keyboard for gameplay controls together with the controller.	Utilisez le clavier pour les commandes de jeu en plus de la manette.
Keyboard defaults	Clavier par défaut
Puts the keyboard controls back to their standard layout.	Remet les commandes du clavier à leur disposition standard.
Reset to defaults	Rétablir par défaut
Put every key back to its default?	Remettre chaque touche par défaut ?
Reset	Rétablir
Keyboard controls reset to defaults.	Commandes du clavier rétablies par défaut.
Keyboard controls	Commandes du clavier
Click a key, then press the new one. Esc cancels.	Cliquez sur une touche, puis appuyez sur la nouvelle. Échap annule.
That key cannot be used.	Cette touche ne peut pas être utilisée.
Left bumper	Bouton LB
Right bumper	Bouton RB
Left trigger	Gâchette gauche
Right trigger	Gâchette droite
Left stick up	Stick gauche haut
Left stick down	Stick gauche bas
Left stick left	Stick gauche gauche
Left stick right	Stick gauche droite
Left stick press	Clic stick gauche
Right stick up	Stick droit haut
Right stick down	Stick droit bas
Right stick left	Stick droit gauche
Right stick right	Stick droit droite
Right stick press	Clic stick droit
D-pad up	Croix haut
D-pad down	Croix bas
D-pad left	Croix gauche
D-pad right	Croix droite
View / Back	Affichage / Retour
Menu / Start	Menu / Start
None	Aucun
 or 	 ou 
Show this launcher	Afficher ce launcher
Off starts the game directly. Hold Shift while starting to bring it back.	Désactivé lance le jeu directement. Maintenez Maj au démarrage pour le réafficher.
At startup	Au démarrage
Reset settings	Réinitialiser les réglages
Put every setting back to its default.	Remet chaque réglage par défaut.
Reset all settings	Réinitialiser tous les réglages
Put every setting back to its default?	Remettre chaque réglage par défaut ?
Settings reset to defaults.	Réglages remis par défaut.
Press a key...  (Esc cancels)	Appuyez sur une touche...  (Échap annule)
(none)	(aucune)
Cancel	Annuler
Confirm	Confirmer
Back	Retour
Quit	Quitter
Save	Enregistrer
PLAY	JOUER
Settings saved.	Réglages enregistrés.
Could not save the settings.	Impossible d'enregistrer les réglages.
Game files	Fichiers du jeu
Where the game data is read from.	D'où les données du jeu sont lues.
Open game folder	Ouvrir le dossier du jeu
Saves and settings	Sauvegardes et réglages
Open data folder	Ouvrir le dossier des données
Saves and settings are stored in the previous system folder, because moving them into the portable user_data folder failed. It is tried again at the next start	Les sauvegardes et réglages sont dans l'ancien dossier système, car leur déplacement vers le dossier portable user_data a échoué. Nouvel essai au prochain démarrage
Saves and settings are stored in the system user data folder, because the portable user_data folder is not writable	Les sauvegardes et réglages sont dans le dossier de données utilisateur du système, car le dossier portable user_data n'est pas accessible en écriture
Saves and settings are stored in the folder given by --user_data_root	Les sauvegardes et réglages sont dans le dossier indiqué par --user_data_root
Saves and settings are stored in the portable user_data folder	Les sauvegardes et réglages sont dans le dossier portable user_data
Settings file	Fichier de réglages
Your launcher choices, as plain text. Loaded after ssf2t_hd_remix.toml.	Vos choix du launcher, en texte brut. Chargé après ssf2t_hd_remix.toml.
Show settings file	Afficher le fichier de réglages
Diagnostics	Diagnostic
Detailed logging	Journalisation détaillée
Keeps logs for normal sessions. Crash diagnostics are always preserved.	Garde les journaux des sessions normales. Les diagnostics de plantage sont toujours conservés.
Logs folder	Dossier des journaux
Open the folder containing session and crash logs	Ouvre le dossier des journaux de session et de plantage
Open logs folder	Ouvrir le dossier des journaux
Port version	Version du portage
Libraries	Bibliothèques
Xbox Live Arcade, title 584108A4, game version 	Xbox Live Arcade, titre 584108A4, version du jeu 
 (Title Update #1)	 (Title Update #1)
Reinstall Game	Réinstaller le jeu
Install Game	Installer le jeu
Remove Title Update	Retirer le Title Update
Install Title Update	Installer le Title Update
Extracting game files...	Extraction des fichiers du jeu...
Verifying installation...	Vérification de l'installation...
Finishing...	Finalisation...
Extracting the Title Update...	Extraction du Title Update...
Verifying the Title Update...	Vérification du Title Update...
Game installed	Jeu installé
Press Play to start the game.	Appuyez sur Jouer pour lancer le jeu.
Install cancelled	Installation annulée
The game files were not changed.	Les fichiers du jeu n'ont pas été modifiés.
No game folder	Aucun dossier de jeu
Start the game with --game_data_root to choose where the game files go.	Lancez le jeu avec --game_data_root pour choisir où vont les fichiers du jeu.
Game folder not empty	Dossier du jeu non vide
The game folder holds other files, so it was not replaced.	Le dossier du jeu contient d'autres fichiers, il n'a donc pas été remplacé.
Could not open the file	Impossible d'ouvrir le fichier
Check that the file exists and that it is not in use.	Vérifiez que le fichier existe et qu'il n'est pas utilisé.
Not an Xbox 360 package	Pas un paquet Xbox 360
The selected file is not an Xbox 360 content package.	Le fichier choisi n'est pas un paquet de contenu Xbox 360.
Wrong package	Mauvais paquet
This is not a Super Street Fighter II Turbo HD Remix package.	Ce n'est pas un paquet de Super Street Fighter II Turbo HD Remix.
Unsupported package	Paquet non pris en charge
This package uses a layout the installer cannot read.	Ce paquet utilise une structure que l'installateur ne sait pas lire.
Damaged package	Paquet endommagé
The package is damaged or incomplete. Check the file and try again.	Le paquet est endommagé ou incomplet. Vérifiez le fichier et réessayez.
Not enough disk space	Espace disque insuffisant
Free up space next to the game files and try again.	Libérez de l'espace à côté des fichiers du jeu et réessayez.
Could not write the game files	Impossible d'écrire les fichiers du jeu
Check that the game folder is writable and not in use.	Vérifiez que le dossier du jeu est accessible en écriture et non utilisé.
Incompatible online builds. Update both games.	Versions en ligne incompatibles. Mettez les deux jeux à jour.
The game title updates do not match.	Les mises à jour du jeu diffèrent.
The lobby is no longer available.	Le salon n’est plus disponible.
The opponent disconnected.	Votre adversaire s’est déconnecté.
Invitation expired or lobby unavailable.	Invitation expirée ou salon indisponible.
Leave this lobby? If you host it, the other players will be disconnected.	Quitter le salon ? Si vous l’hébergez, les autres joueurs seront déconnectés.
Leave and join	Quitter et rejoindre
Different version of the game	Autre version du jeu
This port requires the supported Super Street Fighter II Turbo HD Remix Xbox Live Arcade release, game version 0.0.1.3.	Ce portage nécessite la version Xbox Live Arcade prise en charge de Super Street Fighter II Turbo HD Remix, version du jeu 0.0.1.3.
Game files missing	Fichiers du jeu manquants
The package does not contain the game files this port needs.	Le paquet ne contient pas les fichiers du jeu dont ce portage a besoin.
Not the game package	Pas le paquet du jeu
This package is neither the game nor its Title Update. Install the Xbox Live Arcade game package, or Title Update #1.	Ce paquet n'est ni le jeu ni son Title Update. Installez le paquet Xbox Live Arcade du jeu, ou le Title Update #1.
Unsupported Title Update	Title Update non pris en charge
This port supports Super Street Fighter II Turbo HD Remix Title Update #1, which updates the game to version 0.0.2.3.	Ce portage prend en charge le Title Update #1 de Super Street Fighter II Turbo HD Remix, qui met le jeu à la version 0.0.2.3.
This is a Title Update package	C'est un paquet Title Update
Use Install Title Update to install it.	Utilisez Installer le Title Update pour l'installer.
This is the Xbox Live Arcade game package	C'est le paquet Xbox Live Arcade du jeu
Use Install Game to install it.	Utilisez Installer le jeu pour l'installer.
Install failed	Échec de l'installation
\nDetected game version: 	\nVersion du jeu détectée : 
\nExpected game version: 	\nVersion du jeu attendue : 
unknown	inconnue
Title Update #1 installed	Title Update #1 installé
Game package installed	Paquet du jeu installé
Now install the Xbox Live Arcade game package the same way.	Installez maintenant le paquet Xbox Live Arcade du jeu de la même façon.
See the Play page for the files that are still needed.	Voir la page Jouer pour les fichiers encore nécessaires.
Title Update #1 not installed	Title Update #1 non installé
There was nothing to remove.	Il n'y avait rien à retirer.
Title Update #1 removed	Title Update #1 retiré
The game is back to version 	Le jeu est revenu à la version 
. Click Install Title Update to reinstall it.	. Cliquez sur Installer le Title Update pour le réinstaller.
Install the game package to play.	Installez le paquet du jeu pour jouer.
Title Update not playable here	Title Update non jouable ici
Remove it to play GAME VER 	Retirez-le pour jouer à GAME VER 
 · TITLE ID 	 · TITLE ID 
Ready to play · Title Update #1	Prêt à jouer · Title Update #1
Ready to play	Prêt à jouer
GAME VER 	GAME VER 
Game package needed	Paquet du jeu requis
Title Update #1 installed · GAME VER target 	Title Update #1 installé · GAME VER cible 
Different Title Update	Autre Title Update
TITLE UPDATE 	TITLE UPDATE 
 · TARGET 	 · CIBLE 
Install the game package to play. Title Update #1 is optional.	Installez le paquet du jeu pour jouer. Le Title Update #1 est facultatif.
This port needs game version 	Ce portage nécessite la version du jeu 
; Title Update #1 (	; Title Update #1 (
) is optional.	) est facultatif.
The installed default.xex is 	Le default.xex installé est 
not a supported game executable	un exécutable du jeu non pris en charge
version 	version 
, CRC32 	, CRC32 
The installed default.xexp 	Le default.xexp installé 
is not a supported Title Update	n'est pas un Title Update pris en charge
updates the game to 	met le jeu à 
. Click Remove Title Update, or install the supported Title Update #1 over it. 	. Cliquez sur Retirer le Title Update, ou installez par-dessus le Title Update #1 pris en charge. 
The Title Update is installed and will be kept. Click Install Game and select the Xbox Live Arcade game package. 	Le Title Update est installé et sera conservé. Cliquez sur Installer le jeu et choisissez le paquet Xbox Live Arcade du jeu. 
This port requires your own Super Street Fighter II Turbo HD Remix Xbox Live Arcade game package, installed with Install Game. Title Update #1 is optional and is installed with Install Title Update.	Ce portage nécessite votre propre paquet Xbox Live Arcade de Super Street Fighter II Turbo HD Remix, installé avec Installer le jeu. Le Title Update #1 est facultatif et s'installe avec Installer le Title Update.
This copy of the program cannot run the installed Title Update. Click Remove Title Update to play game version 	Cette copie du programme ne peut pas lancer le Title Update installé. Cliquez sur Retirer le Title Update pour jouer à la version du jeu 
The game executable loaded as version 	L'exécutable du jeu a été chargé en version 
, but the installed game files call for version 	, mais les fichiers du jeu installés demandent la version 
. Reinstall the game package from the launcher's Play page.	. Réinstallez le paquet du jeu depuis la page Jouer du launcher.
Checking for updates	Recherche de mises à jour
Update available	Mise à jour disponible
Downloading installation files	Téléchargement des fichiers d’installation
Elapsed time	Temps écoulé
Installation failed	Échec de l’installation
Could not start the installed game. Open Installation to repair it.	Impossible de lancer le jeu installé. Ouvrez Installation pour le réparer.
Compiling HD Remix Enhanced	Compilation de HD Remix Enhanced
Validating your original game and Title Update	Vérification du jeu original et de sa mise à jour
Generating recompiled code from your game	Génération du code à partir de vos fichiers
Preparing the pinned Linux toolchain	Préparation des outils de compilation Linux
Extracting the Linux toolchain	Extraction des outils de compilation Linux
Preparing CMake and Ninja	Préparation de CMake et Ninja
Preparing LLVM 20.1.8	Préparation de LLVM 20.1.8
Build ready	Compilation terminée
Downloading update	Téléchargement de la mise à jour
Verifying update	Vérification de la mise à jour
Update ready	Mise à jour prête
Update check failed	Échec de la recherche de mises à jour
Update failed	Échec de la mise à jour
Release notes	Notes de version
Contacting GitHub...	Connexion à GitHub...
Version 	Version 
 is available	 est disponible
You are using 	Vous utilisez 
UPDATE NOW	METTRE À JOUR
Automatic installation is not available.	L'installation automatique n'est pas disponible.
Downloading update 	Téléchargement de la mise à jour 
Checking the download and preparing the files.	Vérification du téléchargement et préparation des fichiers.
 is ready. The launcher will restart.	 est prête. Le launcher va redémarrer.
RESTART TO UPDATE	REDÉMARRER POUR METTRE À JOUR
Check your connection and try again.	Vérifiez votre connexion et réessayez.
RETRY	RÉESSAYER
The update helper is missing from this installation. Reinstall this release to enable automatic updates.	L'assistant de mise à jour est absent de cette installation. Réinstallez cette version pour activer les mises à jour automatiques.
Automatic installation is available in the AppImage build.	L'installation automatique est disponible dans la version AppImage.
Automatic installation is not available in this build.	L'installation automatique n'est pas disponible dans cette version.
The release response is too large.	La réponse de la version est trop volumineuse.
This build's version could not be read.	La version de ce programme n'a pas pu être lue.
The update address is not secure.	L'adresse de mise à jour n'est pas sécurisée.
The update response could not be read.	La réponse de mise à jour n'a pas pu être lue.
The updater has no package name for this build.	Le système de mise à jour n'a pas de nom de paquet pour cette version.
The latest release does not include 	La dernière version ne contient pas 
The update package address is not secure.	L'adresse du paquet de mise à jour n'est pas sécurisée.
The update package has an invalid size.	Le paquet de mise à jour a une taille invalide.
The checksum address is not secure.	L'adresse de la somme de contrôle n'est pas sécurisée.
The update check could not start.	La recherche de mises à jour n'a pas pu démarrer.
The update check failed.	La recherche de mises à jour a échoué.
The published checksum file does not match its own digest.	Le fichier de sommes de contrôle publié ne correspond pas à sa propre empreinte.
The published checksum file is not valid.	Le fichier de sommes de contrôle publié n'est pas valide.
The release does not provide a trusted SHA-256 checksum.	La version ne fournit pas de somme de contrôle SHA-256 fiable.
The update download is incomplete.	Le téléchargement de la mise à jour est incomplet.
The downloaded update does not match its SHA-256 checksum.	La mise à jour téléchargée ne correspond pas à sa somme de contrôle SHA-256.
Cannot write the update manifest.	Impossible d'écrire le manifeste de mise à jour.
The update download could not start.	Le téléchargement de la mise à jour n'a pas pu démarrer.
The update download failed.	Le téléchargement de la mise à jour a échoué.
The update helper is missing from this installation.	L'assistant de mise à jour est absent de cette installation.
The update helper is only used on Windows.	L'assistant de mise à jour n'est utilisé que sous Windows.
Cannot find a temporary folder for the update.	Aucun dossier temporaire trouvé pour la mise à jour.
Cannot find a free temporary folder for the update.	Aucun dossier temporaire libre trouvé pour la mise à jour.
The update workspace cannot be inside the installation.	L'espace de travail de la mise à jour ne peut pas être dans l'installation.
Cannot create the update workspace.	Impossible de créer l'espace de travail de la mise à jour.
Not a valid web address.	Adresse web non valide.
Could not start the download.	Impossible de lancer le téléchargement.
Could not reach the server. Check your internet connection and try again.	Serveur injoignable. Vérifiez votre connexion internet et réessayez.
The server answered 	Le serveur a répondu 
Cancelled.	Annulé.
The download was interrupted.	Le téléchargement a été interrompu.
curl is needed to download. Install it with your package manager.	curl est nécessaire pour télécharger. Installez-le avec votre gestionnaire de paquets.
The download failed. Check your internet connection and try again.	Le téléchargement a échoué. Vérifiez votre connexion internet et réessayez.
Cannot write 	Impossible d'écrire 
The request headers are not valid.	Les en-têtes de la requête ne sont pas valides.
Only web addresses can be downloaded.	Seules les adresses web peuvent être téléchargées.
The server took too long to answer.	Le serveur a mis trop de temps à répondre.
The server sent more data than expected.	Le serveur a envoyé plus de données que prévu.
The download address is not allowed.	L'adresse de téléchargement n'est pas autorisée.
The server sent an invalid redirect.	Le serveur a envoyé une redirection invalide.
The server redirected too many times.	Le serveur a redirigé trop de fois.
Could not prepare the program environment.	Impossible de préparer l'environnement du programme.
Could not start the program (	Impossible de lancer le programme (
).	).
The launcher process could not be opened.	Le processus du launcher n'a pas pu être ouvert.
The launcher did not exit in time.	Le launcher ne s'est pas fermé à temps.
Waiting for the launcher failed.	L'attente du launcher a échoué.
Automatic updates are only available in the Linux AppImage build.	Les mises à jour automatiques ne sont disponibles que dans la version AppImage Linux.
The downloaded AppImage or the installed AppImage is missing.	L'AppImage téléchargée ou l'AppImage installée est absente.
The update was downloaded over the installed AppImage.	La mise à jour a été téléchargée par-dessus l'AppImage installée.
Cannot find a free temporary name next to the installed AppImage.	Aucun nom temporaire libre à côté de l'AppImage installée.
Cannot write the updated AppImage next to the installed one.	Impossible d'écrire l'AppImage mise à jour à côté de celle installée.
Cannot read the installed AppImage.	Impossible de lire l'AppImage installée.
Cannot make the updated AppImage executable.	Impossible de rendre l'AppImage mise à jour exécutable.
The updated AppImage could not be verified.	L'AppImage mise à jour n'a pas pu être vérifiée.
Cannot back up the installed AppImage.	Impossible de sauvegarder l'AppImage installée.
Cannot replace the installed AppImage.	Impossible de remplacer l'AppImage installée.
 The previous AppImage could not be restored.	 L'AppImage précédente n'a pas pu être restaurée.
The release response is missing 	La réponse de la version ne contient pas 
The release response has an invalid 	La réponse de la version a un champ invalide : 
The release response is not a JSON object.	La réponse de la version n'est pas un objet JSON.
The release tag is not a semantic version: 	L'étiquette de version n'est pas une version sémantique : 
The release response has an invalid assets list.	La réponse de la version a une liste de fichiers invalide.
The release response has an invalid asset.	La réponse de la version a un fichier invalide.
The release response has an asset without a size.	La réponse de la version a un fichier sans taille.
The release response has an asset with an invalid size.	La réponse de la version a un fichier de taille invalide.
Share this code so another player can add you.	Partagez ce code pour qu'un autre joueur puisse vous ajouter.
Checks that you can reach the online service and that other players can reach you. Takes a few seconds.	Vérifie que vous atteignez le service en ligne et que les autres joueurs vous atteignent. Prend quelques secondes.
Cannot reach the online service right now. Run the Connection test for details.	Service en ligne injoignable pour le moment. Lancez le test de connexion pour les détails.
No friends yet. Add someone with their friend code.	Pas encore d'amis. Ajoutez quelqu'un avec son code ami.
Infinite Time was turned off because Online play is on.	Le temps infini a été désactivé car le jeu en ligne est activé.
Other players see 	Les autres joueurs voient 
Game versions do not match	Les versions du jeu ne correspondent pas
New friend request	Nouvelle demande d'ami
 wants to be your friend	 veut être votre ami
     Accept	     Accepter
Decline	Refuser
Your friend code	Votre code ami
Not available right now	Indisponible pour le moment
Secret characters	Personnages secrets
Akuma, Evil Ryu and Violent Ken are in an Online Match only when both players have them on. Turn them on in Gameplay.	Akuma, Evil Ryu et Violent Ken sont dans un Match en ligne seulement si les deux joueurs les ont activés. Activez-les dans Jouabilité.
Available	Disponible
Disabled locally	Désactivé localement
Disabled by opponent	Désactivé par l'adversaire
Unsupported by opponent	Non pris en charge par l'adversaire
Unsupported by the service	Non pris en charge par le service
Waiting for opponent	En attente de l'adversaire
Enabled locally	Activé localement
Connecting...	Connexion...
Copy	Copier
Friend code copied.	Code ami copié.
Could not copy the friend code.	Impossible de copier le code ami.
Connection test	Test de connexion
Testing...	Test en cours...
Run test	Lancer le test
Settings	Réglages
Friends	Amis
Lobby	Salon
Show me in Lobby	M'afficher dans le salon
Turn on to let other players of this game see your Online name in the Lobby and send you a friend request.	Activez pour que les autres joueurs de ce jeu voient votre nom en ligne dans le salon et puissent vous envoyer une demande d'ami.
Other players of this game can see your Online name, status, platform and game version in the Lobby and send you a friend request. Nothing else about you is shown.	Les autres joueurs de ce jeu voient votre nom en ligne, votre statut, votre plateforme et votre version du jeu dans le salon et peuvent vous envoyer une demande d'ami. Rien d'autre vous concernant n'est affiché.
Players in the Lobby	Joueurs dans le salon
Could not refresh the Lobby.	Impossible d'actualiser le salon.
The online service does not have the public Lobby yet.	Le service en ligne n'a pas encore le salon public.
Cannot read the Lobby right now.	Impossible de lire le salon pour le moment.
Looking for players...	Recherche de joueurs...
No players are in the Lobby right now.	Aucun joueur dans le salon pour le moment.
Add friend	Ajouter un ami
Friend	Ami
Request sent	Demande envoyée
Add a friend	Ajouter un ami
Their friend code, for example ABCD-EFGH.	Son code ami, par exemple ABCD-EFGH.
Send request	Envoyer la demande
That is not a valid friend code.	Ce n'est pas un code ami valide.
Your request is waiting for an answer.	Votre demande attend une réponse.
Cancel request	Annuler la demande
Remove	Retirer
Player	Joueur
If Windows asks whether to allow network access, choose Allow access so other players can connect to you.	Si Windows demande d'autoriser l'accès réseau, choisissez Autoriser l'accès pour que les autres joueurs puissent se connecter à vous.
Ping: 	Ping: 
Ping: --	Ping: --
Toggle ping display	Afficher/masquer le ping
Toggle frame counter	Afficher/masquer le compteur d'images
Invite a friend	Inviter un ami
Invite a friend##invite_picker	Inviter un ami##invite_picker
No friends yet. Add them on the launcher's Online page.	Pas encore d'amis. Ajoutez-les sur la page En ligne du launcher.
A  Invite     B  Back	A  Inviter     B  Retour
Online Match invite##invite_prompt	Invitation à un Match en ligne##invite_prompt
 invited you to an Online Match.	 vous a invité à un Match en ligne.
Accept	Accepter
A  Choose     B  Later	A  Choisir     B  Plus tard
A  Select     B  Cancel	A  Choisir     B  Annuler
Unlock progress is saved automatically	La progression des déblocages est enregistrée automatiquement
Achievements##overlay	Succès##overlay
B  Back	B  Retour
Reconnecting	Reconnexion
Connecting	Connexion
 · 	 · 
In game · 	En jeu · 
Connected · 	Connecté · 
Connecting · 	Connexion · 
Offline	Hors ligne
Online Match	Match en ligne
In game	En jeu
 · v	 · v
Game versions do not match.	Les versions du jeu ne correspondent pas.
No player has that friend code.	Aucun joueur n'a ce code ami.
That player is not your friend.	Ce joueur n'est pas votre ami.
Your friend is not online.	Votre ami n'est pas en ligne.
One of you is already in a match.	L'un de vous est déjà en match.
Too many requests. Try again in a moment.	Trop de demandes. Réessayez dans un instant.
The online service needs a different version of the game.	Le service en ligne demande une autre version du jeu.
The online service did not accept this game.	Le service en ligne n'a pas accepté ce jeu.
Unable to reach online service.	Impossible d'atteindre le service en ligne.
The connection through the online service is not available.	La connexion via le service en ligne n'est pas disponible.
The online service refused the request (	Le service en ligne a refusé la demande (
Online identity is unavailable.	L'identité en ligne est indisponible.
You are now friends.	Vous êtes maintenant amis.
Friend request sent.	Demande d'ami envoyée.
Invite sent to 	Invitation envoyée à 
The match was closed.	Le match a été fermé.
 wants to be your friend.	 veut être votre ami.
 is now your friend.	 est maintenant votre ami.
Create an Online Match first.	Créez d'abord un Match en ligne.
Connecting to 	Connexion à 
Connected with 	Connecté avec 
 disconnected.	 s'est déconnecté.
 left the match.	 a quitté le match.
The connection to 	La connexion avec 
 was lost.	 a été perdue.
SESSION ENDED	SESSION TERMINÉE
NETWORK ERROR	ERREUR RÉSEAU
The other player left the lobby.	L’autre joueur a quitté le salon.
The online session has ended.	La session en ligne est terminée.
The connection to the other player was lost.	La connexion avec l’autre joueur a été perdue.
Communication timed out.	Le délai de communication a expiré.
Connection lost. Reconnecting...	Connexion perdue. Reconnexion...
A selected fighter is unavailable to one of the players.	Un personnage sélectionné est indisponible pour l’un des joueurs.
The match lost synchronization. Please join a new match.	La partie a perdu la synchronisation. Rejoignez une autre partie.
The opponent did not finish connecting.	L’adversaire n’a pas terminé la connexion.
The players could not agree on the fighters or initial match state.	Les joueurs n’ont pas pu s’accorder sur les personnages ou l’état initial de la partie.
Not connected to the online service.	Non connecté au service en ligne.
That is your own friend code.	C'est votre propre code ami.
Already friends.	Déjà amis.
Friend request already pending.	Demande d'ami déjà en attente.
Could not connect to 	Impossible de se connecter à 
: their connection details never arrived.	: ses informations de connexion ne sont jamais arrivées.
: the online service is out of date.	: le service en ligne n'est pas à jour.
: no direct connection between your networks.	: pas de connexion directe entre vos réseaux.
Your friend	Votre ami
Cannot reach the online service. Check your internet connection.	Service en ligne injoignable. Vérifiez votre connexion internet.
 Direct peer connectivity will be verified when joining a match.	 La connexion directe entre pairs sera vérifiée en rejoignant un match.
The online service answered unexpectedly.	Le service en ligne a répondu de façon inattendue.
Online service	Service en ligne
Your online identity could not be created.	Votre identité en ligne n'a pas pu être créée.
 ms	 ms
Connected.	Connecté.
 on UDP port 	 sur le port UDP 
Direct connections	Connexions directes
Cannot open UDP port 	Impossible d'ouvrir le port UDP 
. Another program may already be using it, or network security may be blocking it.	. Un autre programme l'utilise peut-être déjà, ou la sécurité du réseau le bloque.
Not checked.	Non vérifié.
May be blocked by your network or firewall	Peut être bloqué par votre réseau ou pare-feu
UDP endpoint available	Point d'accès UDP disponible
, but your network's NAT type could not be confirmed (only one STUN server answered).	, mais le type de NAT de votre réseau n'a pas pu être confirmé (un seul serveur STUN a répondu).
UDP endpoint available through your router	Point d'accès UDP disponible via votre routeur
Your router may stop some players from connecting to you.	Votre routeur peut empêcher certains joueurs de se connecter à vous.
Router configuration	Configuration du routeur
Another router is in front of yours (often your provider's), so it cannot be opened automatically.	Un autre routeur est devant le vôtre (souvent celui de votre fournisseur), il ne peut donc pas être ouvert automatiquement.
Automatic setup is not available on your router.	La configuration automatique n'est pas disponible sur votre routeur.
Relay	Relais
Available. A match that cannot connect directly connects through the online service.	Disponible. Un match qui ne peut pas se connecter directement passe par le service en ligne.
Not ready: the online service did not accept this game	Pas prêt : le service en ligne n'a pas accepté ce jeu
Not ready: cannot reach the online service	Pas prêt : service en ligne injoignable
Ready for online play	Prêt pour le jeu en ligne
Limited: the multiplayer UDP port could not be opened	Limité : le port UDP multijoueur n'a pas pu être ouvert
Probably ready: your network's NAT type could not be fully tested	Probablement prêt : le type de NAT de votre réseau n'a pas pu être entièrement testé
Limited: direct connections may be blocked by your network	Limité : les connexions directes peuvent être bloquées par votre réseau
Limited: some players may not be able to connect to you	Limité : certains joueurs pourraient ne pas pouvoir se connecter à vous
ONLINE UNAVAILABLE	EN LIGNE INDISPONIBLE
Unable to connect to the online service.	Impossible de se connecter au service en ligne.
Cannot read the release fixture.	Impossible de lire le fichier de test de version.
Checking for updates...	Recherche de mises à jour...
Downloading update...	Téléchargement de la mise à jour...
The update test checksum is not valid.	La somme de contrôle de test de la mise à jour n'est pas valide.
The update job contains an invalid path.	La tâche de mise à jour contient un chemin invalide.
The update job contains an invalid argument.	La tâche de mise à jour contient un argument invalide.
Cannot write the update job.	Impossible d'écrire la tâche de mise à jour.
Cannot read the downloaded update.	Impossible de lire la mise à jour téléchargée.
The downloaded update is too large.	La mise à jour téléchargée est trop volumineuse.
Cannot create the update staging folder.	Impossible de créer le dossier de préparation de la mise à jour.
The downloaded update is not a valid ZIP archive.	La mise à jour téléchargée n'est pas une archive ZIP valide.
The update archive holds too many files.	L'archive de mise à jour contient trop de fichiers.
The update archive is damaged.	L'archive de mise à jour est endommagée.
The update archive holds an entry without a name.	L'archive de mise à jour contient une entrée sans nom.
The update archive contains an unsafe path (	L'archive de mise à jour contient un chemin dangereux (
The update archive contains a protected path: 	L'archive de mise à jour contient un chemin protégé : 
The update archive contains the same path twice: 	L'archive de mise à jour contient deux fois le même chemin : 
The update archive uses an unsupported entry.	L'archive de mise à jour utilise une entrée non prise en charge.
The update archive contains a symbolic link: 	L'archive de mise à jour contient un lien symbolique : 
The update archive is too large when unpacked.	L'archive de mise à jour est trop volumineuse une fois décompressée.
The update archive contains a path outside the staging folder.	L'archive de mise à jour contient un chemin hors du dossier de préparation.
Cannot write the update file 	Impossible d'écrire le fichier de mise à jour 
The update does not contain 	La mise à jour ne contient pas 
The update staging folder is missing.	Le dossier de préparation de la mise à jour est absent.
The update staging folder contains a symbolic link.	Le dossier de préparation de la mise à jour contient un lien symbolique.
The update staging folder contains an unsupported file.	Le dossier de préparation de la mise à jour contient un fichier non pris en charge.
The update staging folder contains an unsafe path (	Le dossier de préparation de la mise à jour contient un chemin dangereux (
The update staging folder contains a protected path: 	Le dossier de préparation de la mise à jour contient un chemin protégé : 
The update staging folder is too large.	Le dossier de préparation de la mise à jour est trop volumineux.
Cannot read the update staging folder.	Impossible de lire le dossier de préparation de la mise à jour.
The update archive is empty.	L'archive de mise à jour est vide.
The updater requires an invalid file: 	Le système de mise à jour demande un fichier invalide : 
The update is missing 	Il manque à la mise à jour 
The update staging folder contains an unsafe path.	Le dossier de préparation de la mise à jour contient un chemin dangereux.
empty path	chemin vide
absolute path	chemin absolu
drive-qualified path	chemin avec lecteur
path too long	chemin trop long
empty path segment	segment de chemin vide
path traversal	remontée de chemin
path segment too long	segment de chemin trop long
invalid character in path	caractère invalide dans le chemin
invalid path segment ending	fin de segment de chemin invalide
reserved path name	nom de chemin réservé
Cannot read 	Impossible de lire 
unexpected text after the JSON value	texte inattendu après la valeur JSON
unexpected end of JSON	fin inattendue du JSON
invalid JSON literal	littéral JSON invalide
JSON nesting is too deep	imbrication JSON trop profonde
expected ':' after a JSON object key	':' attendu après une clé d'objet JSON
duplicate JSON object key	clé d'objet JSON en double
expected ',' or '}' in a JSON object	',' ou '}' attendu dans un objet JSON
expected ',' or ']' in a JSON array	',' ou ']' attendu dans un tableau JSON
expected a JSON string	chaîne JSON attendue
invalid UTF-8 in a JSON string	UTF-8 invalide dans une chaîne JSON
control character in a JSON string	caractère de contrôle dans une chaîne JSON
unfinished escape in a JSON string	échappement inachevé dans une chaîne JSON
unpaired high surrogate in a JSON string	substitut haut isolé dans une chaîne JSON
invalid low surrogate in a JSON string	substitut bas invalide dans une chaîne JSON
unpaired low surrogate in a JSON string	substitut bas isolé dans une chaîne JSON
invalid escape in a JSON string	échappement invalide dans une chaîne JSON
unfinished JSON string	chaîne JSON inachevée
unfinished unicode escape in a JSON string	échappement unicode inachevé dans une chaîne JSON
invalid unicode escape in a JSON string	échappement unicode invalide dans une chaîne JSON
invalid JSON number	nombre JSON invalide
Online Match invite	Invitation à un Match en ligne
Lobby chat	Chat du salon
Waiting for an opponent.	En attente d'un adversaire.
Mute opponent	Couper l'adversaire
Wait a moment before sending another message.	Attendez un instant avant d'envoyer un autre message.
Enter a single line of text.	Saisissez une seule ligne de texte.
Message could not be sent.	Le message n'a pas pu être envoyé.
System default	Par défaut du système
Lobby voice	Vocal du salon
Voice is unavailable in this lobby.	Le vocal est indisponible dans ce salon.
Enable voice	Activer le vocal
Connecting to voice...	Connexion au vocal...
Voice connection failed. Turn voice off and on to retry.	Échec de la connexion vocale. Désactivez puis réactivez le vocal pour réessayer.
Hold F8 to talk.	Maintenez F8 pour parler.
Voice volume	Volume du vocal
Microphone	Micro
Audio output	Sortie audio
Voice settings - F9	Réglages vocaux - F9
is speaking	parle
Microphone on	Micro activé
New lobby message - F7	Nouveau message du salon - F7
Error reading entries.	Erreur de lecture des entrées.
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
Achievement Unlocked	Succès débloqué
Bug Report	Signaler un bug
Size	Taille
Last written	Dernière écriture
View selected log	Voir le journal choisi
This report is no longer available online.	Ce signalement n'est plus disponible en ligne.
Report a problem and send it with one game log.	Signalez un problème et envoyez-le avec un journal du jeu.
No personal user data is intentionally included.	Aucune donnée personnelle n'est volontairement incluse.
Before anything is sent, the launcher takes addresses, user and computer names, private folders, passwords, online secrets and other players' details out of the selected log. Automatic filtering cannot promise to catch everything, so open the preview if you want to check what goes out.	Avant tout envoi, le launcher retire du journal choisi les adresses, noms d'utilisateur et d'ordinateur, dossiers privés, mots de passe, secrets en ligne et informations des autres joueurs. Le filtrage automatique ne peut pas tout garantir, ouvrez donc l'aperçu pour vérifier ce qui part.
The online service you use cannot take reports yet, so this version cannot send one.	Le service en ligne que vous utilisez n'accepte pas encore les signalements, cette version ne peut donc pas en envoyer.
A report has an update	Un signalement a été mis à jour
Its status changed since you last looked.	Son statut a changé depuis votre dernière visite.
Show	Afficher
1. Report the problem	1. Signalez le problème
2. Choose one game log	2. Choisissez un journal du jeu
3. Preview what will be sent	3. Prévisualisez l'envoi
4. Send	4. Envoyez
Please describe the problem, minimum 10 characters	Décrivez le problème, 10 caractères minimum
What were you doing, what went wrong, and does it happen every time?	Que faisiez-vous, qu'est-ce qui n'a pas marché, et cela arrive-t-il à chaque fois ?
No game log is available yet, so a report cannot be sent. Start the game once and try again. With Detailed logging off on the About page, only sessions that crashed keep a log.	Aucun journal du jeu n'est encore disponible, un signalement ne peut donc pas être envoyé. Lancez le jeu une fois et réessayez. Avec la journalisation détaillée désactivée sur la page À propos, seules les sessions plantées gardent un journal.
There is no game log to send.	Aucun journal du jeu à envoyer.
The newest logs of the game, most recent first. Only the one you choose is sent.	Les journaux les plus récents du jeu, du plus récent au plus ancien. Seul celui que vous choisissez est envoyé.
Current session	Session actuelle
Last gameplay	Dernière partie
Gameplay session	Session de jeu
Launcher only	Launcher seul
Send this log	Envoyer ce journal
That log could not be read. Choose another one and try again.	Ce journal n'a pas pu être lu. Choisissez-en un autre et réessayez.
Selected log	Journal choisi
Preview	Aperçu
Shows exactly what will be sent, after the privacy filter.	Montre exactement ce qui sera envoyé, après le filtre de confidentialité.
Open preview	Ouvrir l'aperçu
Close preview	Fermer l'aperçu
Send report	Envoyer le signalement
Sends the selected log after the privacy filter is applied.	Envoie le journal choisi après application du filtre de confidentialité.
Sending...	Envoi...
Sending your report...	Envoi de votre signalement...
This takes a few seconds.	Cela prend quelques secondes.
Report sent successfully	Signalement envoyé
Report ID:	ID du signalement :
Copy report ID	Copier l'ID du signalement
Report ID copied.	ID du signalement copié.
The report was sent, but it could not be added to My reports on this PC.	Le signalement a été envoyé, mais il n'a pas pu être ajouté à Mes signalements sur ce PC.
Too many reports were sent recently	Trop de signalements envoyés récemment
Daily report limit reached	Limite quotidienne de signalements atteinte
Please try again later	Réessayez plus tard
Cannot reach the online service	Service en ligne injoignable
Check your connection and press Send report again; your text is kept.	Vérifiez votre connexion et appuyez de nouveau sur Envoyer le signalement ; votre texte est conservé.
The report was not accepted	Le signalement n'a pas été accepté
Change the description or choose another log, then send it again.	Modifiez la description ou choisissez un autre journal, puis renvoyez-le.
The online service cannot take reports yet	Le service en ligne n'accepte pas encore les signalements
Direct reports need a newer online service. Your text is kept; try again after the service is updated.	Les signalements directs demandent un service en ligne plus récent. Votre texte est conservé ; réessayez après la mise à jour du service.
The online service could not take the report	Le service en ligne n'a pas pu recevoir le signalement
This is not your fault. Try again in a few minutes; your text is kept.	Ce n'est pas de votre faute. Réessayez dans quelques minutes ; votre texte est conservé.
Description	Description
Game image	Image du jeu
Platform	Plateforme
Operating system	Système d'exploitation
Runtime	Environnement d'exécution
Log shortened to its end	Journal réduit à sa fin
Log after privacy filtering	Journal après filtrage de confidentialité
My reports	Mes signalements
No reports sent from this PC	Aucun signalement envoyé depuis ce PC
Only reports sent from this PC are listed here.	Seuls les signalements envoyés depuis ce PC sont listés ici.
Checking...	Vérification...
Refresh	Actualiser
Could not check for updates. The last known status is shown.	Impossible de vérifier les mises à jour. Le dernier statut connu est affiché.
The online service cannot update report statuses yet.	Le service en ligne ne peut pas encore mettre à jour le statut des signalements.
Updated	Mis à jour
Hide details	Masquer les détails
View details	Voir les détails
Report ID	ID du signalement
Submitted	Envoyé
Status	Statut
Status updated	Statut mis à jour
Fixed in version	Corrigé dans la version
Message from developer	Message du développeur
New reply	Nouvelle réponse
A report has a new reply	Un signalement a une nouvelle réponse
The developer replied to one of your reports.	Le développeur a répondu à l'un de vos signalements.
Loading...	Chargement...
Hide report	Masquer le signalement
What was sent	Ce qui a été envoyé
Could not load the report. Try again in a moment.	Impossible de charger le signalement. Réessayez dans un instant.
Remove from this PC	Retirer de ce PC
Removes it from this list only. The report stays with the developer.	Le retire seulement de cette liste. Le signalement reste chez le développeur.
Remove this report from this PC?	Retirer ce signalement de ce PC ?
Open	Ouvert
Investigating	En cours d'analyse
Fixed	Corrigé
Cannot reproduce	Non reproductible
Duplicate	Doublon
Not a bug	Pas un bug
Closed	Fermé
Tournament	Tournoi
Tournament invite	Invitation à un tournoi
 invited you to a tournament.	 vous a invité à un tournoi.
Tournament requires an Epic sign-in.	Le tournoi nécessite une connexion Epic.
Single elimination · First to 2 wins	Élimination directe · 2 victoires pour gagner
Create 4-player tournament	Créer un tournoi à 4 joueurs
Create 8-player tournament	Créer un tournoi à 8 joueurs
Connecting to Epic…	Connexion à Epic…
Leave tournament	Quitter le tournoi
The lobby must be full to start.	Le salon doit être plein pour commencer.
Withdraw before leaving an active tournament.	Abandonnez avant de quitter un tournoi en cours.
Waiting to update the bracket.	En attente de la mise à jour du tableau.
That player is still connected.	Ce joueur est encore connecté.
Tournament lobby closed.	Salon du tournoi fermé.
Start tournament	Lancer le tournoi
Invite friends	Inviter des amis
Final	Finale
Semifinals	Demi-finales
Quarterfinals	Quarts de finale
Conflicting results	Résultats contradictoires
Confrontation interrupted	Affrontement interrompu
Forfeit	Forfait
Champion	Champion
Ready for confrontation	Prêt pour l'affrontement
Play confrontation	Jouer l'affrontement
Open Multiplayer > Tournament to start your confrontation.	Ouvrez Multijoueur > Tournoi pour commencer votre affrontement.
Withdraw	Abandonner
Download size: 	Taille du téléchargement : 
What's new	Nouveautés
Updates	Mises à jour
Automatic updates	Mises à jour automatiques
Checks for a new version when the launcher opens and downloads it. It is installed only when you restart to update, never during a match.	Recherche une nouvelle version à l'ouverture du launcher et la télécharge. Elle n'est installée qu'au redémarrage pour mise à jour, jamais pendant un match.
Installed version	Version installée
Available version	Version disponible
Update channel	Canal de mise à jour
Update status	État de la mise à jour
Check for updates	Rechercher des mises à jour
Looks for a new version now.	Recherche une nouvelle version maintenant.
Check now	Rechercher
Updates are not set up in this build.	Les mises à jour ne sont pas configurées dans cette version.
You have the latest version.	Vous avez la dernière version.
Not checked yet.	Pas encore vérifié.
Automatic updates are off.	Les mises à jour automatiques sont désactivées.
This version changes online play: you meet online only players on the same version.	Cette version modifie le jeu en ligne : vous ne rencontrez en ligne que des joueurs de la même version.
 with Title Update #1 (	 avec le Title Update #1 (
This port requires your own Super Street Fighter II Turbo HD Remix Xbox Live Arcade game package, installed with Install Game, and its Title Update #1, installed with Install Title Update.	Ce portage nécessite votre propre paquet Xbox Live Arcade de Super Street Fighter II Turbo HD Remix, installé avec Installer le jeu, et son Title Update #1, installé avec Installer le Title Update.
HD Remix Enhanced plays with Title Update #1 (	HD Remix Enhanced se joue avec le Title Update #1 (
). Click Install Title Update and select its package.	). Cliquez sur Installer le Title Update et choisissez son paquet.
Title Update #1 needed	Title Update #1 requis
Install Title Update #1 to play · GAME VER 	Installez le Title Update #1 pour jouer · GAME VER 
Install the game package and Title Update #1 to play.	Installez le paquet du jeu et le Title Update #1 pour jouer.
Done.	Terminé.
Nobody found with that name.	Personne trouvé avec ce nom.
That is you.	C'est vous.
Create an Online Match room first.	Créez d'abord un salon de Match en ligne.
That room is no longer open.	Ce salon n'est plus ouvert.
Not available right now.	Indisponible pour le moment.
Friend requests are managed in the Epic Games launcher.	Les demandes d'ami se gèrent dans le launcher Epic Games.
Casual rooms	Salons amicaux
Capacity	Capacité
Private room	Salon privé
Create room	Créer un salon
Room	Salon
Enter queue	Rejoindre la file
Leave queue	Quitter la file
Leave room	Quitter le salon
Rejoin queue after losing	Rejoindre la file après une défaite
Assign fighters	Désigner les combattants
Watching	En spectateur
In queue	En file
Fighting	En combat
Waiting for challenger	En attente d’un adversaire
Epic player	Joueur Epic
Speaking	Parle
Volume	Volume
Epic player found.	Joueur Epic trouvé.
Wait a moment before searching again.	Patientez un instant avant de relancer la recherche.
Epic player search is unavailable.	La recherche de joueurs Epic est indisponible.
Exact Epic display name	Pseudo Epic exact
Search	Rechercher
Epic friendship help	Aide sur les amis Epic
Manage friendships and pending requests in the Epic Games Mobile App or the Epic Games Launcher on Windows.	Gérez vos amis et demandes en attente dans l’application mobile Epic Games ou dans le lanceur Epic Games sous Windows.
Epic could not do that.	Epic n'a pas pu faire cela.
No friends yet. Add them from the Friends list (F6).	Pas encore d'amis. Ajoutez-les depuis la liste d'amis (F6).
Players	Joueurs
Epic Social Overlay	Superposition sociale Epic
Invite	Inviter
Retry	Réessayer
Friends are available with Online play on and an Epic account that shares its friends list.	Les amis sont disponibles avec le jeu en ligne activé et un compte Epic qui partage sa liste d'amis.
wants to be your friend	veut être votre ami
request sent	demande envoyée
No friends yet.	Pas encore d'amis.
B  Close	B  Fermer
Opponent	Adversaire
Send	Envoyer
Mute	Couper le son
CPU opponent colors	Couleurs de l'adversaire CPU
Changes the CPU's colors in offline matches.	Change les couleurs du CPU dans les matchs hors ligne.
HD Remix Default	HD Remix par défaut
Classic SFII Colors	Couleurs SFII classiques
Random Colors	Couleurs aléatoires
Epic account	Compte Epic
Not signed in. The Epic sign-in page opens when you play with Online play on.	Non connecté. La page de connexion Epic s'ouvre quand vous jouez avec le jeu en ligne activé.
Switch account	Changer de compte
The Epic sign-in page opens the next time you play, to choose another account.	La page de connexion Epic s'ouvre à la prochaine partie pour choisir un autre compte.
Choose the account on the Epic sign-in page when you press Play.	Choisissez le compte sur la page de connexion Epic en appuyant sur Jouer.
Sign out	Se déconnecter
Sign out of your Epic account on this PC?	Se déconnecter de votre compte Epic sur ce PC ?
Signed out. The next online start asks for an Epic account.	Déconnecté. Le prochain lancement en ligne demandera un compte Epic.
Could not save the sign-out. Check that the user data folder can be written.	Impossible d'enregistrer la déconnexion. Vérifiez que le dossier des données utilisateur est accessible en écriture.
Connection profile	Profil de connexion
Used when you create the match; the other player gets the same. Competitive: delay 1, rollback 8. Balanced: delay 2, rollback 8. High Latency: delay 3, rollback 12, for distant players.	Utilisé quand vous créez le match ; l'autre joueur reçoit le même. Competitive : delay 1, rollback 8. Balanced : delay 2, rollback 8. High Latency : delay 3, rollback 12, pour les joueurs éloignés.
Competitive	Competitive
Balanced	Balanced
High Latency	High Latency
Input delay (this PC)	Délai d'entrée (ce PC)
Competitive only. 0 answers sooner and corrects more often; the profile's own value is 1.	Competitive seulement. 0 répond plus vite et corrige plus souvent ; la valeur du profil est 1.
Profile (1)	Profil (1)
Connection route	Route de connexion
Auto connects directly when both networks allow it and through Epic's relay otherwise. Direct and Relay force one of them; both players should choose the same.	Auto se connecte directement quand les deux réseaux le permettent, sinon via le relais d'Epic. Direct et Relay imposent l'un des deux ; les deux joueurs doivent choisir le même.
Auto	Auto
Direct	Direct
Voice chat	Chat vocal
Lets lobbies offer voice. In a lobby, F9 turns your voice on and picks the microphone, output and volume; hold F8 to talk.	Permet aux salons de proposer le vocal. Dans un salon, F9 active votre voix et choisit le micro, la sortie et le volume ; maintenez F8 pour parler.
Friends and invites	Amis et invitations
In game: Shift+F3 opens the Epic overlay, F6 the friends list and invites, F7 the lobby chat and F9 voice.	En jeu : Maj+F3 ouvre la superposition Epic, F6 la liste d'amis et les invitations, F7 le chat du salon et F9 le vocal.
In game: F6 opens the friends list and invites, F7 the lobby chat and F9 voice.	En jeu : F6 ouvre la liste d'amis et les invitations, F7 le chat du salon et F9 le vocal.
Online play signs in with your Epic Games account and remembers it. Only your Epic display name is shown to other players.	Le jeu en ligne se connecte avec votre compte Epic Games et s'en souvient. Seul votre nom d'affichage Epic est montré aux autres joueurs.
Repair available	Réparation disponible
 will be installed again.	 sera réinstallée.
REPAIR NOW	RÉPARER
Check installation	Vérifier l'installation
Compares the port's files with the list its package installed.	Compare les fichiers du portage avec la liste installée par son paquet.
Check files	Vérifier les fichiers
Installation	Installation
Repair installation	Réparer l'installation
Downloads this version again and replaces the port's files. Saves, settings, the Epic sign-in and the game files are kept.	Télécharge de nouveau cette version et remplace les fichiers du portage. Les sauvegardes, les réglages, la connexion Epic et les fichiers du jeu sont conservés.
Repair	Réparer
This copy has no file list to check (a development build or an AppImage).	Cette copie n'a pas de liste de fichiers à vérifier (version de développement ou AppImage).
The file list could not be read.	La liste des fichiers n'a pas pu être lue.
 files checked: all intact.	 fichiers vérifiés : tous intacts.
 of 	 sur 
 files missing or damaged: 	 fichiers absents ou endommagés : 
RecompLauncher installs the updates of this copy.	RecompLauncher installe les mises à jour de cette copie.
Credits	Crédits
Special Thanks	Remerciements particuliers
Thank you for the original native recompilation that laid the foundation for this project.	Merci pour la recompilation native d’origine qui a posé les bases de ce projet.
Thank you for GGPO-Next and its contribution to rollback netcode and cross-platform online play.	Merci pour GGPO-Next et pour sa contribution au code réseau avec rollback et au jeu en ligne multiplateforme.
HD Remix Enhanced	HD Remix Enhanced
BTr-RJ	BTr-RJ
Saulob	Saulob
Rollback netcode	Netcode à rollback
GGPO-Next 1.1.0 by irregularthanis	GGPO-Next 1.1.0 par irregularthanis
Original GGPO	GGPO original
Tony Cannon, GroundStorm Studios	Tony Cannon, GroundStorm Studios
Recompiler and runtime	Recompilateur et runtime
ReXGlue SDK	ReXGlue SDK
Launcher interface	Interface du launcher
TRG Launcher by TekRantGaming	TRG Launcher par TekRantGaming
Online services	Services en ligne
Epic Online Services	Epic Online Services
Install manifest	Manifeste d'installation
RecompLauncher SDK	RecompLauncher SDK
Release and online patterns	Modèles de version et du jeu en ligne
RedBaron_Recomp by BTr-RJ	RedBaron_Recomp par BTr-RJ
Super Street Fighter II Turbo HD Remix © Capcom	Super Street Fighter II Turbo HD Remix © Capcom
An unofficial fan project, not affiliated with or endorsed by Capcom or Epic Games. Street Fighter is a trademark of Capcom; Epic Online Services is a trademark of Epic Games, Inc. The licenses of the included libraries are in the licenses folder.	Un projet de fans non officiel, ni affilié ni approuvé par Capcom ou Epic Games. Street Fighter est une marque de Capcom ; Epic Online Services est une marque d'Epic Games, Inc. Les licences des bibliothèques incluses se trouvent dans le dossier licenses.
github.com/irregularthanis/ggpo-next	github.com/irregularthanis/ggpo-next
github.com/BTr-RJ/HDRemixEnhanced	github.com/BTr-RJ/HDRemixEnhanced
Original code (GPL-2.0)	Code d'origine (GPL-2.0)
HD Remix Enhanced runs Super Street Fighter II Turbo HD Remix for Xbox Live Arcade natively on PC, with rollback online play. No game code or assets are included: the game runs from your own game files.	HD Remix Enhanced fait tourner Super Street Fighter II Turbo HD Remix pour Xbox Live Arcade nativement sur PC, avec un jeu en ligne à rollback. Aucun code ni contenu du jeu n'est inclus : le jeu fonctionne à partir de vos propres fichiers.
Language	Langue
Game Language	Langue du jeu
Launcher Language	Langue du launcher
The language of the game and of the online overlays while you play. Applied when the game starts.	La langue du jeu et des superpositions en ligne pendant la partie. Appliquée au lancement du jeu.
The language of the launcher, the installer and the updater. Applied at once.	La langue du launcher, de l'installateur et du système de mise à jour. Appliquée immédiatement.
Turn on Ranked and Online Match, and the in-game ping readout.	Activez les matchs classés et le Match en ligne, et l'affichage du ping en jeu.
Start playing.	Lancez le jeu.
Install, verify or repair your game files.	Installez, vérifiez ou réparez les fichiers du jeu.
The game files are not ready: see Installation.	Les fichiers du jeu ne sont pas prêts. Consultez Installation.
Original Game Package	Paquet original du jeu
Required for a new installation.	Requis pour une nouvelle installation.
Title Update	Mise à jour du jeu
Supply your own copy of Title Update #1 (0.0.2.3) if it is missing or damaged.	Fournissez votre copie de la mise à jour nº 1 (0.0.2.3) si elle est absente ou endommagée.
Title Update #1 is required to play offline and online.	La mise à jour nº 1 est requise pour jouer hors ligne et en ligne.
Install or repair	Installer ou réparer
Validate installation	Vérifier l’installation
Choose file	Choisir un fichier
Change file	Changer de fichier
Clear selection	Effacer la sélection
Game files verified	Fichiers du jeu vérifiés
Select your Original Game Package to install or repair the game files.	Sélectionnez votre paquet original pour installer ou réparer le jeu.
Title Update #1 required	Mise à jour nº 1 requise
Select your Title Update #1 package (0.0.2.3).	Sélectionnez votre paquet de mise à jour nº 1 (0.0.2.3).
Compiling update locally	Compilation de la mise à jour en local
ONLINE	EN LIGNE
GRAPHICS	GRAPHISMES
CONTROLS	COMMANDES
AUDIO & VOICE	AUDIO ET VOIX
ENHANCED	AMÉLIORATIONS
INSTALLATION	INSTALLATION
UPDATES	MISES À JOUR
ABOUT	À PROPOS
Audio & Voice	Audio et voix
Enhanced	Améliorations
LB/RB  Sections     Up/Down  Focus     A  Select     Esc  Back	LB/RB  Sections     Up/Down  Focus     A  Choisir     Esc  Retour
Not connected	Non connecté
Open installation	Ouvrir l’installation
Set up game	Configurer le jeu
Update settings	Réglages des mises à jour
Installation mode and storage	Installation et stockage
Back to installation	Retour à l’installation
Portable installation	Installation portable
Standard installation	Installation standard
Open installation folder	Ouvrir le dossier d’installation
Requires MSVC x64, Windows SDK 26100, LLVM 20, CMake and Ninja.	Nécessite MSVC x64, Windows SDK 26100, LLVM 20, CMake et Ninja.
Open HDRemixEnhanced.exe from the ZIP to change installation mode.	Ouvrez HDRemixEnhanced.exe du ZIP extrait pour changer de mode.
Choose portable folder	Choisir le dossier portable
Available space	Espace disponible
Destination already exists. No files were replaced.	Le dossier existe déjà. Aucun fichier remplacé.
This folder is not writable.	Dossier en lecture seule.
Copy installed game, saves and settings	Copier le jeu, les sauvegardes et les réglages
The original installation stays in place.	L’installation d’origine est conservée.
Copy and restart	Copier et redémarrer
Create and restart	Créer et redémarrer
Verifying files	Vérification des fichiers
Storage	Stockage
Measuring files...	Calcul des tailles…
Game and runtime	Jeu et exécutables
Build tools	Outils de compilation
Temporary update files	Fichiers temporaires de mise à jour
Reusable caches	Caches réutilisables
Installation and session logs	Journaux d’installation et de session
Recoverable	Espace récupérable
Only installation logs over 30 days old are removed. Reusable caches stay.	Seuls les journaux d’installation de plus de 30 jours sont supprimés. Les caches sont conservés.
Clean old logs	Nettoyer les anciens journaux
Not enough free disk space.	Espace disque insuffisant.
Choose a different folder.	Choisissez un autre dossier.
Copy failed. Check permissions, free space and path length.	Échec de copie. Vérifiez les droits, l’espace et le chemin.
File verification failed.	Échec de vérification du fichier.
Copy cancelled.	Copie annulée.
Cannot copy links or inaccessible files.	Impossible de copier les liens ou fichiers inaccessibles.
No installed runtime to copy.	Aucune installation à copier.
Installation status	État de l’installation
Checks the installed game files and reuses verified files.	Vérifie les fichiers installés du jeu et réutilise ceux qui sont intacts.
No file selected	Aucun fichier sélectionné
Soundtrack changes apply the next time you start the game.	Les modifications de la bande-son prendront effet au prochain démarrage du jeu.
Create pack	Créer un pack
Create and select	Créer et sélectionner
Edit pack	Modifier le pack
Close editor	Fermer l’éditeur
Pack name	Nom du pack
Rename pack	Renommer le pack
Delete pack	Supprimer le pack
Delete this pack and its audio?	Supprimer ce pack et ses pistes ?
Export ZIP	Exporter en ZIP
Open exports folder	Ouvrir le dossier des exports
ZIP saved in custom_music/exports.	ZIP enregistré dans custom_music/exports.
Replace track	Remplacer la piste
Restore original track	Rétablir la piste d’origine
Track volume	Volume de la piste
Loop start (ms)	Début de boucle (ms)
Loop end (ms)	Fin de boucle (ms)
Set both to zero to loop the whole file.	Mettez les deux valeurs à zéro pour répéter tout le fichier.
Invalid loop	Boucle non valide
Stop preview	Arrêter l’écoute
Save track	Enregistrer la piste
Track saved.	Piste enregistrée.
Pack saved.	Pack enregistré.
Pack removed.	Pack supprimé.
Saved	Enregistré
Custom	Personnalisée
track	piste
Character select	Choix du personnage
Fight intro	Début du combat
Results	Résultats
Title / menus / lobby	Titre / menus / salon
Training	Entraînement
Build files	Fichiers de compilation
Installation data	Données d’installation
Generated code	Code généré
Intermediate files	Fichiers intermédiaires
Refresh storage	Actualiser la mesure
Include build tools	Inclure les outils de compilation
Repair or updates may download the tools again.	Une réparation ou une mise à jour peut télécharger à nouveau les outils.
The next build will regenerate these files. Your game and saves stay installed.	La prochaine compilation recréera ces fichiers. Le jeu et les sauvegardes sont conservés.
Shared files are excluded from the estimate.	L’estimation exclut les fichiers partagés.
Confirm cleanup	Confirmer le nettoyage
Clean build files	Nettoyer les fichiers de compilation
Cleanup complete.	Nettoyage terminé.
Some files are in use. Close the game and try again.	Fichiers en cours d’utilisation. Fermez le jeu et réessayez.
Working...	Traitement en cours...
Ready	Prêt
Unavailable	Indisponible
Invalid file	Fichier non valide
Missing	Absent
Open character folder	Ouvrir le dossier des personnages
Import character files	Importer les fichiers des personnages
Enable Evil Ryu	Activer Evil Ryu
Enable Violent Ken	Activer Violent Ken
When available	Si disponible
Use a local v0.4.0 ZIP	Utiliser un ZIP local de la v0.4.0
Character repair failed. Reinstall the official package. See About > Diagnostics.	Échec de la réparation des personnages. Réinstallez le paquet officiel. Voir À propos > Diagnostic.
Check character files	Vérifier les fichiers des personnages
Copy your required character files here. Enabling the option alone does not install them.	Copiez ici les fichiers requis pour les personnages. L’option ne les installe pas.
Online play requires compatible files on both sides.	Pour jouer en ligne, les deux joueurs doivent avoir des fichiers compatibles.
Off discards normal session logs. Crash, setup and update reports may remain.	Désactivé, supprime les journaux courants. Les rapports de panne, d’installation et de mise à jour peuvent rester.
The last launch did not finish. Try Play or repair the installation.	Le dernier démarrage a échoué. Relancez le jeu ou réparez l’installation.
Open Marquee once with --ssf2t_show_launcher=true.	Ouvrez Marquee une fois avec --ssf2t_show_launcher=true.
bgm_03 (low health)	bgm_03 (santé faible)
bgm_05 (low health)	bgm_05 (santé faible)
bgm_07 (low health)	bgm_07 (santé faible)
bgm_13 (low health)	bgm_13 (santé faible)
Classic Arcade player color	Couleur du joueur en Classic Arcade
Use the classic color for your fighter in Classic Arcade.	Utilisez la couleur classique de votre combattant en Classic Arcade.
File logging	Journalisation sur disque
Essential	Essentiel
Detailed	Détaillé
Applies on next launch.	Prend effet au prochain lancement.
Off writes no project logs. The system may keep its own reports.	Désactivé empêche les journaux du projet. Le système peut conserver ses propres rapports.
Essential keeps failures and setup reports. Detailed also keeps session logs.	Essentiel conserve les rapports d’erreur et d’installation. Détaillé conserve aussi les journaux des sessions.
Custom Soundtrack	Bande-son personnalisée
Custom Music	Musique personnalisée
Soundtrack Pack	Pack musical
Original Soundtrack	Bande-son originale
Import Soundtrack Pack	Importer un pack musical
Open Soundtrack Packs Folder	Ouvrir le dossier des packs
Refresh Soundtrack Packs	Actualiser les packs
Invalid soundtrack pack	Pack musical invalide
Replace soundtrack pack?	Remplacer le pack musical ?
Music volume	Volume musical
tracks	pistes
Game audio	Son du jeu
Adjust music and sound effects in the game's options.	Réglez la musique et les effets sonores dans les options du jeu.
Choose the microphone and speakers in the voice panel during an online session.	Choisissez le microphone et les haut-parleurs dans le panneau vocal pendant une session en ligne.
Version status	État de la version
View release	Voir la version
Repair and recovery	Réparation et récupération
Akuma, Evil Ryu and Violent Ken are in an Online Match only when both players have them on. Turn them on in Enhanced.	Akuma, Evil Ryu et Violent Ken sont disponibles en ligne si les deux joueurs les activent dans Améliorations.
Mute game audio	Couper le son du jeu
Silence the game without changing voice chat.	Coupe le son du jeu sans modifier le chat vocal.
Save States	États sauvegardés
Quick Save	Sauvegarde rapide
Quick Load	Chargement rapide
Slot %d	Emplacement %d
Empty	Vide
Invalid state	État invalide
Load	Charger
Cancel loading	Annuler le chargement
Stage %d - Campaign %d - Difficulty %d	Stage %d - Campagne %d - Difficulté %d
Arcade only.	Arcade uniquement.
Loading state...	Chargement de l’état...
Could not initialize the saved fight resources.	Impossible de préparer les ressources du combat sauvegardé.
Could not restore the saved fight state.	Impossible de restaurer le combat sauvegardé.
Offline Arcade: F4 opens slots. Back + Start opens slots with a controller.	Arcade hors ligne : F4 ouvre les emplacements. À la manette, utilisez Back + Start.
Open the save-state slots.	Ouvre les emplacements de sauvegarde.
Saves to the Quick Save slot.	Enregistre dans l’emplacement de sauvegarde rapide.
Loads the Quick Save slot. Disabled online.	Charge la sauvegarde rapide. Désactivé en ligne.
Save States are available in Arcade.	Les états sauvegardés sont disponibles en Arcade.
Arcade campaign recording started.	Enregistrement de la campagne Arcade commencé.
Saving state...	Sauvegarde en cours...
State saved.	État sauvegardé.
Reading state...	Lecture de l’état...
Preparing Arcade...	Préparation du mode Arcade...
Restoring Arcade...	Restauration du mode Arcade...
State loaded.	État chargé.
Loading cancelled.	Chargement annulé.
Save States are disabled during online sessions.	Les états sauvegardés sont désactivés pendant les sessions en ligne.
A save-state operation is already in progress.	Une opération de sauvegarde est déjà en cours.
Start an Arcade campaign before saving.	Commencez une campagne Arcade avant de sauvegarder.
The restored state did not match. Loading was stopped.	L’état restauré ne correspond pas. Le chargement a été arrêté.
This state is incompatible with the current game, architecture or gameplay settings.	Cet état est incompatible avec le jeu, l’architecture ou les paramètres actuels.
Gameplay settings changed. Start a new campaign before saving.	Les paramètres de jeu ont changé. Commencez une nouvelle campagne avant de sauvegarder.
Could not initialize a repeatable Arcade campaign.	Impossible de préparer la campagne Arcade pour sa restauration.
Save-state integrity check failed	Échec de la vérification d’intégrité de l’état
Save-state slot is empty or unreadable	L’emplacement est vide ou illisible
Choose different keys for Save States, Quick Save and Quick Load.	Choisissez des touches différentes pour les états, la sauvegarde rapide et le chargement rapide.

Reach the main menu before loading a state.	Accédez au menu principal avant de charger un état.
)FRFR";

}  // namespace ssf2t::localization
