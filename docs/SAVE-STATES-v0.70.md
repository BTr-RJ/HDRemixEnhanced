# Save States v0.70 — candidate status

The candidate exposes Arcade Save States through the desktop and Android UI.
It has ten slots, Quick Save/Quick Load, keyboard bindings, controller access,
touch access, slot metadata and persistent Standard/Portable storage. Loading
reconstructs the campaign from its beginning and can take as long as the saved
play time. This is still a candidate, not a release acceptance report.

## Current storage and runtime contract

Format revision 3 contains metadata, initial RNG state, 73 typed input fields,
asset acceptance barriers and mandatory state digests. The added field records
which controller supplied the native Start edge. Continue uses a separate
native input service, including queries after the simulation callback. The
accepted edge and offline reservation remain available through the final frame
tail. Completion releases them at the next frame boundary; cancellation or
failure removes the edge immediately. Revision-2 development files are rejected;
there were no public v0.65 Save States to migrate.

The archive contains no native pointer, memory image, account record or online
result. Explicit-width header fields use big-endian encoding; input deltas use
canonical unsigned base-128 integers. SHA-256 protects the whole header and
payload. Sizes, field bounds, frame order and every checkpoint are validated.
Files are limited to 16 MiB and six hours of recorded play. Recording reserves
capacity at campaign entry; it does not allocate per input frame.

Slots live in the resolved persistent user-data directory. A storage worker
flushes an exclusive sibling file before atomic replacement; POSIX also flushes
the directory. An unsuccessful replacement preserves the previous slot.

The production coordinator holds an exclusive offline reservation throughout
native menu entry, reconstruction and cancellation. Lobby, queue, spectator,
match, Ranked, Tournament, connecting and unknown contexts deny loading.
Transport invalidation is latched. A disconnect does not revive a cancelled
load. Achievement, profile, session-stat and native result writes are guarded
during reconstruction; no account state is imported from the archive.

Compatibility checks bind files to architecture, reconstruction implementation,
TU023 content, gameplay configuration and mode. A successful Windows x64 to
Linux x64 file test is bounded evidence, not a promise of general portability.
ARM64 or version portability is not advertised.

## Current evidence and remaining gates

The Moto ARM64 production UI also saved slot 1 after a native Continue, exited
normally, and loaded it in a new process: 7,195 frames and all 121 mandatory
checkpoints matched. The 15,499-byte archive remained identical after loading,
and the existing Quick Save was preserved. Both native SDL shutdowns completed.
See `validation/v070-moto-continue-restart.json`. This covers one Ryu/Zangief
HD Remix campaign at difficulty 2, not full-campaign or score coverage. The
metadata score field remains a placeholder and is not evidence of the game score.

After a native Continue, the revision-3 14,373-byte archive restored 6,519 frames
and all 110 state checkpoints in new Windows and Linux processes. Windows
saved the restored campaign again and a separate process verified 8,279 frames
and 140 checkpoints. Linux also saved a new state, exited through the native menu and restored all
9,440 frames and 160 checkpoints after restart. The final frame-tail lifetime
revision repeated the 8,279-frame Windows and 9,440-frame Linux restores, both
after their source processes had exited. The first source process had exited before
the Windows/Linux loads. The two Windows replay processes briefly coexisted;
that second test demonstrates independent process reconstruction, not an
ordered shutdown/relaunch sequence. See `validation/v070-save-state-continue.json`.

Input, guest-memory adapter, archive, reconstruction and storage-worker contracts
passed on Windows and Focal. ARM64 and the signed development APK compile.
Moto ARM64 restored a 5,771-frame revision-3 archive with 98 mandatory checkpoints
after native exit and app process replacement. Both native exits completed; the
slot hash and touch preferences were preserved. See
`validation/v070-save-state-moto-format3.json`. Continue was not accepted in that
earlier physical recording; the later 7,195-frame Continue proof above covers it.

A further revision-3 Linux test saved after M. Bison defeated Fei Long and
reached Ken. The source process exited natively before a new process loaded
the 23,934-byte slot through Quick Load. All 4,613 frames and 79 mandatory
checkpoints matched; campaign step 2, stage and difficulty remained in the
slot UI. See `validation/v070-linux-campaign-restart.json`.

The broader campaign matrix, account
preservation across later live play and non-default controller ownership still
require completion. Physical Moto combatant and spectator contexts blocked
Save States; the complete Casual/Ranked/Tournament/queue matrix is not inferred
from those two contexts. Earlier physical Moto
and desktop UI results below apply only where the changed format/input path
does not invalidate them. Training and local Versus remain unavailable pending
proof that their complete state can be safely reconstructed.

## Historical development evidence

The following notes describe earlier checkpoints and their limitations at the
time. They do not supersede the current candidate status above.

### Archive and initial reconstruction proofs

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
