param(
    [string]$Serial,
    [string]$GameFiles,
    [ValidateRange(1, 60)][int]$CaptureSeconds = 20
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$adb = Join-Path $root 'out\toolchain\android-sdk\platform-tools\adb.exe'
$apk = Join-Path $root 'out\apk\ssf2t-base013-debug.apk'
if (-not $GameFiles) {
    $GameFiles = Join-Path (Split-Path -Parent $root) 'phase0-v0.4.0\game\extracted'
}
$package = 'org.ssf2t.hdremix.dev'
$deviceGames = "/sdcard/Android/data/$package/files/game"
$evidence = Join-Path $root 'out\android-first-boot'
$log = Join-Path $evidence 'logcat.txt'
$screenshot = Join-Path $evidence 'launch.png'

function Invoke-Device([string[]]$Arguments) {
    & $adb -s $Serial @Arguments
    if ($LASTEXITCODE) { throw "ADB $($Arguments[0]) failed with status $LASTEXITCODE." }
}

if (-not $Serial) {
    $devices = @(& $adb devices | ForEach-Object {
        if ($_ -match '^(\S+)\s+device\s*$') { $Matches[1] }
    })
    if ($devices.Count -ne 1) {
        throw 'ADB needs one authorized device. If multiple devices are connected, pass -Serial.'
    }
    $Serial = $devices[0]
}
$abis = (Invoke-Device @('shell', 'getprop', 'ro.product.cpu.abilist')).Trim() -split ','
if ('arm64-v8a' -notin $abis) { throw "Device $Serial does not support arm64-v8a." }

foreach ($file in 'default.xex', 'flog_x360.fpg') {
    if (-not (Test-Path -LiteralPath (Join-Path $GameFiles $file) -PathType Leaf)) {
        throw "Base013 game file is missing: $file"
    }
}
Invoke-Device @('install', '-r', $apk)
Invoke-Device @('shell', 'mkdir', '-p', $deviceGames)
# Install each staged file as the app UID so Android's scoped storage cannot hide it.
Invoke-Device @('shell', 'run-as', $package, 'mkdir', '-p', 'files/game')
foreach ($file in 'default.xex', 'flog_x360.fpg') {
    Invoke-Device @('push', (Join-Path $GameFiles $file), "$deviceGames/$file")
    Invoke-Device @('shell', 'run-as', $package, 'cp', "$deviceGames/$file", "files/game/$file")
}

New-Item -ItemType Directory -Path $evidence -Force | Out-Null
Invoke-Device @('shell', 'am', 'force-stop', $package)
$since = (Invoke-Device @('shell', "date '+%m-%d %H:%M:%S.000'")).Trim()
Invoke-Device @('shell', 'am', 'start', '-W', '-n', "$package/.MainActivity")
Start-Sleep -Seconds $CaptureSeconds
Invoke-Device @(
    'logcat', '-d', '-T', $since, '-v', 'threadtime', '-s',
    'SSF2T:V', 'ReXGlue:V', 'SDL:V', 'AndroidRuntime:E', 'DEBUG:F', 'linker:W', 'libc:F'
) | Set-Content -LiteralPath $log -Encoding UTF8

$deviceScreenshot = '/data/local/tmp/ssf2t-base013-launch.png'
Invoke-Device @('shell', 'screencap', '-p', $deviceScreenshot)
Invoke-Device @('pull', $deviceScreenshot, $screenshot)
Get-Item -LiteralPath $log, $screenshot | Select-Object FullName, Length
