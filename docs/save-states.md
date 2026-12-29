# Save States (v0.70 development candidate)

Save States record an offline Arcade campaign. F4 opens ten slots; slot 0 is
Quick Save. F5 saves and F12 loads slot 0. These three keys can be changed in
the launcher's Controls page. Back + Start opens the slots with a controller.
On Android, use **Save States** in the in-game settings dialog. The launcher
can restore the settings icon if it was hidden.

Slots identify the fighters, HD Remix or Classic Arcade, stage, campaign
position, difficulty and local save date. Files live under `save_states` in
the existing Standard or Portable user-data directory. They are independent
of the installation directory and are retained by an update.

Loading starts Arcade through the game's native menus and reconstructs the
recorded campaign. It can take as long as the saved play time. Progress is
shown and loading can be cancelled from the slots dialog. The implementation
checks the complete simulation state at recorded checkpoints and refuses a
divergent reconstruction. Live input resumes only after the final check.
Training and local Versus are not currently supported.

The versioned journal stores bounded input deltas, random state and asset
barriers, with SHA-256 integrity and atomic replacement. It contains no
native-pointer memory dump, account identifiers or achievement records.
Limits are six hours and 16 MiB per file; reaching a limit disables saving
that campaign without replacing a previous slot. Changing gameplay settings
requires starting a new campaign before saving again.

Save States are unavailable during online searches, joins, lobbies, queues,
spectating and matches, including Casual, Ranked and Tournament. The load
reservation is invalidated by a late online connection. Reconstruction
suppresses achievement, profile-result and statistics writes; it does not
restore the account's records. Another architecture, a different game image,
an incompatible implementation or different gameplay settings is rejected.
Save portability across platforms or releases is not advertised.

## Validation status

Windows production coordinator: a 6,007-frame campaign reached the next
opponent and passed all 102 full-state checkpoints both in a fresh process
and on another load in the same process. Saving continued after restoration.
A subsequent native-option preservation fix passed a Normal-difficulty
3,040-frame reload in the same process and after a complete process restart.
Corruption, architecture mismatch and cancellation were exercised through
a separate diagnostic command mailbox using the production coordinator.

Classic Arcade also passed a fresh-process 3,149-frame restore with 54 full
checkpoints. Linux x64 passed F5 Quick Save, the F4 slots interface, and F12
restore in a fresh process: 1,020 frames and 18 full checkpoints. One Windows
x64 campaign was subsequently loaded on Linux x64: 6,007 frames and all 102
full checkpoints matched, including progression to the next opponent. This
is bounded evidence, not a general cross-platform or cross-version guarantee.

Subsequent production UI checks covered desktop Quick Save/Quick Load and
Android touch Save/Load. Native Continue restored after complete process exit:
Windows 8,279 frames / 140 checkpoints, Linux 9,440 / 160, and Moto 7,195 / 121.
See `validation/v070-save-state-continue.json` and
`validation/v070-moto-continue-restart.json`. Physical controller ownership,
non-default mappings, full campaign completion and score-specific evidence
remain pending. Account protection across later live play also remains open.
The metadata score field is currently a placeholder, not a measured game score.
This document does not constitute release approval.

## Moto — regressão física de 29/12/2026

Save e Load pela interface de toque: PID 29914 → 3169, 4.286 quadros,
73 checkpoints completos, arquivo de 8.694 bytes. O arquivo permaneceu
idêntico após a restauração; o runtime confirmou `State loaded.`.
Ambas as saídas pelo menu retornaram ao Marquee e encerraram a thread SDL.
Isso não certifica o encerramento de sessões online nem o POCO F6.

O carregamento fica desabilitado na tela de título até o menu principal,
evitando uma navegação que ainda não pode ocorrer. A regressão desse bloqueio
e a restauração posterior passaram no Moto. Voltar fecha o diálogo antes de
o SDL consumir o evento; pressão e soltura pertencem ao mesmo diálogo.
