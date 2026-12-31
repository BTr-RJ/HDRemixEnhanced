# Save States (v0.70)

F4 opens ten offline Arcade slots. Slot 0 is Quick Save: F5 saves and F12
loads it. The launcher can change these keys. Back + Start opens slots with
a controller. Android exposes Save States in its settings dialog; the launcher
can re-enable a hidden settings icon. Close the slots dialog before using a
Quick Save/Quick Load keyboard shortcut.

Slots show fighters, game style, stage, campaign position, difficulty and date.
Files live in `save_states` under the existing Standard or Portable user-data
root and survive installation updates. Training and local Versus are not yet
supported by this candidate.

Format 4 stores the title callback state, RNG, timers, input edges and scalar
port state directly. Loading does not replay campaign input history. The title
initializes local character/stage resources before restoring a state after a
process restart. State application and full readback are fast; cold resource
initialization still takes several seconds. Its cost does not grow with the
campaign's input history. A same-resource Quick Load was observed at 30 ms
between status messages; this is a bounded observation, not a latency guarantee.

Files have version and size bounds, SHA-256 integrity, implementation/game/
architecture/configuration identities and atomic replacement. Guest references
are 32-bit title virtual addresses bound to the checked guest layout; host,
renderer and kernel pointer dumps are not a persistent format. Resources are
owned by the current process. The complete captured blob must match its
immediate restored readback before live play resumes. Incompatible, truncated
or corrupted states are refused. Pre-release input-journal states remain on
disk but are incompatible with this direct runtime. No public v0.65 states
need migration.

Saving and loading are restricted to offline Arcade. Search, joins, lobbies,
queues, spectators and matches (Casual, Ranked and Tournament) exclude the
operation through the online service reservation. Loading never imports ELO,
leaderboards, account results or achievement records. Persistent account writes
are gated while restoration initializes resources; normal account records are
not rolled back. Cross-platform/version save portability is not advertised.

Direct restart loads passed on Windows x64, Linux x64 and Moto ARM64. Multiple
slots and Quick Save/Quick Load were exercised. Classic Arcade also passed a format-4 cold load in a new Windows process, followed by normal menu exit. A Windows Arcade campaign saved
at its second opponent resumed in a new process and reached the ending credits.
See [the bounded evidence and remaining limits](validation/v070-save-state-direct.json).
Public release qualification is recorded separately from these bounded Save State results. The TU023 UI did not provide a separate numerical Arcade score observation; no online score or account record is restored from a slot.
