# GGPO-Next 1.1.0 integration in Enhanced 0.70

Previous library base: `f060cb0ce4421efbd518530f86d656ec2795d7db` (1.0.0). Upstream 1.1.0 base: `f298c2222323cf93d5850c4fca07016642cfecb4`. The pre-migration checkpoints and original four PR #67 commits are retained. The file-by-file delta inventory covers 299 files: 26 library, 8 build, 20 demo, 115 tests/CI, 112 documentation and 18 infrastructure files. Demo matchmaking/server code is not integrated into Enhanced.

| Upstream change | Enhanced integration |
| --- | --- |
| Player/input validation | Upstream P2P supports 1-4 players and 1-18 bytes/player; SyncTest/native spectator aggregate limit is 18 bytes. Enhanced uses two combatants and two bytes/player. The confirmed-input callback contract handles all 72 aggregate bytes. |
| Delay limits | Default maximum 30, absolute maximum 60; local handles only. Enhanced fixes the session ceiling to its selected delay, 0-3. No dynamic delay. |
| Buffers | Send queue 64 to 128, full-queue and malformed-input checks retained. |
| Rollback | Local default 8, maximum 12, fourteen snapshots. Full-ring oldest-snapshot retention and release accounting passed. Profiles remain Competitive 1/8 (manual 0), Balanced 2/8, High Latency 3/12. |
| Session closure | Existing Input-format goodbye and pre-first-input disconnect handling retained. Enhanced separately uses authoritative EOS membership reasons for voluntary leave and normal room closure. No new message type. |
| Spectators | Native timeout 5 s and warning 750 ms, validated sizes/indices. Enhanced room capacity stays six: two fighters, four spectators. Original late-spectator work remains in history. |
| Diagnostics | Official diagnostic callback feeds existing Off/Essential/Detailed policy. Fatal assertions and determinism checks remain active; no blocking error dialog. |
| SyncTest | Official results queried before closing; any mismatch fails the test. Upstream depth 1-9 is preserved. No per-frame release logging. |
| Transport | EOS matchmaking, direct P2P, Relay, official Epic overlay, text/voice and session negotiation retained. No demo server, automatic-delay mode or new GGPO message API enabled. |
| Build | Static PIC, configurable MSVC runtime and distinct GNU-Clang MSVC-target static/import outputs. Built from source for Windows x64, Focal Linux x64 and Android ARM64; upstream Linux binaries requiring glibc 2.35 were not substituted. |

The original Windows failures were build/test infrastructure contracts: standalone configuration default, shared/static output collision and parent embedding configuration/CMP0091. All ten affected CMake/CI contracts passed after correction; no tests were disabled. The rebuilt static game library remained byte-identical (`e2286cc5dd44161b39d7b76e4ee577ce1f2192b3376d5ca2c50830742db4b690`). Linux's three affected contracts also passed in targeted reruns with appropriate existing host Python/Git where Focal versions were too old. Android device contracts include 3,000 confirmed-input frames and 375 rollbacks with state equality.

Physical crossplay, profile, spectator, recovery, compatibility and performance evidence is indexed in `docs/validation/v070-*.json`. In particular, retain the approved Android/Linux Relay result (6,538 frames/215 checksums, zero divergences) and later three-platform host/viewer rotation (10,771/356, zero combatant divergences). Enhanced v0.65/v0.70 simulation builds are intentionally incompatible and display an update warning before simulation; GGPO wire compatibility alone was not treated as application compatibility.

The existing draft PR update is prepared on local `v070/pr67-110` (`64c9147`); platform/window integration stays on `v070/enhanced-110`. No upstream push or duplicate PR. The original spectator frame-1020 failure remains in history; the exact sequence did not reproduce it. Later full-state fixtures and physical rotation are separate positive evidence, without an invented causal explanation.

Performance observations cover FPS/pacing, whole-process CPU/RSS, restore/replay counts and available traffic counters. Poll timing includes network and rollback work and is not an isolated pure rollback benchmark. No statistical performance gain or full bidirectional traffic comparison is claimed. See `v070-performance-windows-linux.json`, retained paired Moto observations and `v070-android-final-performance.json`.
