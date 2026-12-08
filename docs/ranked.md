# Ranked on Epic Online Services

Rating, wins, losses and a world leaderboard live in Epic's services: Stats and Leaderboards of our own EOS product. There
is no server of ours, no database, no privileged credential in any client, and Windows and Linux share one pool.

**Integrity is by honour.** Epic stores the score, it does not judge it, and a client can only write its own stats. The
rules below protect against honest mistakes (duplicates, disagreements, desyncs, crashes, lost sends), not against a player
who edits the client or calls the EOS API by hand. See [Limits](#limits) and [Trusted arbiter](#trusted-arbiter-later).

## Portal configuration (once, in the Developer Portal of our product)

| Stat | Aggregation | Meaning |
| --- | --- | --- |
| `SSF2T_ELO` | Latest | rating, starts at 1000 when the player has no value |
| `SSF2T_WINS` | Sum | wins |
| `SSF2T_LOSSES` | Sum | losses |
| `SSF2T_MATCHES` | Sum | scored matches (wins + losses + draws) |

- Leaderboard `SSF2T_RANKED`: stat `SSF2T_ELO`, aggregation Latest, descending.
- Client policy of the player client: **Stats ingest** and **Stats query**, **Leaderboards query**. Nothing else is needed
  and no `ClientSecret` of a privileged client is ever shipped; the player client has no secret.
- Names are constants in `src/online/ranked.h`. The development names of the old prototype (`SSF2T_DEV_*`) are not used.

## Where things are

| Part | Where |
| --- | --- |
| rating maths, match id, verdict, ledger, read-back rules | `src/online/ranked.h` (pure, tested by `ssf2t_online_ranked_tests`) |
| Epic calls, P2P exchange, lobby search | `tools/eos-p2p-bridge.cpp` (with `src/online/eos_ranked.h`) |
| fight result from the game (`ranked-fight`) | `src/netplay_hook.cpp` -> mailbox -> bridge |
| two-PC automatic test | `python tools/ping-test/teste-ping.py ranked` |

Switches (bridge environment, never credentials): `SSF2T_EOS_RANKED=1` turns Ranked on, `SSF2T_EOS_RANKED_UI=1` lets the
game's menu choose Ranked or Casual per lobby (`match-mode`), `SSF2T_EOS_RANKED_LEDGER=<file>` is the ledger path. The
launcher must point it at a folder that survives restarts; the default is the bridge's own folder. `tools/online.py` sets
all three for the product (the ledger lives in the player's profile folder).

## Menus (the original TU023 screens)

Ranked and Leaderboards are the game's own screens, fed only by our EOS infrastructure (`src/online_menu*.cpp`):

| screen | what changed |
| --- | --- |
| Multiplayer | Local Match, **Ranked Match**, Online Match; Tournament is a separate mode with a compatible EOS bridge on TU023 |
| Ranked Match | the game's own Find Match / Custom Match / Create Match; the multiplayer flow enters the online zone as **2** (Online Match stays **1**), so the zone hook sends `match-mode ranked` or `casual` to the bridge. Ranked help texts are reworded (Epic, rating) |
| Leaderboard Select (Main Menu and Pause Menu) | six boards reduced to one, named Ranked Match: the ladder every ranked fight feeds. Weekly boards need periods Epic does not repeat. Tournament results stay outside the ladder |
| Leaderboard | the game's own table: Rank, Gamertag (Epic display name), Rating (ELO), Wins, Losses; the *Overall* and *My Score* (around me) filters work; Friends has no data |

The screen reads the same Xbox stats calls the original used (`XamUserCreateStatsEnumerator` by rank / by XUID, and
`XUserReadStats`); the hooks answer from the bridge through the `leaderboard-ask-N` / `leaderboard-data-N` mailbox (`top first
count`, `around count`, `self`; the reply is `N:total|rank elo wins losses me name|...`). Without the Epic sign-in the game's
own call runs and fails as it always did. A ranked session's arbitration lists both players as registrants (the game drops anyone missing from that list, and an empty one ended the match when the host started it) and its stats-write call only completes: the result goes
through the bridge (`ranked-fight`).

**Ranked vs Player Match.** Both use the game's lobby and fight code; the zone value decides. Ranked lobbies carry the host's
rating; the bridge orders rooms by rating distance (steps of 150) then ping and puts that step in each room's advertisement
(`tier`), which the game's room list sorts by first, then by ping, so the game's ping-only ordering no longer cancels skill.
Player Match ignores ratings and is ordered by ping alone. A casual lobby never scores.

## How a match goes

1. **Lobby.** Ranked lobbies carry the same filters as Casual plus mode `ranked` and the host's rating as a number. The
   search asks Epic for the lobbies closest in rating; the bridge then orders them by rating distance in steps of 150 and,
   inside a step, by measured ping.
2. **Match id.** `MatchId(lobby, puidA, puidB)` is the same on both sides (the PUIDs are sorted), 16 hex digits.
3. **Baseline.** Before the fight each side reads its own four stats and the opponent's, outside the fight. At the first
   GGPO datagram each side sends `H id elo wins losses matches` over the match connection (reliable channel 250). The
   fight counts only if the record the opponent declares is the one Epic shows for it.
4. **Verdict.** The game reports its own fight: `1`/`2` the winner, `3` a draw, `4` a checksum mismatch, `0` no result (left,
   dropped). Each side sends `R id code baseline-ok` (or `F id` when it leaves) and applies `ranked::Decide`:
   - casual lobby, record mismatch, any desync, results that disagree, no confirmation: **void**, nobody is scored;
   - both agree: scored, winner +, loser -, same integer Elo on both (table, no floating point, `K` 40/28/20);
   - the other side left after the fight had run at least 20 s and said so (`F`): win by forfeit;
   - this side left a fight that had run at least 20 s: loss, recorded by itself;
   - the line died with nothing said, or a lobby that fell apart before 20 s: void.
5. **Ledger** (the player's own file, one per product, deployment and player, written before every send, through a temporary file;
   its first line `#scope product/deployment/player` is checked on load, and a file of another scope is set aside as
   `.other-scope` and never merged, so Dev and Live or two players on one PC keep separate histories):
   `started` -> `agreed` (verdict and the record it leads to) -> `submitted` (attempt n) -> `applied`, or `void` / `unresolved`.
6. **Submit and read back.** Only changes are ingested: `SSF2T_ELO` the new value, the three sums by difference. Epic's
   answer to an ingest is not proof: the stats are read back, and the counters are compared with the record before
   (`not applied`) and the record the result leads to (`applied`).
   - applied -> done; nothing is sent again;
   - not applied, never sent -> send;
   - not applied, sent once, at least 120 s ago -> send once more; never a third time;
   - counters that match neither -> `unresolved`, **never replayed** (a SUM replayed would count twice).
   Entries are settled again at the next start and before the next ranked lobby (a stale record would give a wrong update).
7. **A fight that began and never got a verdict** (crash, killed process) is a fight left: at the next start it counts as
   a loss for that player, who has the incentive to finish.

One scored fight per lobby: later fights in the same lobby are not scored (the records were read before the first).

## Leaderboard

`QueryLeaderboardRanks` of `SSF2T_RANKED`; each row's wins and losses come from that player's stats. The bridge answers
the game's `leaderboard-ask` mailbox request; the TU023 Leaderboard screen shows it (see Menus above). Checked live with the
real Epic sign-in by `tools/ping-test/menus-ranked.py` (screenshots of Leaderboard Select, the ladder and the Ranked screen).

## Limits

1. A client can write any value to its own stats. Anyone who can ingest can forge their rating.
2. A winner cannot lower the loser's rating: an abandon is only a loss if the leaver reports it, so a leaver who never
   restarts avoids it. The stayer's win by forfeit needs the leaver's `F`; without it (power cut) the fight is void.
3. Epic has no transaction and no de-duplication; consistency comes from the ledger and the read-back above. A very late
   first ingest after the second send would add twice; the counters then match nothing and the entry is `unresolved`.
4. Stats show no history, only the current value. Record mismatches caused by Epic's eventual consistency void a fight
   rather than score it wrongly.

## Trusted arbiter (later)

`ranked.h` decides from facts and does not know who ingests. A trusted arbiter that ingests with server credentials
would take `Decide`'s verdict (both players' signed `R` messages) instead of each client writing its own record; the
match id, the verdicts and the ledger states stay the same. Nothing of that is built now.

## Sign-in

`SSF2T_EOS_LOGIN` selects it (bridge environment, never credentials of a server):

| Value | Use |
| --- | --- |
| `epic` | **The player's own Epic account.** Persistent sign-in first, without a window; only if that fails the Account Portal opens in the browser (up to five minutes). Scopes: friends list, presence and country (the portal marks them required for this application; the Account Portal refuses a scope that is not enabled there, `unauthorized_scope`, and a required one that is not requested, `ScopeNotFound` 1016); `SSF2T_EOS_SCOPES=basic` asks for the basic profile only. The overlay is on in this mode, as the portal needs its components. A refused or cancelled portal never becomes another account; a stored sign-in of another sandbox or deployment is dropped. Then EOS Connect with the Epic ID token (a first sign-in creates the Product User). Same flow as RedBaron_Recomp. |
| unset (development) | Dev Auth Tool (`SSF2T_EOS_DEV_AUTH_ADDRESS`, `SSF2T_EOS_DEV_AUTH_CREDENTIAL`). Development only, Dev sandbox only. One tool instance serves several accounts; the Linux PC reaches it through an SSH reverse tunnel, so the port is never exposed. |
| `deviceid` | EOS Device ID, no Epic account. Works in the public sandbox only; a private sandbox (Dev) refuses it. |

Persistent sign-in is stored by the SDK on Windows; where the SDK keeps none (Linux) the portal opens at each start.

## Directed checks

`python tools/ping-test/ranked-directed.py` (Windows, no fight, stats untouched): a restart settles what Epic already
shows as applied, gives up on a result sent twice that never showed and on counters nothing explains, and sends nothing;
a second start changes nothing; a ledger of another scope is set aside; the leaderboard answers through the menu mailbox.

`python tools/ping-test/login-epic-test.py first|again` checks the real sign-in: the first start goes through the Account Portal, the second one signs in by itself (persistent), and both reach the leaderboard with the Epic identity.
