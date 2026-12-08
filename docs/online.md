# Online play

Play Super Street Fighter II Turbo HD Remix against other players over the internet. There is one online stack:
**Epic Online Services (EOS) for identity, lobbies, matchmaking, ping and Ranked, and GGPO-Next for the fight**. The fight
runs directly between the two PCs over UDP with rollback netplay; nothing in it passes through a server. There is no
server of ours and no other online system: the old lobby service, its WebSocket client, friend codes and relay are gone.

A match starts from the game itself: **Multiplayer > Ranked Match** or **Multiplayer > Online Match**. Ranked, its
leaderboard and how a match is scored are described in [ranked.md](ranked.md). The Multiplayer menu lists Local Match,
Ranked Match, Online Match and Tournament Match on TU023 with a compatible EOS bridge. [Tournament plan](tournament-plan.md).

## Playing

1. Launcher > **Online** > **Online play** On. That is the only switch: with it Off nothing connects (no sign-in, no
   lobby, no netplay). The page also shows the signed-in **Epic account** (name and a shortened account ID) with
   **Switch account** and **Sign out**, the **Connection profile**, this PC's **Input delay**, the **Connection route**,
   **Voice chat** and **Ping display**.
2. Both players press **Play**. No script, JSON file or tool is needed: the game starts the EOS service itself (see
   "Online session" below). The first time, Epic's sign-in page opens; the sign-in is remembered afterwards. Nothing
   else about you is shared.
3. In the game, **Ranked Match** and **Online Match** each list **Find Match** (joins the best room by itself),
   **Custom Match** (the list) and **Create Match** (a room for one opponent, always two players). Online Match ignores
   ratings; Ranked rooms are ordered by rating distance first and ping second ([ranked.md](ranked.md)).
4. The controller (or keyboard) that chose the match owns it until it ends: it plays the local fighter whichever side it
   is on, through every screen of the match. The match ends only when a player leaves the lobby or the connection drops,
   and the game then shows `PLAYER LEFT` or `NETWORK ERROR` once. A new match can be made without restarting; each match
   and each fight starts from a clean rollback session.

Both players must run the same game image (the original game or Title Update 1) and the same netplay build; a room of
another image is never listed. Create Match has no Number of Players setting.

With Online play Off the original `CONNECTION REQUIRED` message stays. With it On but no Epic sign-in, the menus show
`ONLINE UNAVAILABLE`.

**Ping display** shows the round trip to the other player in the corner, under the frame counter when both are on;
**F3** shows or hides it. The value is measured on the gameplay connection from the sequence numbers the peer
acknowledges (lowest of the last two seconds). `Ping: --` means no peer is connected or nothing has been measured yet. No
extra packets are sent.

## Online session

With Online play on, **Play** starts a fresh game instance that skips the launcher; on Windows it starts through Epic's
`EOSBootstrapper.exe` next to the game, which the Epic overlay needs. Before any graphics, the game
(`src/online/online_session.cpp`) resolves the EOS configuration, picks four free loopback ports, creates
`<user data>/online/sessions/<time>/` (the last five are kept) and starts the EOS bridge: inside the game on Windows
(`eos/ssf2t-eos-bridge.dll`), as a child process elsewhere (`eos-p2p-bridge.exe`, `ssf2t_eos_bridge`). Closing the game
stops it. A tool that prepares its own session (`SSF2T_EOS_MENU_CONTROL` already set) is left alone.

- **Epic account**: the player's own account, never the Dev Auth Tool: the stored sign-in first, Epic's sign-in page
  otherwise. Scopes are friends, presence and country; friends management stays optional and never blocks the sign-in.
  The bridge writes the account's display name and ID to `<user data>/online/account/account.txt` for the launcher.
  **Sign out** (and **Switch account**) leave a `sign-out` file there: the next start forgets the stored sign-in and
  opens the sign-in page.
- **Connection profile** (the host's choice, sent to the other player): Competitive (delay 1, rollback 8, default),
  Balanced (delay 2, rollback 8), High Latency (delay 3, rollback 12). **Input delay** changes this PC only, with
  Competitive: Profile (1), 0, 1 or 2.
- **Connection route**: Auto (direct when both networks allow it, relay otherwise), Direct or Relay. Both players should
  choose the same forced route.
- **Voice chat** Off: lobbies offer no voice room. On: in a lobby, F9 turns your voice on and picks devices and volume;
  hold F8 to talk.
- **Social**: Windows has the Epic overlay (Shift+F3); on every platform F6 opens friends and invites, F7 the lobby chat.

### EOS configuration and channels

Each build talks to one EOS environment, `SSF2T_EOS_CHANNEL` = `dev`, `beta` or `live`, and carries that environment's
client configuration (ProductId, SandboxId, DeploymentId, ClientId, ClientSecret) from the file named by
`SSF2T_EOS_CONFIG_DEV`, `SSF2T_EOS_CONFIG_BETA` or `SSF2T_EOS_CONFIG_LIVE`. Only the chosen channel's file is read, and the
files stay outside the repository. Only client credentials of a least-privilege client policy belong there: they ship
inside every copy of the game. Never a server, admin or Developer Portal credential. Lobby buckets carry the channel, so
Dev, Beta and Live players never meet.

Dev builds also accept an external file for development and tests: the path in `SSF2T_EOS_CONFIG`, else
`<user data>/eos-config.json`. Beta and Live builds use only their built-in configuration. A build without one shows
why on the Online page and plays offline.

## While Online play is on

**Infinite Time is disabled.** It changes the simulation both players run. Turning Online play on switches it Off with a
status message; the Gameplay page shows "Infinite Time is disabled while Online play is enabled."; F10 shows the same
line; the saved value is ignored at runtime. Visual settings (aspect ratio, resolution, render scale, anti-aliasing,
graphics adapter, frame counter, title text, fight area fill) and input settings stay available.

Netplay Test (Off / Host / Join, Peer Address) and the Netplay Determinism Test are developer controls: they only
show, and only take effect, with the environment variable `SSF2T_DEVELOPER=1`. Values saved in an earlier developer
session are ignored without it.

## Architecture

```
game (recompiled guest, menu hooks)
  └─ OnlineService (src/online/online_service.*)        state machine for the Online Match / Ranked flow
       └─ EosMenuChannel (src/online_runtime.cpp)       the one channel, "eos-menu": JSON requests and events as files
            └─ EOS bridge (tools/eos-p2p-bridge.cpp)    Epic login, lobbies, ping probes, P2P, stats, leaderboard
  └─ GGPO-Next rollback netplay (src/netplay/**)        the fight, over the bridge's local UDP port
```

- `OnlineService` keeps the protocol the game's menu hooks were written against (`pm.host`, `pm.search`, `pm.join`,
  `match.created`, `match.peer`, `match.secret`, ...; see `src/online/protocol.*`). The bridge answers it from EOS lobbies.
  Without the bridge (`SSF2T_EOS_MENU_CONTROL` not set) the service has no address and never opens a channel: there is no
  default server and no fallback.
- The hello the game sends carries only the build, the version, the platform and the secret characters it has turned on;
  nothing that names the player leaves the game. The player's identity is the Epic account the bridge signed in.
- `src/online_menu*.cpp`, `src/player_match*.cpp`, `src/online/ranked.h`, `src/online/eos_ranked.h`: the menu screens and
  the rating rules ([ranked.md](ranked.md)). `src/netplay/**`: rollback, determinism and the UDP transport.
- The fight's UDP datagrams go to the bridge's loopback port, which the bridge carries over EOS P2P to the opponent.

## Secret characters

How the two Ultra fighters work inside the game is described in [ultra-fighters.md](ultra-fighters.md). Akuma, Evil Ryu
and Violent Ken each appear in a match only when both players have them on and both builds understand them.

- The hello (and `secret.update` when an option changes while signed in) carries
  `secret: {supports: {akuma, evil_ryu, violent_ken}, enabled: {...}}`: `supports` is what the build understands,
  `enabled` is Enable Akuma / Enable Evil Ryu and Violent Ken (for those two, their required packages being valid here).
  Anything missing or not exactly `true` is false.
- The bridge publishes the same two sets as the member attribute `secret` (`<supports>/<enabled>` bit sets) of the EOS
  lobby, reads the opponent's, and tells the game with `match.secret` (`peer` and `effective`, the intersection). A change
  on either side reaches the other without a new lobby. The game checks that answer against its own options and can only
  shrink it. A bridge that does not say `secret_characters` in its hello answer never gets a secret character.
- A peer that is lost, a match that ends or is left, and a new match each recompute the result; nothing carries over.
- The result is locked when an online Character Select starts (where the rollback begins) and stays fixed until the fight
  is left, so changing an option mid-match applies from the next Character Select. The locked set is added to the frame-0
  setup words only when something is on, so two clients that disagree on it refuse the fight instead of drifting.
- Character Select online uses the locked set instead of the local option for the hidden Akuma path, the Akuma portrait
  overlay and the Evil Ryu cell. Local, Arcade and Training keep following the local options.
- The selection itself is never sent: both consoles replay the same inputs. The Ultra cells and the Evil Ryu and Violent
  Ken move trackers are saved with every rollback snapshot. When the fighters are known, each console checks them against
  the locked set; an Akuma or Evil Ryu the match did not negotiate logs `online fighter reject ...` and leaves the match
  on both consoles.
- Logs: `online secret-cap local|peer|effective ...`, `online secret-cap locked ...`, `online fighter ...`.
- `tools/ping-test/secret-bridge.py --role host|guest` runs one side of the two-PC check (needs two Epic accounts).

## What is not covered

- Friends, friend codes, invitations, the public Lobby, the Connection test, bug reports and fight telemetry belonged to
  the old service and do not exist. The fight observer in `src/online/fight_telemetry.*` is a local reader that nothing
  sends anywhere; it is a candidate for removal with the netplay hook that feeds it.
- Tournament Match has its own invite-only bracket. Weekly boards need periods Epic does not repeat.
- The four achievements that need online ranked matches depend on the EOS Ranked flow ([ranked.md](ranked.md)).
- A match is direct EOS P2P; there is no relay of ours. Two peers Epic cannot connect do not play.

## Testing

`tools/test.ps1` and `tools/test.sh` run every headless suite (`online_service`, `online_protocol`, `wire_parity`,
`online_setting`, the netplay suites). The two-PC checks use the scripts in `tools/ping-test/` (`teste-ping.py`,
`ping-live.py`, `secret-bridge.py`, `linux-remoto.ps1`) with the Epic Dev Auth Tool.

## Ping das salas (EOS)

**Online Match** tem **Find Match** (entra sozinho na sala de menor ping), **Custom Match** (lista) e **Create
Match**. Na lista, `Est 35` é a estimativa em milissegundos: a ponte sonda cada anfitrião por relay da EOS, sem mostrar endereços, por
até 2,5 s, e guarda o valor por 15 s; `--` é sem medição válida (anfitrião sem resposta ou versão antiga). A
lista vem do menor para o maior, sem medição por último, até 8 salas. Na sala, os dois veem `Ping: 32 ms`, medido
na conexão da partida por pacotes próprios da ponte (canal separado do GGPO, parados durante a luta). Para o
Ranked: `PlayerMatchAd::ping_ms` leva o ping de cada sala (-1 sem medição), a juntar ao ELO.
