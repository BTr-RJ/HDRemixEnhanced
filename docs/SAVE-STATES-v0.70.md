# Save States v0.70 ? current candidate status

The previous input-journal reconstruction was rejected and is superseded by
the direct format 4 runtime. Its historical source and validation records remain
in Git; they are not the current implementation or current acceptance evidence.

See [current operation, safety and compatibility](save-states.md) and
[direct restore evidence](validation/v070-save-state-direct.json).

The current runtime captures the TU023 native callback state and scalar port
state, initializes fresh local resources and performs a complete verified
restore. It does not restore a serialized PPCContext, host pointers, GPU objects,
threads or account records. Ordinary Arcade initialization now remains native:
the old replay-era menu snapshot reset was removed.

Direct process-restart loads passed on all three platforms. A full resumed
Windows Arcade campaign reached the credits. The cold asset load still takes
several seconds; only state application and a same-resource Quick Load are
fast. There is no claim of instantaneous cold loading or general portability.

The original Moto Quick Save was restored after exporting test evidence and
checking both old and replacement hashes. The original second slot was retained.
Additional test slot 4 remains preserved. The physical Moto exit evidence does
not establish the reported POCO F6-specific cause.

Release acceptance remains NO-GO. Training/local Versus are unvalidated, a
separate score observation is pending, and the other v0.70 release matrices
are not implied by these bounded tests. No release or upstream PR update has
been published.
