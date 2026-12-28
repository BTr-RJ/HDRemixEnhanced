# Android control layout editor

Marquee → Controls → **Edit control layout** opens a private preview. Drag
the six attack buttons, Start, Back or the arcade stick individually. Select
a control and use its size slider (60–160%). Touch targets remain at least
48 dp. Save applies the layout; Cancel discards the draft. Restore default
layout resets individual positions and the global touch layout settings
when Save is pressed.

**Show settings icon during play** controls the floating gear independently
of the touch controls. The option remains available in Marquee even with
the gear hidden. Physical-controller detection and automatic touch hiding
retain their existing behavior.

The versioned layout uses normalized safe-area coordinates and follows the
left-handed setting. Android private preferences retain it across process
restarts and signed updates. Invalid, truncated or out-of-range layouts
fall back to the default as a whole. The preview never calls game input or
JNI. Runtime input keeps pointer IDs, digital LB/RB, tap latching, diagonal
sectors, cancellation and the floating stick; layout decoding happens only
when settings are applied, not in the fight input loop.

## Validation on Moto Edge 50 Pro

- Host model tests: all nine controls, serialization boundaries, malformed
  input, independent drafts and reset passed.
- Installed production view: 70 assertions passed for individual dragging,
  resizing, geometry after reload, neutral preview and preference storage.
- UI: relocated X at 125%; Save, Cancel and Restore default layout verified.
  Saving the parent in-game settings dialog retains the restored defaults.
- Signed v0.65 → development v0.70 update and a subsequent signed v0.70
  update preserved player data. The customized layout and hidden gear were
  identical after a new process and the subsequent update.
- The gear was re-enabled from Marquee. Training accepted the relocated X;
  a short recording shows its punch and the existing LB/RB attacks.
- The installed non-preview view and production JNI passed 27 native mask
  assertions: six attacks, diagonal combinations, three simultaneous attacks,
  independent pointer releases, floating stick, cancellation and relocated X.
  The test-only observer is bound to the verified development core and adds
  no code or allocations to production gameplay.
- A physical controller was not available. Hardware auto-hide is not claimed
  as newly verified. The integrated crossplay/performance campaign remains
  separate from these control checks.

Evidence is indexed in `desenvolvimento/out-v070/touch-tests` in the
development workspace. Original player touch preferences were restored
after testing; the temporary preference snapshot was removed by the helper.
The development APK is not the final release candidate.
