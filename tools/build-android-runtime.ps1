param(
    [string]$CMake = 'cmake.exe',
    [string]$Ninja = 'ninja.exe',
    [string]$Git = 'git.exe',
    [ValidateRange(1, 64)][int]$Jobs = 12
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$out = Join-Path $root 'out'
$sdk = Join-Path $out 'rexglue-sdk-src'
$ndk = Join-Path $out 'toolchain\android-ndk-r30'
$ucontext = Join-Path $out 'libucontext'
$patchRoot = Join-Path $root 'patches'
$androidPatch = Join-Path $patchRoot 'rexglue-android\0001-runtime-arm64.patch'
$build = Join-Path $out 'build\android-arm64'
$toolchain = Join-Path $ndk 'build\cmake\android.toolchain.cmake'
$readelf = Join-Path $ndk 'toolchains\llvm\prebuilt\windows-x86_64\bin\llvm-readelf.exe'
$runtime = Join-Path $sdk 'out\android-arm64-v8a\librexruntime.so'
$cmakeExe = (Get-Command $CMake).Source
$ninjaExe = (Get-Command $Ninja).Source
$gitExe = (Get-Command $Git).Source

if ((& $gitExe -C $sdk rev-parse HEAD) -ne 'f5337cdc947ff6d4c4196737e2c807a48f2a1fc2') {
    throw 'The ReXGlue source must be the project-pinned v0.10.0 checkout.'
}
if ((& $gitExe -C $ucontext rev-parse HEAD) -ne '3a5a20858e6f79d11f44cba31c3545731362ad73') {
    throw 'Android ARM64 fibers require libucontext 1.5.1 at commit 3a5a20858e6f79d11f44cba31c3545731362ad73.'
}
if (!(Test-Path -LiteralPath $toolchain) -or !(Test-Path -LiteralPath $readelf)) {
    throw "Android NDK r30 is required at $ndk."
}

$platformPatches = @(
    $androidPatch
    (Join-Path $patchRoot 'rexglue-android\0002-first-boot.patch')
    (Join-Path $patchRoot 'rexglue-android\0003-android-vulkan-compatibility.patch')
    (Join-Path $patchRoot 'rexglue-android\0004-posix-wait-backoff.patch')
    (Join-Path $patchRoot 'rexglue-android\0005-mobile-input-and-graphics-defaults.patch')
)
$vulkanPatches = @(
    '0016-vulkan-submissions-and-occlusion.linux.patch'
    '0017-vulkan-render-target-transfers.linux.patch'
    '0018-vulkan-edram-dump-dirty-tiles.linux.patch'
    '0019-linux-command-thread-wait.linux.patch'
    '0024-vulkan-resolve-copy-into-textures.linux.patch'
    '0032-vulkan-resolve-deferred-writeback.linux.patch'
    '0035-cache-vulkan-swapchain-paint-pipeline.linux.patch'
    '0038-vulkan-internal-render-scale.linux.patch'
)
$platformPatches += @($vulkanPatches | ForEach-Object { Join-Path $patchRoot "rexglue-sdk\$_" })
$platformPatches += Join-Path $patchRoot 'rexglue-android\0006-vulkan-presentation-sync.patch'
$platformPatches += Join-Path $patchRoot 'rexglue-android\0007-vulkan-android-driver-selection.patch'
$platformPatches += Join-Path $patchRoot 'rexglue-android\0008-android-perfetto-markers.patch'
$platformPatches += Join-Path $patchRoot 'rexglue-android\0009-android-idle-ui-repaint.patch'
$platformPatches += Join-Path $patchRoot 'rexglue-android\0010-android-vulkan-gpu-timing.patch'
$platformPatches += Join-Path $patchRoot 'rexglue-android\0011-android-vulkan-valid-clears-and-downscale.patch'
$platformPatches += Join-Path $patchRoot 'rexglue-android\0012-android-vulkan-driver-id.patch'
$platformPatches += Join-Path $patchRoot 'rexglue-android\0013-android-quarter-render-scale.patch'
$platformPatches += Join-Path $patchRoot 'rexglue-android\0014-vulkan-scaled-stencil-clear-rectangles.patch'
$platformPatches += Join-Path $patchRoot 'rexglue-android\0015-android-vulkan-pass-timestamps.patch'
$platformPatches += Join-Path $patchRoot 'rexglue-android\0016-android-vulkan-fragment-gamma.patch'
$platformPatches += Join-Path $patchRoot 'rexglue-android\0017-vulkan-skip-empty-render-target-transfers.patch'
$platformPatches += Join-Path $patchRoot 'rexglue-android\0018-android-reconnect-window-surface.patch'
$platformPatches += Join-Path $patchRoot 'rexglue-android\0020-android-frame-ring-diagnostics.patch'
$platformPatches += Join-Path $patchRoot 'rexglue-android\0021-android-swap-packet-identity.patch'
$platformPatches += Join-Path $patchRoot 'rexglue-android\0022-android-deferred-command-diagnostics.patch'
$platformPatches += Join-Path $patchRoot 'rexglue-android\0023-android-render-opening-ring.patch'
$platformPatches += Join-Path $patchRoot 'rexglue-android\0024-android-identical-render-reopens.patch'
$platformPatches += Join-Path $patchRoot 'rexglue-android\0025-android-ring-causal-call-diagnostics.patch'

$platformPatches += Join-Path $patchRoot 'rexglue-android\0026-android-persistent-vulkan-pipelines.patch'
$platformPatches += Join-Path $patchRoot 'rexglue-android\0027-android-stereo-output.patch'
$platformPatches += Join-Path $patchRoot 'rexglue-android\0028-android-bounded-swapchain-acquire.patch'
$platformPatches += Join-Path $patchRoot 'rexglue-android\0029-android-cooperative-guest-exit.patch'
$platformPatches += Join-Path $patchRoot 'rexglue-android\0030-android-audio-queue-margin.patch'
$platformPatches += Join-Path $patchRoot 'rexglue-android\0031-android-audio-output-blocks.patch'

# Unwind overlapping patches in a temporary index to identify missing patches
# without touching the SDK worktree or its real index.
$missingPatches = @{}
$patchIndex = Join-Path $out ('android-patches-' + [Guid]::NewGuid().ToString('N') + '.index')
$previousIndex = $env:GIT_INDEX_FILE
try {
    $env:GIT_INDEX_FILE = $patchIndex
    & $gitExe -C $sdk read-tree HEAD
    if ($LASTEXITCODE) { throw 'Could not initialize the Android SDK patch index.' }
    & $gitExe -C $sdk -c core.safecrlf=false add -A -- CMakeLists.txt include src
    if ($LASTEXITCODE) { throw 'Could not read the Android SDK source into the patch index.' }
    for ($i = $platformPatches.Count - 1; $i -ge 0; --$i) {
        $patch = $platformPatches[$i]
        & {
            $ErrorActionPreference = 'Continue'
            & $gitExe -C $sdk apply --cached --reverse $patch 2>$null
        }
        if ($LASTEXITCODE) { $missingPatches[$patch] = $true }
    }
} finally {
    $env:GIT_INDEX_FILE = $previousIndex
    Remove-Item -LiteralPath $patchIndex -Force -ErrorAction SilentlyContinue
}

if ($missingPatches.ContainsKey($androidPatch)) {
    & $gitExe -C $sdk diff --quiet --ignore-submodules HEAD
    if (!$LASTEXITCODE) {
        $sharedPatches = Get-ChildItem -LiteralPath (Join-Path $patchRoot 'rexglue-sdk') -File -Filter '*.patch' |
            Where-Object Name -Match '^\d{4}-[^.]+\.patch$' | Sort-Object Name
        foreach ($patch in $sharedPatches) {
            & $gitExe -C $sdk apply $patch.FullName
            if ($LASTEXITCODE) { throw "Failed to apply $($patch.Name)." }
        }
    }
}
foreach ($patch in $platformPatches) {
    if (!$missingPatches.ContainsKey($patch)) { continue }
    & $gitExe -C $sdk apply $patch
    if ($LASTEXITCODE) { throw "Failed to apply $(Split-Path -Leaf $patch)." }
}

# SDL is a submodule, so its patch cannot be tracked by the SDK's temporary
# index above. Check/apply against that submodule's own worktree instead.
$sdlSource = Join-Path $sdk 'thirdparty\sdl3'
$sdlWaitPatch = Join-Path $patchRoot 'rexglue-android\0019-sdl-android-event-wait-no-self-wakeup.patch'
& {
    $ErrorActionPreference = 'Continue'
    & $gitExe -C $sdlSource apply --reverse --check $sdlWaitPatch 2>$null
}
if ($LASTEXITCODE) {
    & $gitExe -C $sdlSource apply --check $sdlWaitPatch
    if ($LASTEXITCODE) { throw 'SDL Android event-wait patch does not match the pinned source.' }
    & $gitExe -C $sdlSource apply $sdlWaitPatch
    if ($LASTEXITCODE) { throw 'Failed to apply SDL Android event-wait patch.' }
}

# Git for Windows may materialize these symlinks as files holding the target path.
$mspack = Join-Path $sdk 'thirdparty\libmspack'
foreach ($line in (& $gitExe -C $mspack ls-files --stage)) {
    if ($line -notmatch '^120000 \S+ 0\t(.+)$') { continue }
    $file = Get-Item -LiteralPath (Join-Path $mspack $Matches[1])
    if ($file.LinkType -or $file.Length -gt 260) { continue }
    $target = Join-Path $file.DirectoryName (Get-Content -LiteralPath $file.FullName -Raw).Trim()
    if (Test-Path -LiteralPath $target -PathType Leaf) {
        Copy-Item -LiteralPath $target -Destination $file.FullName -Force
    }
}

& $cmakeExe -S $sdk -B $build -G Ninja "-DCMAKE_MAKE_PROGRAM=$ninjaExe" "-DGIT_EXECUTABLE=$gitExe" `
    "-DCMAKE_TOOLCHAIN_FILE=$toolchain" -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-30 `
    -DANDROID_STL=c++_shared -DCMAKE_BUILD_TYPE=Release -DREXGLUE_BUILD_TESTS=OFF "-DREXGLUE_LIBUCONTEXT_DIR=$ucontext"
if ($LASTEXITCODE) { throw 'Android CMake configuration failed.' }

& $cmakeExe --build $build --target rexruntime rexgpu-xenos --parallel $Jobs
if ($LASTEXITCODE) { throw 'Android ReXGlue build failed.' }

$header = & $readelf -h $runtime
if ($LASTEXITCODE -or ($header -join "`n") -notmatch '(?s)Class:\s+ELF64.*Type:\s+DYN.*Machine:\s+AArch64') {
    throw "Expected an ELF64 AArch64 shared object at $runtime."
}
Get-Content -LiteralPath (Join-Path $ndk 'source.properties') | Where-Object { $_ -like 'Pkg.Revision*' }
$header | Select-String -Pattern '^\s*(Class|Type|Machine):'
Get-Item -LiteralPath $runtime | Select-Object -ExpandProperty FullName
