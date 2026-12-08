# Building and packaging

Build from source with the project’s pinned toolchain and dependencies. Keep original XBLA and TU023 packages, generated guest code and private service configuration outside the public repository.

- Windows and Linux sources and bootstrap tools are on the default branch. Both generate the runtime locally from the player’s files. See [Release](release.md) and [Linux](linux.md) for the existing build prerequisites and packaging scripts.
- Android ARM64 sources are on the `android` branch. Use the pinned NDK, the patched ReXGlue runtime, GGPO-Next and the Android EOS SDK to build the TU023 library. Package with `tools/build-android-eos-apk.ps1` using the explicit TU023 library, increasing Android version code and the existing app signing identity.
- Release version and asset suffixes must match across packages. For the beta use `0.4.0-beta.1`, Android version code 40801 and the beta update channel. Windows uses `package-bootstrap.ps1`; Linux uses `package-bootstrap-linux.sh` in the glibc 2.31 build environment.
- Build Live with the product’s approved distribution credentials, kept outside Git. Use its Live deployment on all platforms. Keep release signing separate from the Android APK certificate. Generate `SHA256SUMS.txt`, sign it with the existing Ed25519 release key and verify against the embedded public key. Include `netplay-protocol: 1` in release notes.
- The GitHub workflow can sign assets on a draft release. Publishing remains a maintainer action. Verify the manifest, all assets, platform install paths, update and repair before making a draft public.

RecompLauncher reads each desktop package’s `recomplauncher.json`. Start and prepare route through the bootstrap. See [integration notes](recomplauncher.md).
