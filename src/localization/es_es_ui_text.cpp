// Spanish (es-ES) text of the launcher, the installer, the updater and the in-game overlays. Each row is the English
// text, a tab and its translation, in the order and with the placeholders of pt_br_ui_text.cpp. A row equal to the
// English text keeps it (names, technical terms); a text missing here shows in English.
namespace ssf2t::localization {

extern const char kEsUiTextTsv[];

const char kEsUiTextTsv[] = R"ESES(Play	Jugar
Check the game files and start playing.	Comprueba los archivos del juego y empieza a jugar.
Display	Pantalla
Window, monitor and how the picture fits your screen.	Ventana, monitor y cómo se ajusta la imagen a tu pantalla.
Graphics	Gráficos
Graphics card, render resolution, anti-aliasing and texture filtering.	Tarjeta gráfica, resolución de render, antialiasing y filtrado de texturas.
Gameplay	Juego
Language, and what the window shows while you play.	Idioma, y lo que muestra la ventana mientras juegas.
Online	En línea
Add friends and see who is online. Play them from Multiplayer > Online Match.	Añade amigos y mira quién está en línea. Juega contra ellos desde Multijugador > Partida en línea.
Achievements	Logros
Your achievements on this PC.	Tus logros en este PC.
Controls	Controles
Controller and keyboard.	Mando y teclado.
About	Acerca de
About this port, and where your files and settings live.	Acerca de este port, y dónde están tus archivos y ajustes.
Play applies the changes. Save keeps them without starting.	Jugar aplica los cambios. Guardar los conserva sin iniciar.
Enter  Play     Alt+F4  Quit     Ctrl+S  Save	Intro  Jugar     Alt+F4  Salir     Ctrl+S  Guardar
PC PORT   ·   	PC PORT   ·   
Settings saved. Starting game...	Ajustes guardados. Iniciando el juego...
Could not restart the game. Press Play to try again.	No se pudo reiniciar el juego. Pulsa Jugar para volver a intentarlo.
Wait for the current install to finish.	Espera a que termine la instalación en curso.
Wait for the install to finish.	Espera a que termine la instalación.
The game files are not ready: see the Play page.	Los archivos del juego no están listos: consulta la página Jugar.
Installing game files	Instalando archivos del juego
No game folder was given: start the game with --game_data_root.	No se indicó carpeta del juego: inicia el juego con --game_data_root.
Game package	Paquete del juego
Title ID: 584108A4. This port requires your own Xbox Live Arcade game package (Install Game). Title Update #1 is optional (Install Title Update) and plays the updated game version 0.0.2.3; removing it returns to version 0.0.1.3. Settings, saves and achievements are kept either way. No game files or Title Update files are included with this port.	Title ID: 584108A4. Este port necesita tu propio paquete Xbox Live Arcade del juego (Instalar juego). El Title Update #1 es opcional (Instalar Title Update) y ejecuta la versión 0.0.2.3 del juego; quitarlo vuelve a la versión 0.0.1.3. Los ajustes, partidas guardadas y logros se conservan en ambos casos. Este port no incluye archivos del juego ni del Title Update.
Select the Super Street Fighter II Turbo HD Remix Xbox Live Arcade package	Selecciona el paquete Xbox Live Arcade de Super Street Fighter II Turbo HD Remix
Select the Super Street Fighter II Turbo HD Remix Title Update #1 package	Selecciona el paquete Title Update #1 de Super Street Fighter II Turbo HD Remix
Xbox 360 package	Paquete de Xbox 360
All files	Todos los archivos
Could not open the file picker. Install xdg-desktop-portal, zenity, or kdialog.	No se pudo abrir el selector de archivos. Instala xdg-desktop-portal, zenity o kdialog.
Reading package...	Leyendo paquete...
Install failed: 	Error de instalación: 
. 	. 
Display mode	Modo de pantalla
How the game starts. Borderless Fullscreen fills the monitor. F11 switches while playing.	Cómo se inicia el juego. Pantalla completa sin bordes llena el monitor. F11 cambia mientras juegas.
Windowed	Ventana
Borderless Fullscreen	Pantalla completa sin bordes
Window size	Tamaño de ventana
The game window's size in Windowed mode.	El tamaño de la ventana del juego en modo Ventana.
Monitor	Monitor
The display the game opens on.	La pantalla en la que se abre el juego.
Aspect Ratio	Relación de aspecto
Sets the game's target rendering format and the Window size choices.	Define el formato de render del juego y las opciones de tamaño de ventana.
16:9 Original	16:9 Original
21:9 Ultrawide	21:9 Ultrapanorámico
32:9 Super Ultrawide	32:9 Superultrapanorámico
VSync	VSync
On prevents tearing. Off allows it, for the lowest latency and G-Sync/FreeSync.	Activado evita el tearing. Desactivado lo permite, para la menor latencia y G-Sync/FreeSync.
Off	Desactivado
On	Activado
Presentation	Presentación
Controls how the rendered image fits a window or display with a different aspect ratio.	Controla cómo se ajusta la imagen a una ventana o pantalla con otra relación de aspecto.
Letterbox	Bandas negras
Stretch	Estirar
Fight Area	Área de combate
Original keeps the game's original fight framing. Fill 16:9 expands the fight area to use the full 16:9 frame and removes the black borders from Character Select and VS.	Original mantiene el encuadre original del combate. Llenar 16:9 amplía el área de combate a todo el cuadro 16:9 y quita los bordes negros de la selección de personajes y del VS.
Original	Original
Fill 16:9	Llenar 16:9
Default	Predeterminado
   (	   (
 on screen)	 en pantalla)
Display 	Pantalla 
 (not connected)	 (no conectada)
 (primary)	 (principal)
Graphics card	Tarjeta gráfica
Selects which GPU renders the game and restarts the game window.	Elige la GPU que dibuja el juego y reinicia la ventana del juego.
Render resolution	Resolución de render
Draws the game at a multiple of its own picture, then scales it to the window. Higher is sharper and costs more GPU time. Window size is separate.	Dibuja el juego a un múltiplo de su propia imagen y luego la ajusta a la ventana. Más alta es más nítida y exige más GPU. El tamaño de ventana es aparte.
 — Recommended for 1440p	 — Recomendado para 1440p
Internal render resolution	Resolución de render interna
Renders the game internally at a lower resolution, then scales it to the selected render resolution. Lower values improve GPU performance but reduce image sharpness.	Dibuja el juego internamente a menor resolución y luego la ajusta a la resolución de render elegida. Valores bajos mejoran el rendimiento de la GPU pero reducen la nitidez.
100% Native	100 % Nativa
75% Performance	75 % Rendimiento
50% Low-end	50 % Equipos modestos
Internal render resolution: 	Resolución de render interna: 
Anti-aliasing	Antialiasing
Smooths jagged edges after the frame is drawn. Extreme is softer but cleaner.	Suaviza los bordes dentados tras dibujar la imagen. Extremo es más suave pero más limpio.
FXAA	FXAA
FXAA Extreme	FXAA Extremo
Multisampling	Multisampling
Any parts of the scene the game draws with multisampling cannot be turned off. 2× MSAA is fastest; try 4× only if the 2× parts show graphics problems.	Las partes de la escena que el juego dibuja con multisampling no se pueden desactivar. 2× MSAA es el más rápido; prueba 4× solo si las partes a 2× muestran fallos gráficos.
2× MSAA	2× MSAA
4× MSAA (Compatibility)	4× MSAA (Compatibilidad)
Texture filtering	Filtrado de texturas
Anisotropic filtering keeps textures sharp at oblique angles. Game leaves it to the game.	El filtrado anisotrópico mantiene nítidas las texturas vistas en ángulo. Juego deja la elección al juego.
Game	Juego
Skip intro	Saltar intro
Enable Akuma	Activar Akuma
Unlocks the original Akuma on Character Select without the secret input sequence.	Desbloquea al Akuma original en la selección de personajes sin la secuencia secreta.
Enable Evil Ryu and Violent Ken	Activar Evil Ryu y Violent Ken
Adds Evil Ryu and Violent Ken as selectable fighters. The original roster stays available.	Añade a Evil Ryu y Violent Ken como luchadores seleccionables. La plantilla original sigue disponible.
Akuma bug fixes	Correcciones de Akuma
Experimental. Fixes HD Remix Akuma bugs documented by designer David Sirlin: red fireball startup, Dragon Punch startup and the Raging Demon escape after blockstun. Classic Akuma and online matches stay original.	Experimental. Corrige errores del Akuma de HD Remix documentados por el diseñador David Sirlin: arranque de la bola de fuego roja, arranque del Dragon Punch y la escapatoria del Raging Demon tras bloquear. Akuma Classic y las partidas en línea siguen siendo originales.
Evil Ryu and Violent Ken are unavailable: required character files are missing or damaged. Reinstall this release.	Evil Ryu y Violent Ken no están disponibles: faltan archivos de personaje necesarios o están dañados. Reinstala esta versión.
Evil Ryu is unavailable: required character files are missing or damaged. Reinstall this release.	Evil Ryu no está disponible: faltan archivos de personaje necesarios o están dañados. Reinstala esta versión.
Violent Ken is unavailable: required character files are missing or damaged. Reinstall this release.	Violent Ken no está disponible: faltan archivos de personaje necesarios o están dañados. Reinstala esta versión.
Start directly at the title screen	Empezar directamente en la pantalla de título
Frame rate in title	FPS en el título
Shows the game's frame rate in the window title: Super Street Fighter II Turbo HD Remix | FPS: 60.00	Muestra la tasa de fotogramas del juego en el título de la ventana: Super Street Fighter II Turbo HD Remix | FPS: 60.00
Render resolution in title	Resolución en el título
Shows the game's render resolution in the window title	Muestra la resolución de render del juego en el título de la ventana
Frame counter	Contador de fotogramas
Shows the game's frame rate in the corner. F2 switches it while playing.	Muestra la tasa de fotogramas en la esquina. F2 lo cambia mientras juegas.
Hidden	Oculto
Shown	Visible
Infinite Time	Tiempo infinito
Prevents the fight timer from decreasing. F10 toggles it while playing.	Impide que baje el temporizador del combate. F10 lo cambia mientras juegas.
Infinite Time is disabled while Online play is enabled.	El tiempo infinito está desactivado mientras el juego en línea esté activado.
Infinite Time: On	Tiempo infinito: activado
Infinite Time: Off	Tiempo infinito: desactivado
Netplay Determinism Test	Prueba de determinismo de red
Developer: runs rollback save/load/resimulation checks during Local Versus matches.	Desarrollador: ejecuta comprobaciones de guardado, carga y resimulación del rollback durante las partidas Versus locales.
Netplay Test	Prueba de red
Developer: plays one Local Versus fight against another instance of the game over UDP. Host waits for a peer; Join connects to Peer Address. Both instances must be the same game version.	Desarrollador: juega un combate Versus local contra otra instancia del juego por UDP. Host espera a otro jugador; Unirse se conecta a la dirección indicada. Ambas instancias deben tener la misma versión del juego.
Host	Host
Join	Unirse
Peer Address	Dirección del otro jugador
IPv4 address of the Host instance. Shown only when Join is selected.	Dirección IPv4 de la instancia Host. Solo se muestra cuando se elige Unirse.
Local player names	Nombres de jugadores locales
Names shown in Local Match. Online Match uses your Online name.	Nombres mostrados en la Partida local. La Partida en línea usa tu nombre en línea.
Player 1	Jugador 1
Player 2	Jugador 2
Up to 15 characters.	Hasta 15 caracteres.
Enter a name.	Escribe un nombre.
Maximum 15 characters.	Máximo 15 caracteres.
Name is too long for the game (15-byte limit).	Nombre demasiado largo para el juego (límite de 15 bytes).
That name has a character that cannot be used.	Ese nombre tiene un carácter que no se puede usar.
Online play	Juego en línea
Lets the game's own Online Match menu create and join matches. Players meet through the online service; the fight itself runs directly between your PCs.	Permite que el menú Partida en línea del juego cree partidas y se una a ellas. Los jugadores se encuentran mediante el servicio en línea; el combate se juega directamente entre vuestros PC.
Online name	Nombre en línea
What other players see: up to 16 letters, digits, - or _.	Lo que ven los demás jugadores: hasta 16 letras, cifras, - o _.
Ping display	Indicador de ping
Shows the round trip to the other player in game. F3 switches it while playing.	Muestra el tiempo de ida y vuelta hasta el otro jugador. F3 lo cambia mientras juegas.
Run the Connection test on the Online page before playing online.	Ejecuta la prueba de conexión en la página En línea antes de jugar en línea.
Connection test required	Prueba de conexión necesaria
Install the game to see its achievements.	Instala el juego para ver sus logros.
The achievements could not be read from the game files.	No se pudieron leer los logros de los archivos del juego.
%d / %d unlocked	%d / %d desbloqueados
%d / %d unlocked     %d / %d G	%d / %d desbloqueados     %d / %d G
UNLOCKED	DESBLOQUEADO
Controller	Mando
Automatic: Xbox controllers work without setup.	Automático: los mandos de Xbox funcionan sin configurar.
Keyboard	Teclado
Use the keyboard for gameplay controls together with the controller.	Usa el teclado para los controles de juego junto con el mando.
Keyboard defaults	Teclado predeterminado
Puts the keyboard controls back to their standard layout.	Devuelve los controles del teclado a su disposición estándar.
Reset to defaults	Restablecer predeterminados
Put every key back to its default?	¿Devolver cada tecla a su valor predeterminado?
Reset	Restablecer
Keyboard controls reset to defaults.	Controles del teclado restablecidos.
Keyboard controls	Controles del teclado
Click a key, then press the new one. Esc cancels.	Haz clic en una tecla y pulsa la nueva. Esc cancela.
That key cannot be used.	Esa tecla no se puede usar.
Left bumper	Botón superior izquierdo
Right bumper	Botón superior derecho
Left trigger	Gatillo izquierdo
Right trigger	Gatillo derecho
Left stick up	Stick izquierdo arriba
Left stick down	Stick izquierdo abajo
Left stick left	Stick izquierdo a la izquierda
Left stick right	Stick izquierdo a la derecha
Left stick press	Pulsar stick izquierdo
Right stick up	Stick derecho arriba
Right stick down	Stick derecho abajo
Right stick left	Stick derecho a la izquierda
Right stick right	Stick derecho a la derecha
Right stick press	Pulsar stick derecho
D-pad up	Cruceta arriba
D-pad down	Cruceta abajo
D-pad left	Cruceta izquierda
D-pad right	Cruceta derecha
View / Back	Vista / Atrás
Menu / Start	Menú / Start
None	Ninguno
 or 	 o 
Show this launcher	Mostrar este launcher
Off starts the game directly. Hold Shift while starting to bring it back.	Desactivado inicia el juego directamente. Mantén Mayús al iniciar para volver a mostrarlo.
At startup	Al iniciar
Reset settings	Restablecer ajustes
Put every setting back to its default.	Devuelve cada ajuste a su valor predeterminado.
Reset all settings	Restablecer todos los ajustes
Put every setting back to its default?	¿Devolver cada ajuste a su valor predeterminado?
Settings reset to defaults.	Ajustes restablecidos.
Press a key...  (Esc cancels)	Pulsa una tecla...  (Esc cancela)
(none)	(ninguna)
Cancel	Cancelar
Confirm	Confirmar
Back	Atrás
Quit	Salir
Save	Guardar
PLAY	JUGAR
Settings saved.	Ajustes guardados.
Could not save the settings.	No se pudieron guardar los ajustes.
Game files	Archivos del juego
Where the game data is read from.	De dónde se leen los datos del juego.
Open game folder	Abrir carpeta del juego
Saves and settings	Partidas guardadas y ajustes
Open data folder	Abrir carpeta de datos
Saves and settings are stored in the previous system folder, because moving them into the portable user_data folder failed. It is tried again at the next start	Las partidas guardadas y los ajustes están en la carpeta anterior del sistema, porque falló su traslado a la carpeta portátil user_data. Se volverá a intentar en el próximo inicio
Saves and settings are stored in the system user data folder, because the portable user_data folder is not writable	Las partidas guardadas y los ajustes están en la carpeta de datos de usuario del sistema, porque la carpeta portátil user_data no admite escritura
Saves and settings are stored in the folder given by --user_data_root	Las partidas guardadas y los ajustes están en la carpeta indicada por --user_data_root
Saves and settings are stored in the portable user_data folder	Las partidas guardadas y los ajustes están en la carpeta portátil user_data
Settings file	Archivo de ajustes
Your launcher choices, as plain text. Loaded after ssf2t_hd_remix.toml.	Tus opciones del launcher, en texto plano. Se carga después de ssf2t_hd_remix.toml.
Show settings file	Mostrar archivo de ajustes
Diagnostics	Diagnóstico
Detailed logging	Registro detallado
Keeps logs for normal sessions. Crash diagnostics are always preserved.	Conserva los registros de las sesiones normales. Los diagnósticos de fallos siempre se conservan.
Logs folder	Carpeta de registros
Open the folder containing session and crash logs	Abre la carpeta con los registros de sesión y de fallos
Open logs folder	Abrir carpeta de registros
Port version	Versión del port
Libraries	Bibliotecas
Xbox Live Arcade, title 584108A4, game version 	Xbox Live Arcade, título 584108A4, versión del juego 
 (Title Update #1)	 (Title Update #1)
Reinstall Game	Reinstalar juego
Install Game	Instalar juego
Remove Title Update	Quitar Title Update
Install Title Update	Instalar Title Update
Extracting game files...	Extrayendo archivos del juego...
Verifying installation...	Verificando la instalación...
Finishing...	Terminando...
Extracting the Title Update...	Extrayendo el Title Update...
Verifying the Title Update...	Verificando el Title Update...
Game installed	Juego instalado
Press Play to start the game.	Pulsa Jugar para iniciar el juego.
Install cancelled	Instalación cancelada
The game files were not changed.	Los archivos del juego no se modificaron.
No game folder	Sin carpeta del juego
Start the game with --game_data_root to choose where the game files go.	Inicia el juego con --game_data_root para elegir dónde van los archivos del juego.
Game folder not empty	La carpeta del juego no está vacía
The game folder holds other files, so it was not replaced.	La carpeta del juego tiene otros archivos, así que no se reemplazó.
Could not open the file	No se pudo abrir el archivo
Check that the file exists and that it is not in use.	Comprueba que el archivo existe y no está en uso.
Not an Xbox 360 package	No es un paquete de Xbox 360
The selected file is not an Xbox 360 content package.	El archivo elegido no es un paquete de contenido de Xbox 360.
Wrong package	Paquete incorrecto
This is not a Super Street Fighter II Turbo HD Remix package.	No es un paquete de Super Street Fighter II Turbo HD Remix.
Unsupported package	Paquete no compatible
This package uses a layout the installer cannot read.	Este paquete usa una estructura que el instalador no puede leer.
Damaged package	Paquete dañado
The package is damaged or incomplete. Check the file and try again.	El paquete está dañado o incompleto. Comprueba el archivo y vuelve a intentarlo.
Not enough disk space	No hay suficiente espacio en disco
Free up space next to the game files and try again.	Libera espacio junto a los archivos del juego y vuelve a intentarlo.
Could not write the game files	No se pudieron escribir los archivos del juego
Check that the game folder is writable and not in use.	Comprueba que la carpeta del juego admite escritura y no está en uso.
Incompatible online builds. Update both games.	Versiones en línea incompatibles. Actualiza ambos juegos.
The game title updates do not match.	Las actualizaciones del juego son distintas.
The lobby is no longer available.	La sala ya no está disponible.
The opponent disconnected.	El rival se ha desconectado.
Invitation expired or lobby unavailable.	Invitación caducada o sala no disponible.
Leave this lobby? If you host it, the other players will be disconnected.	¿Salir de la sala? Si eres el anfitrión, los demás jugadores se desconectarán.
Leave and join	Salir y unirse
Different version of the game	Otra versión del juego
This port requires the supported Super Street Fighter II Turbo HD Remix Xbox Live Arcade release, game version 0.0.1.3.	Este port necesita la versión Xbox Live Arcade compatible de Super Street Fighter II Turbo HD Remix, versión del juego 0.0.1.3.
Game files missing	Faltan archivos del juego
The package does not contain the game files this port needs.	El paquete no contiene los archivos del juego que necesita este port.
Not the game package	No es el paquete del juego
This package is neither the game nor its Title Update. Install the Xbox Live Arcade game package, or Title Update #1.	Este paquete no es ni el juego ni su Title Update. Instala el paquete Xbox Live Arcade del juego, o el Title Update #1.
Unsupported Title Update	Title Update no compatible
This port supports Super Street Fighter II Turbo HD Remix Title Update #1, which updates the game to version 0.0.2.3.	Este port es compatible con el Title Update #1 de Super Street Fighter II Turbo HD Remix, que actualiza el juego a la versión 0.0.2.3.
This is a Title Update package	Esto es un paquete Title Update
Use Install Title Update to install it.	Usa Instalar Title Update para instalarlo.
This is the Xbox Live Arcade game package	Esto es el paquete Xbox Live Arcade del juego
Use Install Game to install it.	Usa Instalar juego para instalarlo.
Install failed	Error de instalación
\nDetected game version: 	\nVersión del juego detectada: 
\nExpected game version: 	\nVersión del juego esperada: 
unknown	desconocida
Title Update #1 installed	Title Update #1 instalado
Game package installed	Paquete del juego instalado
Now install the Xbox Live Arcade game package the same way.	Ahora instala del mismo modo el paquete Xbox Live Arcade del juego.
See the Play page for the files that are still needed.	Consulta la página Jugar para ver los archivos que aún faltan.
Title Update #1 not installed	Title Update #1 no instalado
There was nothing to remove.	No había nada que quitar.
Title Update #1 removed	Title Update #1 quitado
The game is back to version 	El juego ha vuelto a la versión 
. Click Install Title Update to reinstall it.	. Haz clic en Instalar Title Update para reinstalarlo.
Install the game package to play.	Instala el paquete del juego para jugar.
Title Update not playable here	Title Update no jugable aquí
Remove it to play GAME VER 	Quítalo para jugar a GAME VER 
 · TITLE ID 	 · TITLE ID 
Ready to play · Title Update #1	Listo para jugar · Title Update #1
Ready to play	Listo para jugar
GAME VER 	GAME VER 
Game package needed	Falta el paquete del juego
Title Update #1 installed · GAME VER target 	Title Update #1 instalado · GAME VER de destino 
Different Title Update	Otro Title Update
TITLE UPDATE 	TITLE UPDATE 
 · TARGET 	 · DESTINO 
Install the game package to play. Title Update #1 is optional.	Instala el paquete del juego para jugar. El Title Update #1 es opcional.
This port needs game version 	Este port necesita la versión del juego 
; Title Update #1 (	; el Title Update #1 (
) is optional.	) es opcional.
The installed default.xex is 	El default.xex instalado es 
not a supported game executable	un ejecutable del juego no compatible
version 	versión 
, CRC32 	, CRC32 
The installed default.xexp 	El default.xexp instalado 
is not a supported Title Update	no es un Title Update compatible
updates the game to 	actualiza el juego a 
. Click Remove Title Update, or install the supported Title Update #1 over it. 	. Haz clic en Quitar Title Update, o instala encima el Title Update #1 compatible. 
The Title Update is installed and will be kept. Click Install Game and select the Xbox Live Arcade game package. 	El Title Update está instalado y se conservará. Haz clic en Instalar juego y elige el paquete Xbox Live Arcade del juego. 
This port requires your own Super Street Fighter II Turbo HD Remix Xbox Live Arcade game package, installed with Install Game. Title Update #1 is optional and is installed with Install Title Update.	Este port necesita tu propio paquete Xbox Live Arcade de Super Street Fighter II Turbo HD Remix, instalado con Instalar juego. El Title Update #1 es opcional y se instala con Instalar Title Update.
This copy of the program cannot run the installed Title Update. Click Remove Title Update to play game version 	Esta copia del programa no puede ejecutar el Title Update instalado. Haz clic en Quitar Title Update para jugar a la versión del juego 
The game executable loaded as version 	El ejecutable del juego se cargó como versión 
, but the installed game files call for version 	, pero los archivos del juego instalados piden la versión 
. Reinstall the game package from the launcher's Play page.	. Reinstala el paquete del juego desde la página Jugar del launcher.
Checking for updates	Buscando actualizaciones
Update available	Actualización disponible
Downloading installation files	Descargando archivos de instalación
Elapsed time	Tiempo transcurrido
Installation failed	Error de instalación
Could not start the installed game. Open Installation to repair it.	No se pudo iniciar el juego instalado. Abre Instalación para repararlo.
Compiling HD Remix Enhanced	Compilando HD Remix Enhanced
Validating your original game and Title Update	Validando el juego original y la actualización
Generating recompiled code from your game	Generando código a partir de tus archivos
Preparing the pinned Linux toolchain	Preparando las herramientas de compilación de Linux
Extracting the Linux toolchain	Extrayendo las herramientas de compilación de Linux
Preparing CMake and Ninja	Preparando CMake y Ninja
Preparing LLVM 20.1.8	Preparando LLVM 20.1.8
Build ready	Compilación completada
Downloading update	Descargando actualización
Verifying update	Verificando actualización
Update ready	Actualización lista
Update check failed	Error al buscar actualizaciones
Update failed	Error de actualización
Release notes	Notas de la versión
Contacting GitHub...	Conectando con GitHub...
Version 	Versión 
 is available	 está disponible
You are using 	Estás usando 
UPDATE NOW	ACTUALIZAR AHORA
Automatic installation is not available.	La instalación automática no está disponible.
Downloading update 	Descargando actualización 
Checking the download and preparing the files.	Comprobando la descarga y preparando los archivos.
 is ready. The launcher will restart.	 está lista. El launcher se reiniciará.
RESTART TO UPDATE	REINICIAR PARA ACTUALIZAR
Check your connection and try again.	Comprueba tu conexión y vuelve a intentarlo.
RETRY	REINTENTAR
The update helper is missing from this installation. Reinstall this release to enable automatic updates.	Falta el asistente de actualización en esta instalación. Reinstala esta versión para activar las actualizaciones automáticas.
Automatic installation is available in the AppImage build.	La instalación automática está disponible en la versión AppImage.
Automatic installation is not available in this build.	La instalación automática no está disponible en esta versión.
The release response is too large.	La respuesta de la versión es demasiado grande.
This build's version could not be read.	No se pudo leer la versión de este programa.
The update address is not secure.	La dirección de actualización no es segura.
The update response could not be read.	No se pudo leer la respuesta de actualización.
The updater has no package name for this build.	El actualizador no tiene nombre de paquete para esta versión.
The latest release does not include 	La última versión no incluye 
The update package address is not secure.	La dirección del paquete de actualización no es segura.
The update package has an invalid size.	El paquete de actualización tiene un tamaño no válido.
The checksum address is not secure.	La dirección de la suma de comprobación no es segura.
The update check could not start.	No se pudo iniciar la búsqueda de actualizaciones.
The update check failed.	La búsqueda de actualizaciones falló.
The published checksum file does not match its own digest.	El archivo de sumas de comprobación publicado no coincide con su propio hash.
The published checksum file is not valid.	El archivo de sumas de comprobación publicado no es válido.
The release does not provide a trusted SHA-256 checksum.	La versión no ofrece una suma de comprobación SHA-256 fiable.
The update download is incomplete.	La descarga de la actualización está incompleta.
The downloaded update does not match its SHA-256 checksum.	La actualización descargada no coincide con su suma de comprobación SHA-256.
Cannot write the update manifest.	No se puede escribir el manifiesto de actualización.
The update download could not start.	No se pudo iniciar la descarga de la actualización.
The update download failed.	La descarga de la actualización falló.
The update helper is missing from this installation.	Falta el asistente de actualización en esta instalación.
The update helper is only used on Windows.	El asistente de actualización solo se usa en Windows.
Cannot find a temporary folder for the update.	No se encuentra una carpeta temporal para la actualización.
Cannot find a free temporary folder for the update.	No se encuentra una carpeta temporal libre para la actualización.
The update workspace cannot be inside the installation.	El espacio de trabajo de la actualización no puede estar dentro de la instalación.
Cannot create the update workspace.	No se puede crear el espacio de trabajo de la actualización.
Not a valid web address.	No es una dirección web válida.
Could not start the download.	No se pudo iniciar la descarga.
Could not reach the server. Check your internet connection and try again.	No se pudo contactar con el servidor. Comprueba tu conexión a internet y vuelve a intentarlo.
The server answered 	El servidor respondió 
Cancelled.	Cancelado.
The download was interrupted.	La descarga se interrumpió.
curl is needed to download. Install it with your package manager.	Se necesita curl para descargar. Instálalo con tu gestor de paquetes.
The download failed. Check your internet connection and try again.	La descarga falló. Comprueba tu conexión a internet y vuelve a intentarlo.
Cannot write 	No se puede escribir 
The request headers are not valid.	Los encabezados de la solicitud no son válidos.
Only web addresses can be downloaded.	Solo se pueden descargar direcciones web.
The server took too long to answer.	El servidor tardó demasiado en responder.
The server sent more data than expected.	El servidor envió más datos de lo esperado.
The download address is not allowed.	La dirección de descarga no está permitida.
The server sent an invalid redirect.	El servidor envió una redirección no válida.
The server redirected too many times.	El servidor redirigió demasiadas veces.
Could not prepare the program environment.	No se pudo preparar el entorno del programa.
Could not start the program (	No se pudo iniciar el programa (
).	).
The launcher process could not be opened.	No se pudo abrir el proceso del launcher.
The launcher did not exit in time.	El launcher no se cerró a tiempo.
Waiting for the launcher failed.	Falló la espera del launcher.
Automatic updates are only available in the Linux AppImage build.	Las actualizaciones automáticas solo están disponibles en la versión AppImage de Linux.
The downloaded AppImage or the installed AppImage is missing.	Falta la AppImage descargada o la instalada.
The update was downloaded over the installed AppImage.	La actualización se descargó sobre la AppImage instalada.
Cannot find a free temporary name next to the installed AppImage.	No hay un nombre temporal libre junto a la AppImage instalada.
Cannot write the updated AppImage next to the installed one.	No se puede escribir la AppImage actualizada junto a la instalada.
Cannot read the installed AppImage.	No se puede leer la AppImage instalada.
Cannot make the updated AppImage executable.	No se puede hacer ejecutable la AppImage actualizada.
The updated AppImage could not be verified.	No se pudo verificar la AppImage actualizada.
Cannot back up the installed AppImage.	No se puede hacer copia de seguridad de la AppImage instalada.
Cannot replace the installed AppImage.	No se puede reemplazar la AppImage instalada.
 The previous AppImage could not be restored.	 No se pudo restaurar la AppImage anterior.
The release response is missing 	A la respuesta de la versión le falta 
The release response has an invalid 	La respuesta de la versión tiene un campo no válido: 
The release response is not a JSON object.	La respuesta de la versión no es un objeto JSON.
The release tag is not a semantic version: 	La etiqueta de la versión no es una versión semántica: 
The release response has an invalid assets list.	La respuesta de la versión tiene una lista de archivos no válida.
The release response has an invalid asset.	La respuesta de la versión tiene un archivo no válido.
The release response has an asset without a size.	La respuesta de la versión tiene un archivo sin tamaño.
The release response has an asset with an invalid size.	La respuesta de la versión tiene un archivo con tamaño no válido.
Share this code so another player can add you.	Comparte este código para que otro jugador pueda añadirte.
Checks that you can reach the online service and that other players can reach you. Takes a few seconds.	Comprueba que llegas al servicio en línea y que otros jugadores llegan a ti. Tarda unos segundos.
Cannot reach the online service right now. Run the Connection test for details.	No se puede contactar con el servicio en línea ahora. Ejecuta la prueba de conexión para ver detalles.
No friends yet. Add someone with their friend code.	Aún no tienes amigos. Añade a alguien con su código de amigo.
Infinite Time was turned off because Online play is on.	Se desactivó el tiempo infinito porque el juego en línea está activado.
Other players see 	Los demás jugadores ven 
Game versions do not match	Las versiones del juego no coinciden
New friend request	Nueva solicitud de amistad
 wants to be your friend	 quiere ser tu amigo
     Accept	     Aceptar
Decline	Rechazar
Your friend code	Tu código de amigo
Not available right now	No disponible ahora
Secret characters	Personajes secretos
Akuma, Evil Ryu and Violent Ken are in an Online Match only when both players have them on. Turn them on in Gameplay.	Akuma, Evil Ryu y Violent Ken están en una Partida en línea solo si ambos jugadores los tienen activados. Actívalos en Juego.
Available	Disponible
Disabled locally	Desactivado localmente
Disabled by opponent	Desactivado por el rival
Unsupported by opponent	No compatible con el rival
Unsupported by the service	No compatible con el servicio
Waiting for opponent	Esperando al rival
Enabled locally	Activado localmente
Connecting...	Conectando...
Copy	Copiar
Friend code copied.	Código de amigo copiado.
Could not copy the friend code.	No se pudo copiar el código de amigo.
Connection test	Prueba de conexión
Testing...	Probando...
Run test	Iniciar prueba
Settings	Ajustes
Friends	Amigos
Lobby	Sala
Show me in Lobby	Mostrarme en la sala
Turn on to let other players of this game see your Online name in the Lobby and send you a friend request.	Actívalo para que otros jugadores de este juego vean tu nombre en línea en la sala y te envíen solicitudes de amistad.
Other players of this game can see your Online name, status, platform and game version in the Lobby and send you a friend request. Nothing else about you is shown.	Otros jugadores de este juego ven tu nombre en línea, estado, plataforma y versión del juego en la sala y pueden enviarte una solicitud de amistad. No se muestra nada más sobre ti.
Players in the Lobby	Jugadores en la sala
Could not refresh the Lobby.	No se pudo actualizar la sala.
The online service does not have the public Lobby yet.	El servicio en línea aún no tiene la sala pública.
Cannot read the Lobby right now.	No se puede leer la sala ahora.
Looking for players...	Buscando jugadores...
No players are in the Lobby right now.	No hay jugadores en la sala ahora.
Add friend	Añadir amigo
Friend	Amigo
Request sent	Solicitud enviada
Add a friend	Añadir un amigo
Their friend code, for example ABCD-EFGH.	Su código de amigo, por ejemplo ABCD-EFGH.
Send request	Enviar solicitud
That is not a valid friend code.	No es un código de amigo válido.
Your request is waiting for an answer.	Tu solicitud espera respuesta.
Cancel request	Cancelar solicitud
Remove	Quitar
Player	Jugador
If Windows asks whether to allow network access, choose Allow access so other players can connect to you.	Si Windows pregunta si permitir el acceso a la red, elige Permitir acceso para que otros jugadores puedan conectarse contigo.
Ping: 	Ping: 
Ping: --	Ping: --
Toggle ping display	Mostrar/ocultar ping
Toggle frame counter	Mostrar/ocultar contador de fotogramas
Invite a friend	Invitar a un amigo
Invite a friend##invite_picker	Invitar a un amigo##invite_picker
No friends yet. Add them on the launcher's Online page.	Aún no tienes amigos. Añádelos en la página En línea del launcher.
A  Invite     B  Back	A  Invitar     B  Atrás
Online Match invite##invite_prompt	Invitación a Partida en línea##invite_prompt
 invited you to an Online Match.	 te invitó a una Partida en línea.
Accept	Aceptar
A  Choose     B  Later	A  Elegir     B  Más tarde
A  Select     B  Cancel	A  Elegir     B  Cancelar
Unlock progress is saved automatically	El progreso de desbloqueo se guarda automáticamente
Achievements##overlay	Logros##overlay
B  Back	B  Atrás
Reconnecting	Reconectando
Connecting	Conectando
 · 	 · 
In game · 	En juego · 
Connected · 	Conectado · 
Connecting · 	Conectando · 
Offline	Sin conexión
Online Match	Partida en línea
In game	En juego
 · v	 · v
Game versions do not match.	Las versiones del juego no coinciden.
No player has that friend code.	Ningún jugador tiene ese código de amigo.
That player is not your friend.	Ese jugador no es tu amigo.
Your friend is not online.	Tu amigo no está en línea.
One of you is already in a match.	Uno de vosotros ya está en una partida.
Too many requests. Try again in a moment.	Demasiadas solicitudes. Inténtalo de nuevo en un momento.
The online service needs a different version of the game.	El servicio en línea necesita otra versión del juego.
The online service did not accept this game.	El servicio en línea no aceptó este juego.
Unable to reach online service.	No se puede contactar con el servicio en línea.
The connection through the online service is not available.	La conexión mediante el servicio en línea no está disponible.
The online service refused the request (	El servicio en línea rechazó la solicitud (
Online identity is unavailable.	La identidad en línea no está disponible.
You are now friends.	Ya sois amigos.
Friend request sent.	Solicitud de amistad enviada.
Invite sent to 	Invitación enviada a 
The match was closed.	La partida se cerró.
 wants to be your friend.	 quiere ser tu amigo.
 is now your friend.	 ya es tu amigo.
Create an Online Match first.	Crea primero una Partida en línea.
Connecting to 	Conectando con 
Connected with 	Conectado con 
 disconnected.	 se desconectó.
 left the match.	 abandonó la partida.
The connection to 	La conexión con 
 was lost.	 se perdió.
SESSION ENDED	SESIÓN FINALIZADA
NETWORK ERROR	ERROR DE RED
The other player left the lobby.	El otro jugador abandonó la sala.
The online session has ended.	La sesión online ha finalizado.
The connection to the other player was lost.	Se perdió la conexión con el otro jugador.
Communication timed out.	Se agotó el tiempo de comunicación.
Connection lost. Reconnecting...	Conexión perdida. Reconectando...
A selected fighter is unavailable to one of the players.	Uno de los jugadores no puede usar un luchador seleccionado.
The match lost synchronization. Please join a new match.	La partida perdió la sincronización. Entra en otra partida.
The opponent did not finish connecting.	El rival no completó la conexión.
The players could not agree on the fighters or initial match state.	Los jugadores no pudieron acordar los luchadores o el estado inicial de la partida.
Not connected to the online service.	Sin conexión al servicio en línea.
That is your own friend code.	Ese es tu propio código de amigo.
Already friends.	Ya sois amigos.
Friend request already pending.	Solicitud de amistad ya pendiente.
Could not connect to 	No se pudo conectar con 
: their connection details never arrived.	: sus datos de conexión nunca llegaron.
: the online service is out of date.	: el servicio en línea está desactualizado.
: no direct connection between your networks.	: no hay conexión directa entre vuestras redes.
Your friend	Tu amigo
Cannot reach the online service. Check your internet connection.	No se puede contactar con el servicio en línea. Comprueba tu conexión a internet.
 Direct peer connectivity will be verified when joining a match.	 La conexión directa entre jugadores se comprobará al unirse a una partida.
The online service answered unexpectedly.	El servicio en línea respondió de forma inesperada.
Online service	Servicio en línea
Your online identity could not be created.	No se pudo crear tu identidad en línea.
 ms	 ms
Connected.	Conectado.
 on UDP port 	 en el puerto UDP 
Direct connections	Conexiones directas
Cannot open UDP port 	No se puede abrir el puerto UDP 
. Another program may already be using it, or network security may be blocking it.	. Puede que otro programa ya lo use, o que la seguridad de la red lo bloquee.
Not checked.	No comprobado.
May be blocked by your network or firewall	Puede estar bloqueado por tu red o cortafuegos
UDP endpoint available	Punto de conexión UDP disponible
, but your network's NAT type could not be confirmed (only one STUN server answered).	, pero no se pudo confirmar el tipo de NAT de tu red (solo respondió un servidor STUN).
UDP endpoint available through your router	Punto de conexión UDP disponible a través de tu router
Your router may stop some players from connecting to you.	Tu router puede impedir que algunos jugadores se conecten contigo.
Router configuration	Configuración del router
Another router is in front of yours (often your provider's), so it cannot be opened automatically.	Hay otro router delante del tuyo (a menudo el de tu proveedor), así que no se puede abrir automáticamente.
Automatic setup is not available on your router.	La configuración automática no está disponible en tu router.
Relay	Relay
Available. A match that cannot connect directly connects through the online service.	Disponible. Una partida que no puede conectarse directamente se conecta mediante el servicio en línea.
Not ready: the online service did not accept this game	No listo: el servicio en línea no aceptó este juego
Not ready: cannot reach the online service	No listo: no se puede contactar con el servicio en línea
Ready for online play	Listo para jugar en línea
Limited: the multiplayer UDP port could not be opened	Limitado: no se pudo abrir el puerto UDP multijugador
Probably ready: your network's NAT type could not be fully tested	Probablemente listo: no se pudo probar del todo el tipo de NAT de tu red
Limited: direct connections may be blocked by your network	Limitado: tu red puede bloquear las conexiones directas
Limited: some players may not be able to connect to you	Limitado: puede que algunos jugadores no puedan conectarse contigo
ONLINE UNAVAILABLE	EN LÍNEA NO DISPONIBLE
Unable to connect to the online service.	No se pudo conectar con el servicio en línea.
Cannot read the release fixture.	No se puede leer el archivo de prueba de la versión.
Checking for updates...	Buscando actualizaciones...
Downloading update...	Descargando actualización...
The update test checksum is not valid.	La suma de comprobación de prueba de la actualización no es válida.
The update job contains an invalid path.	La tarea de actualización contiene una ruta no válida.
The update job contains an invalid argument.	La tarea de actualización contiene un argumento no válido.
Cannot write the update job.	No se puede escribir la tarea de actualización.
Cannot read the downloaded update.	No se puede leer la actualización descargada.
The downloaded update is too large.	La actualización descargada es demasiado grande.
Cannot create the update staging folder.	No se puede crear la carpeta de preparación de la actualización.
The downloaded update is not a valid ZIP archive.	La actualización descargada no es un archivo ZIP válido.
The update archive holds too many files.	El archivo de actualización contiene demasiados archivos.
The update archive is damaged.	El archivo de actualización está dañado.
The update archive holds an entry without a name.	El archivo de actualización contiene una entrada sin nombre.
The update archive contains an unsafe path (	El archivo de actualización contiene una ruta insegura (
The update archive contains a protected path: 	El archivo de actualización contiene una ruta protegida: 
The update archive contains the same path twice: 	El archivo de actualización contiene la misma ruta dos veces: 
The update archive uses an unsupported entry.	El archivo de actualización usa una entrada no compatible.
The update archive contains a symbolic link: 	El archivo de actualización contiene un enlace simbólico: 
The update archive is too large when unpacked.	El archivo de actualización es demasiado grande al descomprimirlo.
The update archive contains a path outside the staging folder.	El archivo de actualización contiene una ruta fuera de la carpeta de preparación.
Cannot write the update file 	No se puede escribir el archivo de actualización 
The update does not contain 	La actualización no contiene 
The update staging folder is missing.	Falta la carpeta de preparación de la actualización.
The update staging folder contains a symbolic link.	La carpeta de preparación de la actualización contiene un enlace simbólico.
The update staging folder contains an unsupported file.	La carpeta de preparación de la actualización contiene un archivo no compatible.
The update staging folder contains an unsafe path (	La carpeta de preparación de la actualización contiene una ruta insegura (
The update staging folder contains a protected path: 	La carpeta de preparación de la actualización contiene una ruta protegida: 
The update staging folder is too large.	La carpeta de preparación de la actualización es demasiado grande.
Cannot read the update staging folder.	No se puede leer la carpeta de preparación de la actualización.
The update archive is empty.	El archivo de actualización está vacío.
The updater requires an invalid file: 	El actualizador pide un archivo no válido: 
The update is missing 	A la actualización le falta 
The update staging folder contains an unsafe path.	La carpeta de preparación de la actualización contiene una ruta insegura.
empty path	ruta vacía
absolute path	ruta absoluta
drive-qualified path	ruta con unidad
path too long	ruta demasiado larga
empty path segment	segmento de ruta vacío
path traversal	ruta que sale de la carpeta
path segment too long	segmento de ruta demasiado largo
invalid character in path	carácter no válido en la ruta
invalid path segment ending	final de segmento de ruta no válido
reserved path name	nombre de ruta reservado
Cannot read 	No se puede leer 
unexpected text after the JSON value	texto inesperado tras el valor JSON
unexpected end of JSON	fin inesperado del JSON
invalid JSON literal	literal JSON no válido
JSON nesting is too deep	anidamiento JSON demasiado profundo
expected ':' after a JSON object key	se esperaba ':' tras una clave de objeto JSON
duplicate JSON object key	clave de objeto JSON duplicada
expected ',' or '}' in a JSON object	se esperaba ',' o '}' en un objeto JSON
expected ',' or ']' in a JSON array	se esperaba ',' o ']' en una matriz JSON
expected a JSON string	se esperaba una cadena JSON
invalid UTF-8 in a JSON string	UTF-8 no válido en una cadena JSON
control character in a JSON string	carácter de control en una cadena JSON
unfinished escape in a JSON string	escape sin terminar en una cadena JSON
unpaired high surrogate in a JSON string	sustituto alto sin pareja en una cadena JSON
invalid low surrogate in a JSON string	sustituto bajo no válido en una cadena JSON
unpaired low surrogate in a JSON string	sustituto bajo sin pareja en una cadena JSON
invalid escape in a JSON string	escape no válido en una cadena JSON
unfinished JSON string	cadena JSON sin terminar
unfinished unicode escape in a JSON string	escape unicode sin terminar en una cadena JSON
invalid unicode escape in a JSON string	escape unicode no válido en una cadena JSON
invalid JSON number	número JSON no válido
Online Match invite	Invitación a Partida en línea
Lobby chat	Chat de la sala
Waiting for an opponent.	Esperando a un rival.
Mute opponent	Silenciar al rival
Wait a moment before sending another message.	Espera un momento antes de enviar otro mensaje.
Enter a single line of text.	Escribe una sola línea de texto.
Message could not be sent.	No se pudo enviar el mensaje.
System default	Predeterminado del sistema
Lobby voice	Voz de la sala
Voice is unavailable in this lobby.	La voz no está disponible en esta sala.
Enable voice	Activar voz
Connecting to voice...	Conectando la voz...
Voice connection failed. Turn voice off and on to retry.	Falló la conexión de voz. Desactiva y activa la voz para reintentarlo.
Hold F8 to talk.	Mantén F8 para hablar.
Voice volume	Volumen de voz
Microphone	Micrófono
Audio output	Salida de audio
Voice settings - F9	Ajustes de voz - F9
is speaking	está hablando
Microphone on	Micrófono activado
New lobby message - F7	Nuevo mensaje en la sala - F7
Error reading entries.	Error al leer las entradas.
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
Achievement Unlocked	Logro desbloqueado
Bug Report	Informe de error
Size	Tamaño
Last written	Última escritura
View selected log	Ver el registro elegido
This report is no longer available online.	Este informe ya no está disponible en línea.
Report a problem and send it with one game log.	Informa de un problema y envíalo con un registro del juego.
No personal user data is intentionally included.	No se incluyen datos personales de forma intencionada.
Before anything is sent, the launcher takes addresses, user and computer names, private folders, passwords, online secrets and other players' details out of the selected log. Automatic filtering cannot promise to catch everything, so open the preview if you want to check what goes out.	Antes de enviar nada, el launcher quita del registro elegido direcciones, nombres de usuario y de equipo, carpetas privadas, contraseñas, secretos en línea y datos de otros jugadores. El filtrado automático no puede garantizarlo todo, así que abre la vista previa si quieres comprobar lo que se envía.
The online service you use cannot take reports yet, so this version cannot send one.	El servicio en línea que usas aún no acepta informes, así que esta versión no puede enviarlos.
A report has an update	Un informe se ha actualizado
Its status changed since you last looked.	Su estado cambió desde la última vez que lo viste.
Show	Mostrar
1. Report the problem	1. Informa del problema
2. Choose one game log	2. Elige un registro del juego
3. Preview what will be sent	3. Revisa lo que se enviará
4. Send	4. Envía
Please describe the problem, minimum 10 characters	Describe el problema, mínimo 10 caracteres
What were you doing, what went wrong, and does it happen every time?	¿Qué estabas haciendo, qué salió mal, y pasa siempre?
No game log is available yet, so a report cannot be sent. Start the game once and try again. With Detailed logging off on the About page, only sessions that crashed keep a log.	Aún no hay ningún registro del juego, así que no se puede enviar un informe. Inicia el juego una vez y vuelve a intentarlo. Con el registro detallado desactivado en la página Acerca de, solo las sesiones que fallaron conservan un registro.
There is no game log to send.	No hay ningún registro del juego para enviar.
The newest logs of the game, most recent first. Only the one you choose is sent.	Los registros más recientes del juego, del más nuevo al más antiguo. Solo se envía el que elijas.
Current session	Sesión actual
Last gameplay	Última partida
Gameplay session	Sesión de juego
Launcher only	Solo launcher
Send this log	Enviar este registro
That log could not be read. Choose another one and try again.	No se pudo leer ese registro. Elige otro y vuelve a intentarlo.
Selected log	Registro elegido
Preview	Vista previa
Shows exactly what will be sent, after the privacy filter.	Muestra exactamente lo que se enviará, tras el filtro de privacidad.
Open preview	Abrir vista previa
Close preview	Cerrar vista previa
Send report	Enviar informe
Sends the selected log after the privacy filter is applied.	Envía el registro elegido tras aplicar el filtro de privacidad.
Sending...	Enviando...
Sending your report...	Enviando tu informe...
This takes a few seconds.	Tarda unos segundos.
Report sent successfully	Informe enviado
Report ID:	ID del informe:
Copy report ID	Copiar ID del informe
Report ID copied.	ID del informe copiado.
The report was sent, but it could not be added to My reports on this PC.	El informe se envió, pero no se pudo añadir a Mis informes en este PC.
Too many reports were sent recently	Se enviaron demasiados informes recientemente
Daily report limit reached	Se alcanzó el límite diario de informes
Please try again later	Inténtalo de nuevo más tarde
Cannot reach the online service	No se puede contactar con el servicio en línea
Check your connection and press Send report again; your text is kept.	Comprueba tu conexión y pulsa de nuevo Enviar informe; tu texto se conserva.
The report was not accepted	El informe no fue aceptado
Change the description or choose another log, then send it again.	Cambia la descripción o elige otro registro y vuelve a enviarlo.
The online service cannot take reports yet	El servicio en línea aún no acepta informes
Direct reports need a newer online service. Your text is kept; try again after the service is updated.	Los informes directos necesitan un servicio en línea más reciente. Tu texto se conserva; inténtalo de nuevo cuando el servicio se actualice.
The online service could not take the report	El servicio en línea no pudo recibir el informe
This is not your fault. Try again in a few minutes; your text is kept.	No es culpa tuya. Inténtalo de nuevo en unos minutos; tu texto se conserva.
Description	Descripción
Game image	Imagen del juego
Platform	Plataforma
Operating system	Sistema operativo
Runtime	Entorno de ejecución
Log shortened to its end	Registro recortado a su final
Log after privacy filtering	Registro tras el filtro de privacidad
My reports	Mis informes
No reports sent from this PC	No se enviaron informes desde este PC
Only reports sent from this PC are listed here.	Aquí solo aparecen los informes enviados desde este PC.
Checking...	Comprobando...
Refresh	Actualizar
Could not check for updates. The last known status is shown.	No se pudieron comprobar las actualizaciones. Se muestra el último estado conocido.
The online service cannot update report statuses yet.	El servicio en línea aún no puede actualizar el estado de los informes.
Updated	Actualizado
Hide details	Ocultar detalles
View details	Ver detalles
Report ID	ID del informe
Submitted	Enviado
Status	Estado
Status updated	Estado actualizado
Fixed in version	Corregido en la versión
Message from developer	Mensaje del desarrollador
New reply	Nueva respuesta
A report has a new reply	Un informe tiene una nueva respuesta
The developer replied to one of your reports.	El desarrollador respondió a uno de tus informes.
Loading...	Cargando...
Hide report	Ocultar informe
What was sent	Lo que se envió
Could not load the report. Try again in a moment.	No se pudo cargar el informe. Inténtalo de nuevo en un momento.
Remove from this PC	Quitar de este PC
Removes it from this list only. The report stays with the developer.	Solo lo quita de esta lista. El informe sigue con el desarrollador.
Remove this report from this PC?	¿Quitar este informe de este PC?
Open	Abierto
Investigating	En investigación
Fixed	Corregido
Cannot reproduce	No reproducible
Duplicate	Duplicado
Not a bug	No es un error
Closed	Cerrado
Tournament	Torneo
Tournament invite	Invitación a un torneo
 invited you to a tournament.	 te invitó a un torneo.
Tournament requires an Epic sign-in.	El torneo requiere iniciar sesión en Epic.
Single elimination · First to 2 wins	Eliminación directa · Gana quien llegue a 2
Create 4-player tournament	Crear torneo de 4 jugadores
Create 8-player tournament	Crear torneo de 8 jugadores
Connecting to Epic…	Conectando con Epic…
Leave tournament	Salir del torneo
The lobby must be full to start.	La sala debe estar llena para empezar.
Withdraw before leaving an active tournament.	Retírate antes de salir de un torneo en curso.
Waiting to update the bracket.	Esperando para actualizar el cuadro.
That player is still connected.	Ese jugador sigue conectado.
Tournament lobby closed.	Sala del torneo cerrada.
Start tournament	Iniciar torneo
Invite friends	Invitar amigos
Final	Final
Semifinals	Semifinales
Quarterfinals	Cuartos de final
Conflicting results	Resultados contradictorios
Confrontation interrupted	Enfrentamiento interrumpido
Forfeit	Abandono
Champion	Campeón
Ready for confrontation	Listo para el enfrentamiento
Play confrontation	Jugar enfrentamiento
Open Multiplayer > Tournament to start your confrontation.	Abre Multijugador > Torneo para empezar tu enfrentamiento.
Withdraw	Retirarse
Download size: 	Tamaño de la descarga: 
What's new	Novedades
Updates	Actualizaciones
Automatic updates	Actualizaciones automáticas
Checks for a new version when the launcher opens and downloads it. It is installed only when you restart to update, never during a match.	Busca una nueva versión al abrir el launcher y la descarga. Solo se instala cuando reinicias para actualizar, nunca durante una partida.
Installed version	Versión instalada
Available version	Versión disponible
Update channel	Canal de actualización
Update status	Estado de la actualización
Check for updates	Buscar actualizaciones
Looks for a new version now.	Busca una nueva versión ahora.
Check now	Buscar ahora
Updates are not set up in this build.	Las actualizaciones no están configuradas en esta versión.
You have the latest version.	Tienes la última versión.
Not checked yet.	Aún no comprobado.
Automatic updates are off.	Las actualizaciones automáticas están desactivadas.
This version changes online play: you meet online only players on the same version.	Esta versión cambia el juego en línea: en línea solo te encuentras con jugadores de la misma versión.
 with Title Update #1 (	 con el Title Update #1 (
This port requires your own Super Street Fighter II Turbo HD Remix Xbox Live Arcade game package, installed with Install Game, and its Title Update #1, installed with Install Title Update.	Este port necesita tu propio paquete Xbox Live Arcade de Super Street Fighter II Turbo HD Remix, instalado con Instalar juego, y su Title Update #1, instalado con Instalar Title Update.
HD Remix Enhanced plays with Title Update #1 (	HD Remix Enhanced funciona con el Title Update #1 (
). Click Install Title Update and select its package.	). Haz clic en Instalar Title Update y elige su paquete.
Title Update #1 needed	Falta el Title Update #1
Install Title Update #1 to play · GAME VER 	Instala el Title Update #1 para jugar · GAME VER 
Install the game package and Title Update #1 to play.	Instala el paquete del juego y el Title Update #1 para jugar.
Done.	Hecho.
Nobody found with that name.	No se encontró a nadie con ese nombre.
That is you.	Eres tú.
Create an Online Match room first.	Crea primero una sala de Partida en línea.
That room is no longer open.	Esa sala ya no está abierta.
Not available right now.	No disponible ahora.
Friend requests are managed in the Epic Games launcher.	Las solicitudes de amistad se gestionan en el launcher de Epic Games.
Casual rooms	Salas casuales
Capacity	Capacidad
Private room	Sala privada
Create room	Crear sala
Room	Sala
Enter queue	Entrar en la cola
Leave queue	Salir de la cola
Leave room	Salir de la sala
Rejoin queue after losing	Volver a la cola tras perder
Assign fighters	Asignar luchadores
Watching	Viendo la partida
In queue	En cola
Fighting	Luchando
Waiting for challenger	Esperando un rival
Epic player	Jugador de Epic
Speaking	Hablando
Volume	Volumen
Epic player found.	Jugador de Epic encontrado.
Wait a moment before searching again.	Espera un momento antes de volver a buscar.
Epic player search is unavailable.	La búsqueda de jugadores de Epic no está disponible.
Exact Epic display name	Nombre en pantalla de Epic exacto
Search	Buscar
Epic friendship help	Ayuda sobre amigos de Epic
Manage friendships and pending requests in the Epic Games Mobile App or the Epic Games Launcher on Windows.	Gestiona tus amistades y solicitudes pendientes en la aplicación móvil de Epic Games o en el iniciador de Epic Games en Windows.
Epic could not do that.	Epic no pudo hacerlo.
No friends yet. Add them from the Friends list (F6).	Aún no tienes amigos. Añádelos desde la lista de amigos (F6).
Players	Jugadores
Epic Social Overlay	Overlay social de Epic
Invite	Invitar
Retry	Reintentar
Friends are available with Online play on and an Epic account that shares its friends list.	Los amigos están disponibles con el juego en línea activado y una cuenta de Epic que comparta su lista de amigos.
wants to be your friend	quiere ser tu amigo
request sent	solicitud enviada
No friends yet.	Aún no tienes amigos.
B  Close	B  Cerrar
Opponent	Rival
Send	Enviar
Mute	Silenciar
CPU opponent colors	Colores del rival CPU
Changes the CPU's colors in offline matches.	Cambia los colores de la CPU en las partidas sin conexión.
HD Remix Default	Predeterminado de HD Remix
Classic SFII Colors	Colores clásicos de SFII
Random Colors	Colores aleatorios
Epic account	Cuenta de Epic
Not signed in. The Epic sign-in page opens when you play with Online play on.	Sin sesión iniciada. La página de inicio de sesión de Epic se abre cuando juegas con el juego en línea activado.
Switch account	Cambiar de cuenta
The Epic sign-in page opens the next time you play, to choose another account.	La página de inicio de sesión de Epic se abre la próxima vez que juegues, para elegir otra cuenta.
Choose the account on the Epic sign-in page when you press Play.	Elige la cuenta en la página de inicio de sesión de Epic al pulsar Jugar.
Sign out	Cerrar sesión
Sign out of your Epic account on this PC?	¿Cerrar la sesión de tu cuenta de Epic en este PC?
Signed out. The next online start asks for an Epic account.	Sesión cerrada. El próximo inicio en línea pedirá una cuenta de Epic.
Could not save the sign-out. Check that the user data folder can be written.	No se pudo guardar el cierre de sesión. Comprueba que la carpeta de datos de usuario admite escritura.
Connection profile	Perfil de conexión
Used when you create the match; the other player gets the same. Competitive: delay 1, rollback 8. Balanced: delay 2, rollback 8. High Latency: delay 3, rollback 12, for distant players.	Se usa al crear la partida; el otro jugador recibe el mismo. Competitive: delay 1, rollback 8. Balanced: delay 2, rollback 8. High Latency: delay 3, rollback 12, para jugadores lejanos.
Competitive	Competitive
Balanced	Balanced
High Latency	High Latency
Input delay (this PC)	Retardo de entrada (este PC)
Competitive only. 0 answers sooner and corrects more often; the profile's own value is 1.	Solo Competitive. 0 responde antes y corrige más a menudo; el valor del perfil es 1.
Profile (1)	Perfil (1)
Connection route	Ruta de conexión
Auto connects directly when both networks allow it and through Epic's relay otherwise. Direct and Relay force one of them; both players should choose the same.	Auto conecta directamente cuando ambas redes lo permiten y, si no, mediante el relay de Epic. Direct y Relay fuerzan uno de ellos; ambos jugadores deberían elegir el mismo.
Auto	Auto
Direct	Direct
Voice chat	Chat de voz
Lets lobbies offer voice. In a lobby, F9 turns your voice on and picks the microphone, output and volume; hold F8 to talk.	Permite que las salas ofrezcan voz. En una sala, F9 activa tu voz y elige micrófono, salida y volumen; mantén F8 para hablar.
Friends and invites	Amigos e invitaciones
In game: Shift+F3 opens the Epic overlay, F6 the friends list and invites, F7 the lobby chat and F9 voice.	En juego: Mayús+F3 abre el overlay de Epic, F6 la lista de amigos e invitaciones, F7 el chat de la sala y F9 la voz.
In game: F6 opens the friends list and invites, F7 the lobby chat and F9 voice.	En juego: F6 abre la lista de amigos e invitaciones, F7 el chat de la sala y F9 la voz.
Online play signs in with your Epic Games account and remembers it. Only your Epic display name is shown to other players.	El juego en línea inicia sesión con tu cuenta de Epic Games y la recuerda. A los demás jugadores solo se les muestra tu nombre de Epic.
Repair available	Reparación disponible
 will be installed again.	 se volverá a instalar.
REPAIR NOW	REPARAR AHORA
Check installation	Comprobar instalación
Compares the port's files with the list its package installed.	Compara los archivos del port con la lista que instaló su paquete.
Check files	Comprobar archivos
Installation	Instalación
Repair installation	Reparar instalación
Downloads this version again and replaces the port's files. Saves, settings, the Epic sign-in and the game files are kept.	Vuelve a descargar esta versión y reemplaza los archivos del port. Se conservan las partidas guardadas, los ajustes, la sesión de Epic y los archivos del juego.
Repair	Reparar
This copy has no file list to check (a development build or an AppImage).	Esta copia no tiene lista de archivos que comprobar (versión de desarrollo o AppImage).
The file list could not be read.	No se pudo leer la lista de archivos.
 files checked: all intact.	 archivos comprobados: todos intactos.
 of 	 de 
 files missing or damaged: 	 archivos faltan o están dañados: 
RecompLauncher installs the updates of this copy.	RecompLauncher instala las actualizaciones de esta copia.
Credits	Créditos
Special Thanks	Agradecimientos especiales
Thank you for the original native recompilation that laid the foundation for this project.	Gracias por la recompilación nativa original que sentó las bases de este proyecto.
Thank you for GGPO-Next and its contribution to rollback netcode and cross-platform online play.	Gracias por GGPO-Next y por su contribución al código de red con rollback y al juego en línea multiplataforma.
HD Remix Enhanced	HD Remix Enhanced
BTr-RJ	BTr-RJ
Saulob	Saulob
Rollback netcode	Netcode con rollback
GGPO-Next 1.1.0 by irregularthanis	GGPO-Next 1.1.0 de irregularthanis
Original GGPO	GGPO original
Tony Cannon, GroundStorm Studios	Tony Cannon, GroundStorm Studios
Recompiler and runtime	Recompilador y runtime
ReXGlue SDK	ReXGlue SDK
Launcher interface	Interfaz del launcher
TRG Launcher by TekRantGaming	TRG Launcher de TekRantGaming
Online services	Servicios en línea
Epic Online Services	Epic Online Services
Install manifest	Manifiesto de instalación
RecompLauncher SDK	RecompLauncher SDK
Release and online patterns	Modelos de versión y en línea
RedBaron_Recomp by BTr-RJ	RedBaron_Recomp de BTr-RJ
Super Street Fighter II Turbo HD Remix © Capcom	Super Street Fighter II Turbo HD Remix © Capcom
An unofficial fan project, not affiliated with or endorsed by Capcom or Epic Games. Street Fighter is a trademark of Capcom; Epic Online Services is a trademark of Epic Games, Inc. The licenses of the included libraries are in the licenses folder.	Un proyecto de fans no oficial, no afiliado ni respaldado por Capcom o Epic Games. Street Fighter es una marca de Capcom; Epic Online Services es una marca de Epic Games, Inc. Las licencias de las bibliotecas incluidas están en la carpeta licenses.
github.com/irregularthanis/ggpo-next	github.com/irregularthanis/ggpo-next
github.com/BTr-RJ/HDRemixEnhanced	github.com/BTr-RJ/HDRemixEnhanced
Original code (GPL-2.0)	Código original (GPL-2.0)
HD Remix Enhanced runs Super Street Fighter II Turbo HD Remix for Xbox Live Arcade natively on PC, with rollback online play. No game code or assets are included: the game runs from your own game files.	HD Remix Enhanced ejecuta Super Street Fighter II Turbo HD Remix para Xbox Live Arcade de forma nativa en PC, con juego en línea con rollback. No se incluye código ni contenido del juego: el juego funciona con tus propios archivos.
Language	Idioma
Game Language	Idioma del juego
Launcher Language	Idioma del launcher
The language of the game and of the online overlays while you play. Applied when the game starts.	El idioma del juego y de los overlays en línea mientras juegas. Se aplica al iniciar el juego.
The language of the launcher, the installer and the updater. Applied at once.	El idioma del launcher, del instalador y del actualizador. Se aplica al instante.
Turn on Ranked and Online Match, and the in-game ping readout.	Activa las partidas clasificatorias y la Partida en línea, y el indicador de ping en el juego.
Start playing.	Inicia el juego.
Install, verify or repair your game files.	Instala, verifica o repara los archivos del juego.
The game files are not ready: see Installation.	Los archivos del juego no están listos. Consulta Instalación.
Original Game Package	Paquete original del juego
Required for a new installation.	Obligatorio en una instalación nueva.
Title Update	Actualización del juego
Supply your own copy of Title Update #1 (0.0.2.3) if it is missing or damaged.	Proporciona tu copia de la actualización n.º 1 (0.0.2.3) si falta o está dañada.
Title Update #1 is required to play offline and online.	La actualización n.º 1 es obligatoria para jugar sin conexión y en línea.
Install or repair	Instalar o reparar
Validate installation	Validar instalación
Choose file	Elegir archivo
Change file	Cambiar archivo
Clear selection	Borrar selección
Game files verified	Archivos del juego verificados
Select your Original Game Package to install or repair the game files.	Selecciona el paquete original para instalar o reparar el juego.
Title Update #1 required	Actualización n.º 1 obligatoria
Select your Title Update #1 package (0.0.2.3).	Selecciona tu paquete de la actualización n.º 1 (0.0.2.3).
Compiling update locally	Compilando la actualización localmente
ONLINE	EN LÍNEA
GRAPHICS	GRÁFICOS
CONTROLS	CONTROLES
AUDIO & VOICE	AUDIO Y VOZ
ENHANCED	MEJORAS
INSTALLATION	INSTALACIÓN
UPDATES	ACTUALIZACIONES
ABOUT	ACERCA DE
Audio & Voice	Audio y voz
Enhanced	Mejoras
LB/RB  Sections     Up/Down  Focus     A  Select     Esc  Back	LB/RB  Secciones     Up/Down  Foco     A  Elegir     Esc  Atrás
Not connected	Sin conexión
Open installation	Abrir instalación
Set up game	Configurar juego
Update settings	Ajustes de actualización
Installation mode and storage	Instalación y almacenamiento
Back to installation	Volver a la instalación
Portable installation	Instalación portátil
Standard installation	Instalación estándar
Open installation folder	Abrir carpeta de instalación
Requires MSVC x64, Windows SDK 26100, LLVM 20, CMake and Ninja.	Requiere MSVC x64, Windows SDK 26100, LLVM 20, CMake y Ninja.
Open HDRemixEnhanced.exe from the ZIP to change installation mode.	Abre HDRemixEnhanced.exe del ZIP extraído para cambiar de modo.
Choose portable folder	Elegir carpeta portátil
Available space	Espacio disponible
Destination already exists. No files were replaced.	El destino ya existe. No se cambió ningún archivo.
This folder is not writable.	Sin permiso de escritura.
Copy installed game, saves and settings	Copiar juego, partidas y ajustes
The original installation stays in place.	Se conserva la instalación original.
Copy and restart	Copiar y reiniciar
Create and restart	Crear y reiniciar
Verifying files	Verificando archivos
Storage	Almacenamiento
Measuring files...	Calculando tamaños...
Game and runtime	Juego y ejecutables
Build tools	Herramientas de compilación
Temporary update files	Temporales de actualización
Reusable caches	Cachés reutilizables
Installation and session logs	Registros de instalación y sesión
Recoverable	Espacio recuperable
Only installation logs over 30 days old are removed. Reusable caches stay.	Solo borra registros de instalación de más de 30 días. Conserva las cachés.
Clean old logs	Borrar registros antiguos
Not enough free disk space.	Espacio insuficiente.
Choose a different folder.	Elige otra carpeta.
Copy failed. Check permissions, free space and path length.	Error de copia. Comprueba permisos, espacio y ruta.
File verification failed.	Error al verificar el archivo.
Copy cancelled.	Copia cancelada.
Cannot copy links or inaccessible files.	No se pueden copiar enlaces ni archivos inaccesibles.
No installed runtime to copy.	No hay instalación para copiar.
Installation status	Estado de la instalación
Checks the installed game files and reuses verified files.	Comprueba los archivos instalados y conserva los que pasan la verificación.
No file selected	Ningún archivo seleccionado
Soundtrack changes apply the next time you start the game.	Los cambios de la banda sonora se aplicarán al volver a iniciar el juego.
Create pack	Crear paquete
Create and select	Crear y seleccionar
Edit pack	Editar paquete
Close editor	Cerrar editor
Pack name	Nombre del paquete
Rename pack	Renombrar paquete
Delete pack	Eliminar paquete
Delete this pack and its audio?	¿Eliminar este paquete y sus audios?
Export ZIP	Exportar ZIP
Open exports folder	Abrir carpeta de exportaciones
ZIP saved in custom_music/exports.	ZIP guardado en custom_music/exports.
Replace track	Cambiar pista
Restore original track	Restaurar pista original
Track volume	Volumen de pista
Loop start (ms)	Inicio del bucle (ms)
Loop end (ms)	Fin del bucle (ms)
Set both to zero to loop the whole file.	Pon ambos a cero para repetir todo el archivo.
Invalid loop	Bucle no válido
Stop preview	Detener muestra
Save track	Guardar pista
Track saved.	Pista guardada.
Pack saved.	Paquete guardado.
Pack removed.	Paquete eliminado.
Saved	Guardado
Custom	Personalizada
track	pista
Character select	Selección de personajes
Fight intro	Inicio del combate
Results	Resultados
Title / menus / lobby	Título / menús / sala
Training	Entrenamiento
Build files	Archivos de compilación
Installation data	Datos de instalación
Generated code	Código generado
Intermediate files	Archivos intermedios
Refresh storage	Actualizar medición
Include build tools	Incluir herramientas de compilación
Repair or updates may download the tools again.	Las reparaciones o actualizaciones pueden volver a descargar las herramientas.
The next build will regenerate these files. Your game and saves stay installed.	La próxima compilación recreará estos archivos. Se conservan el juego y las partidas.
Shared files are excluded from the estimate.	Se excluyen los archivos compartidos de la estimación.
Confirm cleanup	Confirmar limpieza
Clean build files	Limpiar archivos de compilación
Cleanup complete.	Limpieza completada.
Some files are in use. Close the game and try again.	Hay archivos en uso. Cierra el juego e inténtalo de nuevo.
Working...	Procesando...
Ready	Listo
Unavailable	No disponible
Invalid file	Archivo no válido
Missing	Falta
Open character folder	Abrir carpeta de personajes
Import character files	Importar archivos de personajes
Enable Evil Ryu	Activar a Evil Ryu
Enable Violent Ken	Activar a Violent Ken
When available	Cuando esté disponible
Use a local v0.4.0 ZIP	Usar ZIP local de la v0.4.0
Character repair failed. Reinstall the official package. See About > Diagnostics.	No se pudieron reparar los personajes. Reinstala el paquete oficial. Consulta Acerca de > Diagnóstico.
Check character files	Verificar archivos de personajes
Copy your required character files here. Enabling the option alone does not install them.	Copia aquí los archivos necesarios de los personajes. Activar la opción no los instala.
Online play requires compatible files on both sides.	Para jugar en línea, ambos jugadores necesitan archivos compatibles.
Off discards normal session logs. Crash, setup and update reports may remain.	Al desactivar se descartan los registros normales. Pueden conservarse informes de fallos, instalación y actualización.
The last launch did not finish. Try Play or repair the installation.	El último inicio no se completó. Intenta jugar o repara la instalación.
Open Marquee once with --ssf2t_show_launcher=true.	Abre Marquee una vez con --ssf2t_show_launcher=true.
bgm_03 (low health)	bgm_03 (poca salud)
bgm_05 (low health)	bgm_05 (poca salud)
bgm_07 (low health)	bgm_07 (poca salud)
bgm_13 (low health)	bgm_13 (poca salud)
Classic Arcade player color	Color del jugador en Classic Arcade
Use the classic color for your fighter in Classic Arcade.	Usa el color clásico de tu luchador en Classic Arcade.
File logging	Registro en archivo
Essential	Esencial
Detailed	Detallado
Applies on next launch.	Se aplica al reiniciar.
Off writes no project logs. The system may keep its own reports.	Desactivado impide guardar registros del proyecto. El sistema puede conservar sus propios informes.
Essential keeps failures and setup reports. Detailed also keeps session logs.	Esencial conserva informes de fallos e instalación. Detallado también guarda registros de sesiones.
Custom Soundtrack	Banda sonora personalizada
Custom Music	Música personalizada
Soundtrack Pack	Paquete de música
Original Soundtrack	Banda sonora original
Import Soundtrack Pack	Importar paquete de música
Open Soundtrack Packs Folder	Abrir carpeta de paquetes
Refresh Soundtrack Packs	Actualizar paquetes
Invalid soundtrack pack	Paquete de música no válido
Replace soundtrack pack?	¿Reemplazar el paquete?
Music volume	Volumen de música
tracks	pistas
Game audio	Audio del juego
Adjust music and sound effects in the game's options.	Ajusta la música y los efectos en las opciones del juego.
Choose the microphone and speakers in the voice panel during an online session.	Elige el micrófono y los altavoces en el panel de voz durante una sesión en línea.
Version status	Estado de la versión
View release	Ver versión
Repair and recovery	Reparación y recuperación
Akuma, Evil Ryu and Violent Ken are in an Online Match only when both players have them on. Turn them on in Enhanced.	Akuma, Evil Ryu y Violent Ken están disponibles en línea si ambos jugadores los activan en Mejoras.
Mute game audio	Silenciar audio del juego
Silence the game without changing voice chat.	Silencia el juego sin modificar el chat de voz.
Save States	Estados guardados
Quick Save	Guardado rápido
Quick Load	Carga rápida
Slot %d	Ranura %d
Empty	Vacío
Invalid state	Estado no válido
Load	Cargar
Cancel loading	Cancelar carga
Stage %d - Campaign %d - Difficulty %d	Escenario %d - Campaña %d - Dificultad %d
Arcade only.	Solo Arcade.
Loading state...	Cargando estado...
Could not initialize the saved fight resources.	No se pudieron inicializar los recursos del combate guardado.
Could not restore the saved fight state.	No se pudo restaurar el estado del combate guardado.
Offline Arcade: F4 opens slots. Back + Start opens slots with a controller.	Arcade sin conexión: F4 abre las ranuras. Con mando, usa Back + Start.
Open the save-state slots.	Abre las ranuras de estados guardados.
Saves to the Quick Save slot.	Guarda en la ranura de guardado rápido.
Loads the Quick Save slot. Disabled online.	Carga la ranura rápida. Desactivado en línea.
Save States are available in Arcade.	Los estados guardados están disponibles en Arcade.
Arcade campaign recording started.	Registro de la campaña Arcade iniciado.
Saving state...	Guardando estado...
State saved.	Estado guardado.
Reading state...	Leyendo estado...
Preparing Arcade...	Preparando Arcade...
Restoring Arcade...	Restaurando Arcade...
State loaded.	Estado cargado.
Loading cancelled.	Carga cancelada.
Save States are disabled during online sessions.	Los estados guardados están desactivados durante las sesiones en línea.
A save-state operation is already in progress.	Ya hay una operación de estado guardado en curso.
Start an Arcade campaign before saving.	Inicia una campaña Arcade antes de guardar.
The restored state did not match. Loading was stopped.	El estado restaurado no coincide. Se ha detenido la carga.
This state is incompatible with the current game, architecture or gameplay settings.	Este estado no es compatible con el juego, la arquitectura o los ajustes actuales.
Gameplay settings changed. Start a new campaign before saving.	Los ajustes del juego han cambiado. Inicia una campaña nueva antes de guardar.
Could not initialize a repeatable Arcade campaign.	No se pudo preparar la campaña Arcade para su restauración.
Save-state integrity check failed	Falló la verificación de integridad del estado
Save-state slot is empty or unreadable	La ranura está vacía o no se puede leer
Choose different keys for Save States, Quick Save and Quick Load.	Elige teclas distintas para los estados, el guardado rápido y la carga rápida.

Reach the main menu before loading a state.	Accede al menú principal antes de cargar un estado.
)ESES";

}  // namespace ssf2t::localization
