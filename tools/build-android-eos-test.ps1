param(
    [Parameter(Mandatory)][string]$Jdk,
    [string]$OutputApk
)

# Builds the stand-alone EOS bridge test APK (package org.ssf2t.hdremix.eostest). It never touches the game APK.
# Inputs: out/eos-bridge-android/libssf2t_eos_bridge.so and the extracted EOS Android AAR under out/eos-sdk-android-1.20.0.3/aar.
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$out = Join-Path $root 'out'
$sdk = Join-Path $out 'toolchain\android-sdk'
$buildTools = Join-Path $sdk 'android-15'
$androidJar = Join-Path $sdk 'android-35\android.jar'
$ndkLlvm = Join-Path $out 'toolchain\android-ndk-r30\toolchains\llvm\prebuilt\windows-x86_64'
$aar = Join-Path $out 'eos-sdk-android-1.20.0.3\aar'
$bridge = Join-Path $out 'eos-bridge-android\libssf2t_eos_bridge.so'
$packaging = Join-Path $root 'packaging\android-eos-test'
$java = Join-Path $Jdk 'bin\java.exe'
$work = Join-Path $out ('eos-bridge-android\apk-' + [Guid]::NewGuid().ToString('N'))
$apk = if ($OutputApk) { $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($OutputApk) }
       else { Join-Path $out 'eos-bridge-android\ssf2t-eos-test.apk' }

function Invoke-BuildTool([string]$Program, [string[]]$Arguments) {
    & $Program @Arguments
    if ($LASTEXITCODE) { throw "$Program exited with status $LASTEXITCODE." }
}

foreach ($file in @($bridge, $androidJar, (Join-Path $aar 'classes.jar'), (Join-Path $aar 'jni\arm64-v8a\libEOSSDK.so'))) {
    if (-not (Test-Path -LiteralPath $file -PathType Leaf)) { throw "Required file missing: $file" }
}
$classes = Join-Path $work 'classes'; $dex = Join-Path $work 'dex'; $native = Join-Path $work 'native'
New-Item -ItemType Directory -Path $classes, $dex, $native -Force | Out-Null
$sources = @(Get-ChildItem -LiteralPath $packaging -Filter '*.java' -File -Recurse | Select-Object -ExpandProperty FullName)
Invoke-BuildTool (Join-Path $Jdk 'bin\javac.exe') (@('-source', '8', '-target', '8', '-Xlint:-options', '-encoding', 'UTF-8',
    '-classpath', "$androidJar;$(Join-Path $aar 'classes.jar')", '-d', $classes) + $sources)
$jar = Join-Path $work 'classes.jar'
Invoke-BuildTool (Join-Path $Jdk 'bin\jar.exe') @('--create', '--file', $jar, '-C', $classes, '.')
# The EOS Java classes need AndroidX Browser and Security-Crypto (public Maven artifacts resolved into out/eos-android-deps).
$deps = @(Get-ChildItem -LiteralPath (Join-Path $out 'eos-android-deps') -Filter '*.jar' -File | Select-Object -ExpandProperty FullName)
if (-not $deps) { throw 'EOS AndroidX dependencies are missing from out/eos-android-deps.' }
Invoke-BuildTool $java (@('-cp', (Join-Path $buildTools 'lib\d8.jar'), 'com.android.tools.r8.D8',
    '--min-api', '30', '--lib', $androidJar, '--output', $dex, $jar, (Join-Path $aar 'classes.jar')) + $deps)

$unsigned = Join-Path $work 'unsigned.apk'; $aligned = Join-Path $work 'aligned.apk'
Invoke-BuildTool (Join-Path $buildTools 'aapt2.exe') @('link', '-I', $androidJar,
    '--manifest', (Join-Path $packaging 'AndroidManifest.xml'), '-o', $unsigned)
$libraries = @($bridge, (Join-Path $aar 'jni\arm64-v8a\libEOSSDK.so'),
               (Join-Path $ndkLlvm 'sysroot\usr\lib\aarch64-linux-android\libc++_shared.so'))
Add-Type -AssemblyName System.IO.Compression.FileSystem
$archive = [IO.Compression.ZipFile]::Open($unsigned, 'Update')
try {
    [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, (Join-Path $dex 'classes.dex'), 'classes.dex') | Out-Null
    foreach ($library in $libraries) {
        [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $library, "lib/arm64-v8a/$(Split-Path -Leaf $library)") | Out-Null
    }
} finally { $archive.Dispose() }
Invoke-BuildTool (Join-Path $buildTools 'zipalign.exe') @('-f', '-P', '16', '4', $unsigned, $aligned)
$keystore = Join-Path $out 'apk\debug.keystore'
$signer = Join-Path $buildTools 'lib\apksigner.jar'
Invoke-BuildTool $java @('-jar', $signer, 'sign', '--ks', $keystore, '--ks-key-alias', 'androiddebugkey',
    '--ks-pass', 'pass:android', '--key-pass', 'pass:android', '--out', $apk, $aligned)
Invoke-BuildTool $java @('-jar', $signer, 'verify', '--verbose', $apk)
Remove-Item -LiteralPath $work -Recurse -Force
Get-Item -LiteralPath $apk | Select-Object FullName, Length
