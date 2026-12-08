param(
    [Parameter(Mandatory)][string]$Toolchain,
    [Parameter(Mandatory)][string]$Jdk,
    [ValidateRange(1, 64)][int]$Jobs = 12,
    [string]$GpuDriverBundle,
    [string]$OutputApk,
    [switch]$BaseOnly
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$base = Join-Path (Split-Path -Parent $root) 'phase0-v0.4.0'
$out = Join-Path $root 'out'
$rex = Join-Path $out 'rexglue-sdk-src'
$gameBuild = Join-Path $out 'build\android-game'
$ndk = Join-Path $out 'toolchain\android-ndk-r30'
$ndkLlvm = Join-Path $ndk 'toolchains\llvm\prebuilt\windows-x86_64'
$sdk = Join-Path $out 'toolchain\android-sdk'
$buildTools = Join-Path $sdk 'android-15' # Root of the SDK Build Tools 35.0.1 Windows archive.
$androidJar = Join-Path $sdk 'android-35\android.jar'
$cmake = Join-Path $Toolchain 'cmake\cmake-3.31.6-windows-x86_64\bin\cmake.exe'
$ninja = Join-Path $Toolchain 'ninja\ninja.exe'
$git = Join-Path $Toolchain 'git\cmd\git.exe'
$java = Join-Path $Jdk 'bin\java.exe'
$packaging = Join-Path $root 'packaging\android'
$target = Join-Path $out 'apk'
$work = Join-Path $target ('build-' + [Guid]::NewGuid().ToString('N'))
$apk = if ($OutputApk) {
    $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($OutputApk)
} else {
    Join-Path $target 'ssf2t-base013-debug.apk'
}

function Invoke-BuildTool([string]$Program, [string[]]$Arguments) {
    & $Program @Arguments
    if ($LASTEXITCODE) { throw "$Program exited with status $LASTEXITCODE." }
}

foreach ($file in @($cmake, $ninja, $git, $java, $androidJar, (Join-Path $buildTools 'aapt2.exe'))) {
    if (-not (Test-Path -LiteralPath $file -PathType Leaf)) { throw "Required tool or SDK file missing: $file" }
}

$generated = Join-Path $root 'generated'
if (-not (Test-Path -LiteralPath $generated)) {
    $hostGenerated = (Resolve-Path -LiteralPath (Join-Path $base 'generated')).Path
    New-Item -ItemType Junction -Path $generated -Target $hostGenerated | Out-Null
}
& (Join-Path $PSScriptRoot 'build-android-runtime.ps1') -CMake $cmake -Ninja $ninja -Git $git -Jobs $Jobs

$launcher = Join-Path $base 'third_party\trg-launcher'
$toolchainFile = Join-Path $ndk 'build\cmake\android.toolchain.cmake'
$titleUpdateImage = if ($BaseOnly) { 'OFF' } else { 'ON' }
$apkVersion = if ($BaseOnly) { '0.4.0-base013' } else { '0.4.0-tu023' }
Invoke-BuildTool $cmake @(
    '-S', $root, '-B', $gameBuild, '-G', 'Ninja', "-DCMAKE_MAKE_PROGRAM=$ninja",
    "-DGIT_EXECUTABLE=$git", "-DSSF2T_TRG_LAUNCHER_DIR=$launcher",
    "-DCMAKE_TOOLCHAIN_FILE=$toolchainFile", '-DANDROID_ABI=arm64-v8a',
    '-DANDROID_PLATFORM=android-30', '-DANDROID_STL=c++_shared', '-DCMAKE_BUILD_TYPE=Release',
    "-DSSF2T_TITLE_UPDATE_IMAGE=$titleUpdateImage", '-DREXGLUE_RECOMP_DEBUG_INFO=none'
)
Invoke-BuildTool $cmake @('--build', $gameBuild, '--target', 'ssf2t_hd_remix', '--parallel', "$Jobs")

$classes = Join-Path $work 'classes'
$dex = Join-Path $work 'dex'
$native = Join-Path $work 'native'
New-Item -ItemType Directory -Path $classes, $dex, $native -Force | Out-Null
$sdlJava = Join-Path $rex 'thirdparty\sdl3\android-project\app\src\main\java'
$sources = @(Get-ChildItem -LiteralPath $sdlJava -Filter '*.java' -File -Recurse |
    Select-Object -ExpandProperty FullName)
$sources += @(Get-ChildItem -LiteralPath $packaging -Filter '*.java' -File |
    Select-Object -ExpandProperty FullName)
Invoke-BuildTool (Join-Path $Jdk 'bin\javac.exe') (
    @('-source', '8', '-target', '8', '-Xlint:-options', '-encoding', 'UTF-8',
      '-classpath', $androidJar, '-d', $classes) + $sources)
$jar = Join-Path $work 'classes.jar'
Invoke-BuildTool (Join-Path $Jdk 'bin\jar.exe') @('--create', '--file', $jar, '-C', $classes, '.')
Invoke-BuildTool $java @(
    '-cp', (Join-Path $buildTools 'lib\d8.jar'), 'com.android.tools.r8.D8',
    '--min-api', '30', '--lib', $androidJar, '--output', $dex, $jar
)

$unsigned = Join-Path $work 'unsigned.apk'
$aligned = Join-Path $work 'aligned.apk'
Invoke-BuildTool (Join-Path $buildTools 'aapt2.exe') @(
    'link', '-I', $androidJar, '--manifest', (Join-Path $packaging 'AndroidManifest.xml'),
    '--replace-version', '--version-name', $apkVersion, '-o', $unsigned
)

$libraries = @(
    (Join-Path $gameBuild 'libssf2t_hd_remix.so'),
    (Join-Path $gameBuild 'librexruntime.so'),
    (Join-Path $gameBuild 'librexgpu-xenos.so'),
    (Join-Path $ndkLlvm 'sysroot\usr\lib\aarch64-linux-android\libc++_shared.so')
)
$driverNotices = @()
if ($GpuDriverBundle) {
    $bundle = (Resolve-Path -LiteralPath $GpuDriverBundle).Path
    foreach ($name in 'libadrenotools.so', 'libhook_impl.so', 'libmain_hook.so') {
        $library = Join-Path $bundle $name
        if (!(Test-Path -LiteralPath $library -PathType Leaf)) { throw "GPU driver bundle is missing $name." }
        $libraries += $library
    }
    foreach ($name in 'libvulkan_panfrost.so', 'libvulkan_freedreno.so') {
        $library = Join-Path $bundle $name
        if (Test-Path -LiteralPath $library -PathType Leaf) { $libraries += $library }
    }
    if (!($libraries | Where-Object { $_ -match 'libvulkan_(panfrost|freedreno)\.so$' })) {
        throw 'GPU driver bundle contains no supported Vulkan driver.'
    }
    $driverNotices = @(Get-ChildItem -LiteralPath $bundle -File -Filter '*.txt')
    if (!$driverNotices) { throw 'GPU driver bundle is missing third-party notices.' }
}
foreach ($library in $libraries) {
    $leaf = Split-Path -Leaf $library
    Invoke-BuildTool (Join-Path $ndkLlvm 'bin\llvm-strip.exe') @(
        '--strip-debug', '-o', (Join-Path $native $leaf), $library
    )
}

Add-Type -AssemblyName System.IO.Compression.FileSystem
$archive = [IO.Compression.ZipFile]::Open($unsigned, 'Update')
try {
    [IO.Compression.ZipFileExtensions]::CreateEntryFromFile(
        $archive, (Join-Path $dex 'classes.dex'), 'classes.dex') | Out-Null
    foreach ($library in $libraries) {
        $leaf = Split-Path -Leaf $library
        [IO.Compression.ZipFileExtensions]::CreateEntryFromFile(
            $archive, (Join-Path $native $leaf), "lib/arm64-v8a/$leaf") | Out-Null
    }
    foreach ($notice in $driverNotices) {
        [IO.Compression.ZipFileExtensions]::CreateEntryFromFile(
            $archive, $notice.FullName, "assets/licenses/$($notice.Name)") | Out-Null
    }
} finally {
    $archive.Dispose()
}
Invoke-BuildTool (Join-Path $buildTools 'zipalign.exe') @('-f', '-P', '16', '4', $unsigned, $aligned)

$keystore = Join-Path $target 'debug.keystore'
if (-not (Test-Path -LiteralPath $keystore)) {
    Invoke-BuildTool (Join-Path $Jdk 'bin\keytool.exe') @(
        '-genkeypair', '-keystore', $keystore, '-storepass', 'android', '-keypass', 'android',
        '-alias', 'androiddebugkey', '-dname', 'CN=Android Debug,O=Android,C=US',
        '-keyalg', 'RSA', '-keysize', '2048', '-validity', '10000'
    )
}
$signer = Join-Path $buildTools 'lib\apksigner.jar'
Invoke-BuildTool $java @(
    '-jar', $signer, 'sign', '--ks', $keystore, '--ks-key-alias', 'androiddebugkey',
    '--ks-pass', 'pass:android', '--key-pass', 'pass:android', '--out', $apk, $aligned
)
Invoke-BuildTool $java @('-jar', $signer, 'verify', '--verbose', $apk)
Get-Item -LiteralPath $apk | Select-Object FullName, Length
