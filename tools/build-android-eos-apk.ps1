param(
    [Parameter(Mandatory)][string]$Jdk,
    [string]$GameLibrary,
    [string]$OutputApk,
    [switch]$TitleUpdate,
    [string]$RuntimeDirectory,
    [string]$ArtifactRoot,
    [string]$BridgeLibrary,
    [string]$EosClientConfig,
    [string]$EosBucket,
    [ValidateSet('dev','live')][string]$EosChannel = 'dev',
    [string]$ReleaseRepository,
    [string]$ReleasePublicKey,
    [ValidateSet('stable','beta','dev')][string]$ReleaseChannel = 'stable',
    [int]$VersionCode = 1,
    [string]$VersionName
)

# Incremental Dev APK: packages an already linked game library (default: the GGPO SyncTest relink in out/ggpo-android)
# together with the EOS bridge, libEOSSDK and the EOS/AndroidX Java classes validated in ssf2t-eos-test.apk.
# It never runs CMake and never touches out/build/android-game. No credential or test switch is placed in the APK.
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$localOut = Join-Path $root 'out'
$out = if ($ArtifactRoot) { (Resolve-Path -LiteralPath $ArtifactRoot).Path } else { $localOut }
$gameBuild = if ($RuntimeDirectory) {
    (Resolve-Path -LiteralPath $RuntimeDirectory).Path
} else {
    Join-Path $out 'build\android-game'
}
$rex = Join-Path $out 'rexglue-sdk-src'
$ndkLlvm = Join-Path $out 'toolchain\android-ndk-r30\toolchains\llvm\prebuilt\windows-x86_64'
$sdk = Join-Path $out 'toolchain\android-sdk'
$buildTools = Join-Path $sdk 'android-15'
$androidJar = Join-Path $sdk 'android-35\android.jar'
$aar = Join-Path $out 'eos-sdk-android-1.20.0.3\aar'
$packaging = Join-Path $root 'packaging\android'
$java = Join-Path $Jdk 'bin\java.exe'
if (!$BridgeLibrary) { $BridgeLibrary = Join-Path $out 'eos-bridge-android\libssf2t_eos_bridge.so' }
if ((Split-Path -Leaf $BridgeLibrary) -ne 'libssf2t_eos_bridge.so') {
    throw 'The Android JNI bridge must be named libssf2t_eos_bridge.so.'
}
$loginScheme = $null
$deploymentHash = ''
if ($EosChannel -eq 'live') {
    if (!$TitleUpdate -or !$EosClientConfig) { throw 'Live requires TU023 and a distribution EOS client configuration.' }
    if ($EosBucket -and $EosBucket -cne 'SSF2Ttu023-p1') { throw 'Live must use the desktop TU023 protocol bucket.' }
    $EosBucket = 'SSF2Ttu023-p1'
}
if ($EosClientConfig) {
    $clientConfig = Get-Content -LiteralPath $EosClientConfig -Raw | ConvertFrom-Json
    $publicClientId = $clientConfig.ClientId
    if ($publicClientId -notmatch '^[a-zA-Z0-9]+$') { throw 'Invalid EOS Client ID for the Android login scheme.' }
    $loginScheme = $publicClientId.ToLowerInvariant()
    if ($EosChannel -eq 'live' -and ($clientConfig.ProductId -notmatch '^[a-fA-F0-9]{32}$' -or
        $clientConfig.SandboxId -notmatch '^[A-Za-z0-9._:-]{1,256}$' -or
        $clientConfig.ClientSecret -cnotmatch '^[!-~]{1,256}$')) {
        throw 'Invalid EOS distribution client configuration.'
    }
    if ($EosBucket) {
        if ($clientConfig.DeploymentId -notmatch '^[a-fA-F0-9]{32}$') { throw 'Invalid EOS deployment.' }
        $sha = [Security.Cryptography.SHA256]::Create()
        try {
            $deploymentHash = ([BitConverter]::ToString($sha.ComputeHash(
                [Text.Encoding]::ASCII.GetBytes($clientConfig.DeploymentId.ToLowerInvariant())))).Replace('-', '').ToLowerInvariant()
        } finally { $sha.Dispose() }
    }
}
if ($TitleUpdate -and -not $GameLibrary) { throw 'Provide an explicit TU023 game library with -GameLibrary.' }
$apkVersion = if ($TitleUpdate) { '0.4.0-tu023' } else { '0.4.0-base013' }
if ($EosChannel -eq 'live') {
    $cmakeText = Get-Content -LiteralPath (Join-Path $root 'CMakeLists.txt') -Raw
    if ($cmakeText -notmatch 'project\(ssf2t_hd_remix VERSION (\d+)\.(\d+)\.(\d+)') {
        throw 'The Android release must use the version declared by the project.'
    }
    $apkVersion = "$($Matches[1]).$($Matches[2]).$($Matches[3])"
    if (!$PSBoundParameters.ContainsKey('VersionCode')) {
        $major = [int]$Matches[1]
        $minor = [int]$Matches[2]
        $patch = [int]$Matches[3]
        if ($major -gt 2099 -or $minor -gt 999 -or $patch -gt 999) {
            throw 'Specify an Android VersionCode for this version.'
        }
        $VersionCode = $major * 1000000 + $minor * 1000 + $patch
    }
    if ($apkVersion -eq '0.65.0') {
        if (!$TitleUpdate -or $VersionCode -ne 65000) { throw 'Android 0.65 requires TU023 and versionCode 65000.' }
        $characterTool = Join-Path $root 'tools/release/character_delivery.py'
        & python $characterTool review android
        if ($LASTEXITCODE) { throw 'The Android release lacks character distribution coverage.' }
    }
    if ($apkVersion -eq '0.51.0' -and $VersionCode -le 50000) {
        throw 'The v0.51 Android versionCode must be greater than the public v0.50 versionCode.'
    }
    if (!$PSBoundParameters.ContainsKey('ReleaseChannel')) { $ReleaseChannel = 'beta' }
}
if ($VersionName) { $apkVersion = $VersionName }
if ($VersionCode -lt 1) { throw 'Invalid Android version code.' }
if ($EosBucket -and ($EosBucket -notmatch '^[A-Za-z0-9._-]{1,64}$' -or !$loginScheme)) {
    throw 'An EOS bucket needs an Android EOS client configuration.'
}
if (($ReleaseRepository -or $ReleasePublicKey) -and
    ($ReleaseRepository -notmatch '^[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+$' -or
     $ReleasePublicKey -notmatch '^[A-Fa-f0-9]{64}$')) {
    throw 'Set both the GitHub repository and its release verification key.'
}
if (-not $GameLibrary) { $GameLibrary = Join-Path $out 'ggpo-android\libssf2t_hd_remix.so' }
$workRoot = Join-Path $localOut 'ggpo-android'
$work = Join-Path $workRoot ('apk-' + [Guid]::NewGuid().ToString('N'))
$apk = if ($OutputApk) { $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($OutputApk) }
       else { Join-Path $out 'ggpo-android\ssf2t-eos-ggpo-dev.apk' }

function Invoke-BuildTool([string]$Program, [string[]]$Arguments) {
    & $Program @Arguments
    if ($LASTEXITCODE) { throw "$Program exited with status $LASTEXITCODE." }
}

$libraries = @(
    $GameLibrary,
    (Join-Path $gameBuild 'librexruntime.so'),
    (Join-Path $gameBuild 'librexgpu-xenos.so'),
    (Join-Path $ndkLlvm 'sysroot\usr\lib\aarch64-linux-android\libc++_shared.so'),
    $BridgeLibrary,
    (Join-Path $aar 'jni\arm64-v8a\libEOSSDK.so')
)
$deps = @(Get-ChildItem -LiteralPath (Join-Path $out 'eos-android-deps') -Filter '*.jar' -File | Select-Object -ExpandProperty FullName)
foreach ($file in @($libraries + $deps + $androidJar + (Join-Path $aar 'classes.jar') + (Join-Path $buildTools 'aapt2.exe'))) {
    if (-not (Test-Path -LiteralPath $file -PathType Leaf)) { throw "Required file missing: $file" }
}
if (-not $deps) { throw 'EOS AndroidX dependencies are missing from out/eos-android-deps.' }

$classes = Join-Path $work 'classes'; $dex = Join-Path $work 'dex'; $native = Join-Path $work 'native'
New-Item -ItemType Directory -Path $classes, $dex, $native -Force | Out-Null
$assetArguments = @()
if ($TitleUpdate) {
    $assets = New-Item -ItemType Directory -Path (Join-Path $work 'assets')
    Copy-Item -LiteralPath (Join-Path $root 'assets\launcher\header-art.png') -Destination (Join-Path $assets.FullName 'marquee-header.png')
    $notices = Get-Content -Raw -Encoding UTF8 -LiteralPath @(
        (Join-Path $root 'CREDITS.md'),
        (Join-Path $root 'packaging\licenses\THIRD-PARTY-LICENSES.txt'),
        (Join-Path $root 'packaging\licenses\ReXGlue-LICENSE.txt'))
    [IO.File]::WriteAllText((Join-Path $assets.FullName 'marquee-licenses.txt'), ($notices -join "`n`n"))
    [IO.File]::WriteAllLines((Join-Path $assets.FullName 'marquee.properties'), @(
        "eos.channel=$EosChannel", "eos.client=$publicClientId", "eos.bucket=$EosBucket", "eos.deployment_hash=$deploymentHash",
        "release.repository=$ReleaseRepository", "release.key=$ReleasePublicKey", "release.channel=$ReleaseChannel"))
    if ($EosChannel -eq 'live') {
        $distributionClient = [ordered]@{}
        foreach ($name in 'ProductId','SandboxId','DeploymentId','ClientId','ClientSecret') {
            $distributionClient[$name] = [string]$clientConfig.$name
        }
        [IO.File]::WriteAllText((Join-Path $assets.FullName 'eos-live-client.json'),
            ($distributionClient | ConvertTo-Json -Compress))
    }
    if ($apkVersion -eq '0.65.0') {
        & python $characterTool stage android $work
        if ($LASTEXITCODE) { throw 'Could not stage verified Android character resources.' }
    }
    $assetArguments = @('-A', $assets.FullName)
    $src = Join-Path $root 'src'
    $launcher = Join-Path $work 'libssf2t_android_launcher.so'
    $musicIncludes = Join-Path $out 'rexglue-sdk-src/thirdparty/tomlplusplus/include'
    $miniz = Join-Path $work 'music-miniz.o'
    Invoke-BuildTool (Join-Path $ndkLlvm 'bin/clang.exe') @('--target=aarch64-linux-android30','-O2','-fPIC','-c',
        (Join-Path $src 'updater/third_party/miniz/miniz.c'), '-o', $miniz)
    $nativeSources = @('character\character_packages.cpp', 'game_files.cpp', 'stfs.cpp', 'updater\sha256.cpp', 'updater\update_paths.cpp', 'updater\ed25519.cpp',
        'updater\release_signature.cpp', 'localization\ui_text.cpp', 'localization\game_text.cpp',
        'localization\pt_br_game_text.cpp', 'localization\pt_br_ui_text.cpp', 'localization\fr_fr_ui_text.cpp',
        'localization\de_de_ui_text.cpp', 'localization\es_es_ui_text.cpp', 'localization\it_it_ui_text.cpp') |
        ForEach-Object { Join-Path $src $_ }
    Invoke-BuildTool (Join-Path $ndkLlvm 'bin\clang++.exe') (@('--target=aarch64-linux-android30', '-std=c++23',
        '-O2', '-shared', '-fPIC', '-DSSF2T_REQUIRE_TITLE_UPDATE=1', '-Wl,--no-undefined',
        '-Wl,-soname,libssf2t_android_launcher.so', "-I$src", "-I$musicIncludes", $miniz, (Join-Path $packaging 'launcher_native.cpp')) +
        $nativeSources + @('-landroid', '-o', $launcher))
    $libraries += $launcher
}
$sdlJava = Join-Path $rex 'thirdparty\sdl3\android-project\app\src\main\java'
$sources = @(Get-ChildItem -LiteralPath $sdlJava -Filter '*.java' -File -Recurse | Select-Object -ExpandProperty FullName)
$sources += @(Get-ChildItem -LiteralPath $packaging -Filter '*.java' -File | Select-Object -ExpandProperty FullName)
Invoke-BuildTool (Join-Path $Jdk 'bin\javac.exe') (@('-source', '8', '-target', '8', '-Xlint:-options', '-encoding', 'UTF-8',
    '-classpath', $androidJar, '-d', $classes) + $sources)
$jar = Join-Path $work 'classes.jar'
Invoke-BuildTool (Join-Path $Jdk 'bin\jar.exe') @('--create', '--file', $jar, '-C', $classes, '.')
Invoke-BuildTool $java (@('-cp', (Join-Path $buildTools 'lib\d8.jar'), 'com.android.tools.r8.D8',
    '--min-api', '30', '--lib', $androidJar, '--output', $dex, $jar, (Join-Path $aar 'classes.jar')) + $deps)

$unsigned = Join-Path $work 'unsigned.apk'; $aligned = Join-Path $work 'aligned.apk'
$manifest = Join-Path $packaging 'AndroidManifest.xml'
$gameManifest = Get-Content -LiteralPath $manifest -Raw
$resourceArguments = @()
if ($TitleUpdate) {
    $gameManifest = $gameManifest.Replace('android:label="SSF2T HD Remix Offline"',
        'android:label="HD Remix Enhanced" android:icon="@drawable/hdremix_icon"')
    if ($EosChannel -eq 'live') { $gameManifest = $gameManifest.Replace('android:debuggable="true"', 'android:debuggable="false"') }
    $res = New-Item -ItemType Directory -Path (Join-Path $work 'drawable-nodpi')
    $icon = Join-Path $res.FullName 'hdremix_icon.png'
    Copy-Item -LiteralPath (Join-Path $root 'packaging/icons/app-icon-256.png') -Destination $icon
    Invoke-BuildTool (Join-Path $buildTools 'aapt2.exe') @('compile', '-o', $work, $icon)
    $resourceArguments = @((Join-Path $work 'drawable-nodpi_hdremix_icon.png.flat'))
    $gameManifest = $gameManifest.Replace('<uses-permission android:name="android.permission.RECORD_AUDIO" />',
        '<uses-permission android:name="android.permission.RECORD_AUDIO" /><uses-permission android:name="android.permission.REQUEST_INSTALL_PACKAGES" />')
    $gameManifest = $gameManifest.Replace('android:name=".MainActivity"', 'android:name=".MarqueeActivity"')
    $activities = @'
        <activity android:name=".MainActivity" android:exported="false"
            android:enableOnBackInvokedCallback="false"
            android:screenOrientation="sensorLandscape"
            android:configChanges="keyboard|keyboardHidden|navigation|orientation|screenSize|smallestScreenSize|screenLayout|uiMode" />
        <receiver android:name=".MarqueeUpdates$UpdateResult" android:exported="false" />
'@
    $gameManifest = $gameManifest.Replace('</application>', "$activities`n    </application>")
}
if ($loginScheme) {
    $portalActivity = @"
        <activity android:name="com.epicgames.mobile.eossdk.EOSAuthHandlerActivity"
            android:configChanges="keyboardHidden|orientation|screenSize"
            android:exported="true" android:noHistory="true">
            <intent-filter>
                <action android:name="android.intent.action.VIEW" />
                <category android:name="android.intent.category.DEFAULT" />
                <category android:name="android.intent.category.BROWSABLE" />
                <data android:scheme="eos.$loginScheme" />
            </intent-filter>
        </activity>
"@
    $queries = @'
    <queries>
        <intent>
            <action android:name="android.intent.action.VIEW" />
            <category android:name="android.intent.category.BROWSABLE" />
            <data android:scheme="https" />
        </intent>
        <intent><action android:name="android.support.customtabs.action.CustomTabsService" /></intent>
    </queries>
'@
    $gameManifest = $gameManifest.Replace('    <application', "$queries`n    <application")
    $gameManifest = $gameManifest.Replace('    </application>', "$portalActivity`n    </application>")
}
$manifest = Join-Path $work 'AndroidManifest.xml'
[System.IO.File]::WriteAllText($manifest, $gameManifest)
Invoke-BuildTool (Join-Path $buildTools 'aapt2.exe') (@('link', '-I', $androidJar,
    '--manifest', $manifest, '--replace-version', '--version-name', $apkVersion, '--version-code', "$VersionCode",
    '-o', $unsigned) + $assetArguments + $resourceArguments)
foreach ($library in $libraries) {
    Invoke-BuildTool (Join-Path $ndkLlvm 'bin\llvm-strip.exe') @('--strip-debug', '-o',
        (Join-Path $native (Split-Path -Leaf $library)), $library)
}
Add-Type -AssemblyName System.IO.Compression.FileSystem
$archive = [IO.Compression.ZipFile]::Open($unsigned, 'Update')
try {
    [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, (Join-Path $dex 'classes.dex'), 'classes.dex') | Out-Null
    foreach ($library in $libraries) {
        $leaf = Split-Path -Leaf $library
        [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, (Join-Path $native $leaf), "lib/arm64-v8a/$leaf") | Out-Null
    }
} finally { $archive.Dispose() }
Invoke-BuildTool (Join-Path $buildTools 'zipalign.exe') @('-f', '-P', '16', '4', $unsigned, $aligned)
if ($apkVersion -eq '0.65.0') {
    & python $characterTool verify android $aligned
    if ($LASTEXITCODE) { throw 'The aligned APK failed character verification.' }
}
$signer = Join-Path $buildTools 'lib\apksigner.jar'
Invoke-BuildTool $java @('-jar', $signer, 'sign', '--ks', (Join-Path $out 'apk\debug.keystore'), '--ks-key-alias', 'androiddebugkey',
    '--ks-pass', 'pass:android', '--key-pass', 'pass:android', '--out', $apk, $aligned)
Invoke-BuildTool $java @('-jar', $signer, 'verify', '--verbose', $apk)
$resolvedWork = (Resolve-Path -LiteralPath $work).Path
$resolvedWorkRoot = (Resolve-Path -LiteralPath $workRoot).Path
if ((Split-Path -Parent $resolvedWork) -ne $resolvedWorkRoot) {
    throw "Unexpected temporary packaging directory: $resolvedWork"
}
Remove-Item -LiteralPath $resolvedWork -Recurse -Force
Get-Item -LiteralPath $apk | Select-Object FullName, Length
