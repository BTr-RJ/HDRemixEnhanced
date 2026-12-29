# Control regression helpers

These sources are excluded from the game APK. `TouchLayoutTest` is a plain
Java test compiled alongside `packaging/android/TouchLayout.java`.

`TouchEditorInstrumentation` targets the installed signed application and
checks the real preview view. Android instrumentation restarts the target
process: run it only after leaving gameplay. Its optional `snapshot`,
`state` and `restore` modes cover only the listed touch preferences. Snapshot
refuses to overwrite an existing backup. Always restore player preferences
after a test that changes them.

`TouchGestureInstrumentation` runs in the helper process and requires an
already running Training fight with the recorded 2712×1220 test layout.
Its coordinates are fixture-specific. It injects multiple pointer IDs,
releases and cancellation, saving screenshots for visual review. Successful
injection alone does not prove a guest action. Review the fight evidence;
do not interpret its instrumentation exit code as a gameplay assertion.

Build with the existing Android SDK and sign with the authorized matching
test certificate; never put a signing key or player preferences in Git.

`TouchNativeInstrumentation` constructs the installed non-preview view and
sends synthetic multi-pointer events. A test-only JNI observer reads the
installed core's held mask under its existing mutex. It refuses any core
whose SHA-256 or JNI offset differs from the recorded development build.
It uses the production `updateTouch` implementation and changes no preferences.
The observer and its fixed offsets must never enter a production package.
Its 27 assertions cover individual attacks, diagonal combinations, independent
pointer release, the floating stick, cancellation and a relocated button.
This is a view/JNI contract test, not a measurement of guest input latency.

`SaveStateEvidenceInstrumentation` is read-only with respect to the game
profile. After leaving gameplay, it exports slot 0 by default (bounded to 16 MiB) and
filtered save/exit log lines to a uniquely named external evidence folder.
Pass `-e slot 1` through `-e slot 9` to inspect a separate test slot without
replacing Quick Save. Values outside one decimal digit are rejected.
It must never be used as evidence of clean shutdown: instrumentation restarts
the target process. The helper is excluded from every game package.

`ProfileEvidenceInstrumentation` exports only SHA-256 hashes and sizes of the
app's persistent files and shared preferences for update comparisons. It skips
logs, locks and cache directories, checks canonical path containment, and caps
the inventory at 4 GiB and 4,096 files. Private file contents are never exported.
Run only after native gameplay has exited; instrumentation replaces the target
process and is not shutdown evidence. The helper is excluded from game packages.
