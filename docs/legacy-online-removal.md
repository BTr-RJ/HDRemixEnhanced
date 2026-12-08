# Removing the original online system

Status: done, except the items under [Left on purpose](#left-on-purpose). HD Remix Enhanced has one online stack: EOS for
identity, lobbies, matchmaking, ping and Ranked, GGPO-Next for the fight ([online.md](online.md)).

## What the original system was

A Cloudflare Worker (`server/ssf2t-lobby`, JavaScript) reached through a WebSocket client. Through it the game did
sign-in with a private token, friends and invites, public lobbies, matchmaking assignment, STUN/UPnP endpoint discovery,
a relay, secret-character sync, fight telemetry and bug reports.

The EOS path never replaced `OnlineService`: it plugged into it with its own channel (`EosMenuChannel`, url `"eos-menu"`),
so the state machine, the `PlayerMatchAd` protocol and the menu hooks stayed. What went is everything that existed only for
the WebSocket service.

## What was removed, by step

1. No default server and no `SSF2T_LOBBY`; an empty url never opens a channel (no silent fallback).
2. Secret characters negotiate over the EOS lobby (member attribute `secret`; `tools/ping-test/secret-bridge.py`). The
   launcher's friends, invites, Lobby, Connection test and Bug Report pages, the log scrubber, the friend code field and
   the clipboard code that served them, the identity token and the online name, Lobby and connection-test settings.
3. `OnlineService` reduced to what the EOS menu needs. Removed: the WebSocket client (`websocket*`, `lobby_link`), STUN,
   UPnP, the Connection test, rendezvous and punching, the establishment budget, identity and the single-instance lock,
   friend and secret views, incidents, the service relay and fight-telemetry reporting, `SSF2T_STUN`, `SSF2T_UPNP`, and the
   protocol messages for friends, invites, the Lobby, incidents, telemetry and transports. The service tests were
   rewritten (`tests/online_service_tests.cpp`, 17 cases over a scripted channel) and the suites of removed modules deleted.
4. `server/ssf2t-lobby`, `tests/tls_front.mjs`, the old instance scripts and the Worker/Node/TLS steps of `tools/test.*`
   deleted; `docs/online.md` rewritten.

## Left on purpose

- `src/netplay/**` (GGPO-Next integration, determinism, `OnlineGameSocket` with its relay frame and the UDP transport)
  is the fight, not the service, and was not touched. `NetplayAssignment::relay` stays for it and is always false.
- `src/online/fight_telemetry.*`, `src/netplay/fight_snapshot.h` and their feed in `src/netplay_hook.cpp` are a local
  observer of the fight that nothing sends anywhere (`OnlineService::ReportFight` drops the report). Removing it means
  editing the netplay hook, so it waits for a round that is allowed to touch it.
- `tests/wire-vectors.txt` keeps the netplay, relay-frame and hash vectors both platforms must reproduce.

Kept for sure: the three connection profiles, the ping display, credits and licences.
