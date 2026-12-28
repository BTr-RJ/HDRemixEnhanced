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
