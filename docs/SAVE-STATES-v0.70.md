# Save States v0.70 — implementation status

Save States are not yet exposed in the game. The archive and storage layer is
implemented; campaign recording, reconstruction and the user interface are
still in development. This is not a release acceptance report.

## Storage contract

Format revision 2 contains metadata, an initial random-generator state,
typed input deltas, asset barriers and state digests. The input journal covers
72 named control fields using canonical variable-length integers. Recording
reserves its capacity once; appending a frame never grows that allocation.
It contains no memory dump, native pointer, account data, online result or
achievement record. Header integers have explicit widths and big-endian encoding;
input deltas use canonical unsigned base-128 encoding.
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
50 Pro ARM64. The revision-2 4,060-byte test vector is identical on all three;
the earlier revision-1 496-byte vector remains historical evidence. Tests cover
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
repeat-counter difference. Recording decoded input timing resolved that
diagnostic divergence: 1,201 frames including movement and attacks reproduced
26/26 guest checksums and full-state hashes in a fresh process. Replacing the
874,328-byte diagnostic input capture with a 2,459-byte typed journal preserved
those results. Input-journal tests also passed on all three platforms. No checks
were removed or weakened. Diagnostic snapshots are not the permanent format.

An additional fresh-process proof entered Arcade through its native function
from the menu and retained all 26 checksums and complete-state hashes. This
still used a controlled VS asset barrier. Recording the visual phase change
instead of the internal asset acceptance point introduced a two-frame shift;
that attempt failed and is not accepted. Eight-step accelerated replay also
failed full-state comparisons and remains outside production.

The named guest-input adapter passed on Windows, Moto and Linux, including
untouched surrounding memory and rejection before mutation. A later native
asset-acceptance recording reproduced 1,929 frames, all 39 checksums and full
state hashes, and seven byte-identical diagnostic snapshots after process
restart. This remains a first-fight diagnostic, not a complete saved campaign.

The online service now grants an exclusive offline-operation token. Rooms,
searches, joins, queues, spectators, invitations, Tournament and transport
connections deny or invalidate reconstruction. Invalidation is latched until
cancellation; a late disconnect does not revive a partial load. A move-only
reservation retains the token and the persistent-effects gate across native
initialization, reconstruction and cancellation without holding a service
mutex through guest calls.

Import hooks suppress XGI achievement and session-stat writes only while that
gate is held. Suppressed asynchronous writes complete their overlap; reads and
unrelated requests retain the SDK path. No account data is restored from the
archive. The dispatcher tests passed 352 checks and the desktop service suite
passed 419 checks on Windows and Linux. The ARM64 binaries compiled; these
latest additions still await physical execution. Runtime hooks linked on all
three platforms, but the production load coordinator is not connected yet.
End-to-end account preservation therefore remains unverified.

The profile-write path is also guarded. TU023's native result accumulator
(`823C3970`, already wrapped by the Ultra result hook) changes 616-byte user
records before copying them to the profile cache. Reconstruction skips this
accumulation and the host Ultra result book; otherwise a later ordinary match
could persist replayed wins. Direct `XamUserWriteProfileSettings` calls retain
the SDK's validation and overlap-completion semantics without reading their
payload while the gate is active. Outside reconstruction the original paths
remain active. Windows passed 391 dispatcher checks and eleven actual import/
native-hook checks. The affected core units also compiled for ARM64.

With this protection, replaying the existing 6,625-frame campaign journal
again matched all 121 guest checksums and full-state hashes, with identical
sample ordering and seven equal-sized, byte-identical snapshots. The comparison
now rejects missing snapshots and mismatched lengths as well as differing
content. This is Windows evidence; the new physical Android/Linux regression
and preservation of real account records across subsequent live play remain
pending. Reference: `state-probe/campaign-profile-guard-20261228-2142`.

A longer Windows diagnostic entered Arcade through the native menus, defeated
Dee Jay 2-1 with ordinary controller inputs, and saved on reaching Chun-Li.
After closing and restarting the process, all 6,625 frames, 121 guest checksums,
121 full-state hashes and seven diagnostic snapshots matched. Both asset
acceptance points (886 and 6,622) were reproduced. The revision-2 archive was
36,833 bytes. The service/effects reservation was acquired before menu entry
and released only after verified completion. This establishes one campaign
transition, not a complete campaign matrix or a production Save States UI.
See `desenvolvimento/out-v070/campaign-restart-proof.json` for the evidence.

Still required: verified campaign reconstruction after process restart,
runtime online exclusion, achievement/result protection, safe cancellation,
slots/Quick Save/Quick Load interfaces and bindings, touch support, and
equivalent validation on the three platforms. Training and local Versus
remain conditional on proving complete state reconstruction.
