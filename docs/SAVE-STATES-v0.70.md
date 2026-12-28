# Save States v0.70 — implementation status

Save States are not yet exposed in the game. The archive and storage layer is
implemented; campaign recording, reconstruction and the user interface are
still in development. This is not a release acceptance report.

## Storage contract

The format contains metadata, an initial random-generator state, run-length
encoded inputs, repeat-counter corrections, asset barriers and state digests.
It contains no memory dump, native pointer, account data, online result or
achievement record. All integers have explicit widths and big-endian encoding.
The trailing SHA-256 covers the header and payload; lengths and ordered frame
indices are validated before using the records. Files are bounded to 16 MiB.

There are ten slots below the resolved persistent user-data directory:
`save_states/slot-0.hdrstate` through `slot-9.hdrstate`. Slot zero is reserved for
Quick Save. A new exclusive sibling file is flushed before atomic replacement;
the directory is flushed on POSIX. Failed replacement preserves the old slot.
Storage operations belong on a worker, not the simulation callback.

Unknown or online contexts are denied. Lobby, queue, spectator, connecting,
match, Ranked and Tournament flags each independently deny access. The future
runtime controller must obtain these flags from authoritative session state
and recheck before applying a load. The storage helper alone is not that
runtime enforcement. Likewise, achievement and online-result protections
still require integration tests; the archive does not read or write them.

Compatibility requires the same architecture, reconstruction implementation,
game content, gameplay configuration and mode. Cross-architecture restoration
is not enabled or advertised merely because the file codec is portable.

## Evidence and remaining work

Archive tests passed on Windows x64, Linux x64 in glibc 2.31 and the Moto Edge
50 Pro ARM64. The 496-byte test vector is identical on all three. Tests cover
every truncation boundary, modified content, unsupported versions, invalid
lengths/frame ordering, incompatible metadata, online-context denial, ten
independent slots and persistent rereading. Windows additionally tests an
actual failed replacement while the previous slot is locked. The Linux test
binary requires at most GLIBC_2.14. These tests validate storage, not a saved
Arcade campaign.

A bounded diagnostic executable, separate from the release, found that
fresh Arcade initialization can be identical across processes. Input-only
reconstruction diverged at asynchronous asset completion. Controlling the VS
release produced 26 matching guest checksums, but the full state retained a
repeat-counter difference. A later case with movement and attacks still
diverged; decoded input timing is under investigation. No checks were removed
or weakened, and this diagnostic is not the permanent file format.

Still required: verified campaign reconstruction after process restart,
runtime online exclusion, achievement/result protection, safe cancellation,
slots/Quick Save/Quick Load interfaces and bindings, touch support, and
equivalent validation on the three platforms. Training and local Versus
remain conditional on proving complete state reconstruction.
