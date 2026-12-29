param(
    [Parameter(Mandatory)][string]$DataRoot,
    [string]$GamePackage,
    [string]$TitleUpdate,
    [string]$StageDirectory,
    [string]$ExpectedVersion,
    [switch]$AllowToolInstall,
    [switch]$ManagedSetup
)
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
. (Join-Path $PSScriptRoot 'bootstrap-tools.ps1')

function Get-LocalBuildPath([string]$Root, [string]$Relative) {
    if ($Relative -notmatch '^[a-zA-Z0-9_+./ ()-]+$' -or $Relative.StartsWith('/') -or
        $Relative -match '(^|/)\.{1,2}(/|$)|//|[. ](/|$)') { throw "Invalid kit path: $Relative" }
    $candidate = $Root
    foreach ($part in $Relative.Split('/')) {
        $candidate = Join-Path $candidate $part
        $entry = Get-Item -LiteralPath $candidate -Force -ErrorAction SilentlyContinue
        if ($entry -and ($entry.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
            throw "Link in the build cache or kit: $Relative"
        }
    }
    return $candidate
}

function Write-AtomicText([string]$Path, [string]$Text) {
    $temp = "$Path.new"
    [IO.File]::WriteAllText($temp, $Text, [Text.UTF8Encoding]::new($false))
    if ([IO.File]::Exists($Path)) { [IO.File]::Replace($temp, $Path, [NullString]::Value) }
    else { [IO.File]::Move($temp, $Path) }
}

# Older standalone clients stage only the runtime. Pin the exact delta in the new
# runtime and consume it on first launch, after the player has accepted the update.
function Set-LauncherRefresh([string]$Source, [string]$Work, [string]$Kit, $Catalog) {
    if (!$StageDirectory -or $ManagedSetup -or $env:RECOMPLAUNCHER -or $env:RECOMPLAUNCHER_DATA) { return }
    $parent = (Get-CimInstance -ClassName Win32_Process -Filter "ProcessId=$PID" -Property ParentProcessId).ParentProcessId
    $program = (Get-Process -Id $parent -ErrorAction Stop).Path
    if ([IO.Path]::GetFileName($program) -ne 'HDRemixEnhanced.exe') { return }
    $dir = Split-Path -LiteralPath $program
    if ($dir -match '[\r\n]' -or $dir.StartsWith('\\') -or $dir -eq $Kit) { return }
    $baseline = [ordered]@{
        'build-kit.json' = '0791c71596284196756ca5a7f1028bfd971c0ed06560706efc8069492566d76b'
        'build-local.ps1' = 'ef8b8b327b8f84956a7d444ea25b9aa2a7d1f39ca951bae28914774f98f96961'
        'recomplauncher.json' = '18ea306540e283f510bf23e4c26a254e8da7d97765fd3cc8e8daca348883d3d5'
        'ssf2t-setup.exe' = 'df7b3c614d684e6aff94014b1992c3db6a7ac453ae7e48b6d0503fc78ce5fba8'
        'HDRemixEnhanced.exe' = 'fa7cac05156f79866d1bff50fa827345ebf193a19a49fbb24faa3ec7ea6ccb92'
    }
    if ((Get-FileHash -LiteralPath $program).Hash -eq '63e94dc0df4fed51b45f5b31fa2db5c8d4c81438ca71a78a1d8d1e0a2639eafc') {
        $baseline = [ordered]@{
            'build-kit.json' = 'e16af69d515e3fbb2c4c41d22950576296e7cd17aed593a5a04bcab72247e013'
            'build-local.ps1' = '5769df5fad1804e5b4317238c0cd944a0b6d02431e7dcc6f098dbc300f81ded7'
            'recomplauncher.json' = 'd64b8c104cc55756d46cf7e00f0d7525f23d325136550b3eb127761a2f602421'
            'ssf2t-setup.exe' = 'df7b3c614d684e6aff94014b1992c3db6a7ac453ae7e48b6d0503fc78ce5fba8'
            'HDRemixEnhanced.exe' = '63e94dc0df4fed51b45f5b31fa2db5c8d4c81438ca71a78a1d8d1e0a2639eafc'
        }
    }
    elseif ((Get-FileHash -LiteralPath $program).Hash -eq '3322919e2abb7d2cc8a7f20380bc1f4efc8d91747b6ca4984eeb5a45102e4f2c') {
        # The signed v0.65 bootstrap also needs the current launcher and its
        # runtime DLL. Only this exact published installation may be refreshed.
        $baseline = [ordered]@{
            'build-kit.json' = 'bdb4d53eb47c5733142e45f70d2bfa970a8196d340302f4ec15577c21cc4fa19'
            'build-local.ps1' = '54635efd296dff16a7f6d3557429239a88ecc8efea5d5a4dda734d41ce38c370'
            'recomplauncher.json' = '0bd9ea8129a7d04929d19b60845bb11593b3bd52d6f7a74a2439770e845dd0c0'
            'ssf2t-setup.exe' = '1577e534b50593d0dd2b436c3788d25f6e0695bc74f2f7a71b77a534b70239b9'
            'HDRemixEnhanced.exe' = '3322919e2abb7d2cc8a7f20380bc1f4efc8d91747b6ca4984eeb5a45102e4f2c'
            'rexruntime.dll' = '75690b50a470be50481aab7344ca2e2ce10b2881bdff1733101f1631259e5141'
        }
    }
    foreach ($item in $baseline.Keys) {
        $file = Get-LocalBuildPath $dir $item
        if (![IO.File]::Exists($file) -or (Get-FileHash -LiteralPath $file).Hash -ne $baseline[$item]) { return }
    }
    $prior = @{}
    foreach ($row in (Get-Content -LiteralPath (Join-Path $dir 'build-kit.json') -Raw | ConvertFrom-Json).files) {
        $prior[$row.path] = $row.sha256
    }
    $delta = [ordered]@{}
    foreach ($row in $Catalog.files) {
        if ($prior[$row.path] -eq $row.sha256) { continue }
        $key = "source/$($row.path)"
        $delta[$key] = if ($prior.ContainsKey($row.path)) { $prior[$row.path] } else { '0' * 64 }
    }
    # Keep the repair source with the installed launcher after a signed update.
    # Never replace an existing file owned by the player in the old kit.
    $delivery = Get-LocalBuildPath $Kit 'assets/characters'
    if ([IO.Directory]::Exists($delivery)) {
        . (Get-LocalBuildPath $Source 'tools/character-packages.ps1')
        $table = Get-LocalBuildPath $Source 'src/character/character_packages.h'
        $items = @(Get-CharacterPackages $table)
        if ($items.Count -ne 16 -or @(Test-CharacterPackages $delivery $items).Count) {
            throw 'Invalid character data in the signed update.'
        }
        foreach ($entry in $items) {
            $key = "assets/characters/$($entry.File)"
            if (!(Test-Path -LiteralPath (Get-LocalBuildPath $dir $key))) { $delta[$key] = '0' * 64 }
        }
    }
    foreach ($item in $baseline.Keys) { $delta[$item] = $baseline[$item] }
    $records = @($dir)
    foreach ($item in $delta.Keys) {
        $hash = (Get-FileHash -LiteralPath (Get-LocalBuildPath $Kit $item)).Hash.ToLowerInvariant()
        $records += "$($delta[$item].ToLowerInvariant()) $hash $item"
    }
    $text = ($records -join "`n") + "`n"
    $sha = [Security.Cryptography.SHA256]::Create()
    try { $pin = [BitConverter]::ToString($sha.ComputeHash([Text.Encoding]::UTF8.GetBytes($text))).Replace('-','').ToLowerInvariant() }
    finally { $sha.Dispose() }
    $folder = Get-LocalBuildPath $Work "bootstrap-$pin"
    [void][IO.Directory]::CreateDirectory($folder)
    $i = 0
    foreach ($item in $delta.Keys) {
        $dst = Get-LocalBuildPath $folder "$i"
        $src = Get-LocalBuildPath $Kit $item
        if (![IO.File]::Exists($dst)) { [IO.File]::Copy($src, $dst) }
        if ((Get-FileHash -LiteralPath $dst).Hash -ne (Get-FileHash -LiteralPath $src).Hash) { throw 'Incomplete launcher update.' }
        ++$i
    }
    $plan = Get-LocalBuildPath $folder 'plan'
    if (![IO.File]::Exists($plan)) {
        $bytes = [Text.Encoding]::UTF8.GetBytes($text)
        $stream = [IO.File]::Open($plan, 'CreateNew', 'Write', 'None')
        try { $stream.Write($bytes,0,$bytes.Length) } finally { $stream.Dispose() }
    }
    if ((Get-FileHash -LiteralPath $plan).Hash -ne $pin) { throw 'Launcher update plan mismatch.' }
    $header = Get-LocalBuildPath $Source 'src/bootstrap_pin.h'
    $new = "$header.$([guid]::NewGuid().ToString('N'))"
    [IO.File]::WriteAllText($new, "#define HDREMIX_BOOTSTRAP_PIN `"$pin`"`n", [Text.UTF8Encoding]::new($false))
    [IO.File]::Replace($new, $header, [NullString]::Value)
}

function Sync-LocalBuildSource([string]$Kit, [string]$Work, $Catalog) {
    $list = Join-Path $Work 'files.json'
    $previous = if ([IO.File]::Exists($list)) { [IO.File]::ReadAllText($list) | ConvertFrom-Json }
    $names = [Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
    foreach ($row in $Catalog.files) {
        if ($row.sha256 -notmatch '^[a-f0-9]{64}$' -or -not $names.Add($row.path)) { throw 'Invalid kit inventory.' }
        [void](Get-LocalBuildPath (Join-Path $Kit 'source') $row.path)
    }
    # Record paths before writing them. A later kit can remove abandoned files even after a mid-sync interruption.
    $pending = @(@($previous) + @($names) | Where-Object { $_ } | Sort-Object -Unique)
    Write-AtomicText $list (ConvertTo-Json -InputObject $pending -Compress)
    foreach ($row in $Catalog.files) {
        $from = Get-LocalBuildPath (Join-Path $Kit 'source') $row.path
        $to = Get-LocalBuildPath (Join-Path $Work 'source') $row.path
        if (-not [IO.File]::Exists($from) -or (Get-FileHash -LiteralPath $from).Hash -ne $row.sha256) {
            throw "Source kit checksum mismatch: $($row.path)"
        }
        if ([IO.File]::Exists($to) -and (Get-FileHash -LiteralPath $to).Hash -eq $row.sha256) { continue }
        New-Item -ItemType Directory -Force (Split-Path -Parent $to) | Out-Null
        $temp = "$to.sync"
        [IO.File]::Copy($from, $temp, $true)
        # ZIP timestamps may predate the installed object. Ninja needs to see changed inputs as fresh.
        [IO.File]::SetLastWriteTimeUtc($temp, [DateTime]::UtcNow)
        if ([IO.File]::Exists($to)) { [IO.File]::Replace($temp, $to, [NullString]::Value) }
        else { [IO.File]::Move($temp, $to) }
    }
    foreach ($old in $previous) {
        if ($names.Contains($old)) { continue }
        $obsolete = Get-LocalBuildPath (Join-Path $Work 'source') $old
        if (![IO.File]::Exists($obsolete)) { continue }
        # Keep the verified legacy kit's installer available to the new dependency cache.
        if ($old -eq 'eos/EpicOnlineServicesInstaller.exe' -and $names.Contains('eos/redistributable.json')) {
            $cached = Get-LocalBuildPath $Work 'EpicOnlineServicesInstaller.exe'
            if (![IO.File]::Exists($cached)) {
                [IO.File]::Move($obsolete, $cached)
                continue
            }
        }
        [IO.File]::Delete($obsolete)
    }
    $inventory = ConvertTo-Json -InputObject @($names | Sort-Object) -Compress
    Write-AtomicText $list $inventory
}

function Invoke-LocalBuildCommand([string]$Program, [string[]]$Arguments, [string]$ProgressKind = 'None') {
    $old = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    try {
        & $Program @Arguments 2>&1 | ForEach-Object {
            $line = "$_"
            if ($transcript) { $transcript.WriteLine($line) }
            if ($ProgressKind -eq 'Game' -and $line -match '^progress ([\d.]+) (.+)$') {
                $value = [double]::Parse($Matches[1], [Globalization.CultureInfo]::InvariantCulture)
                Write-BuildProgress (0.04 + 0.065 * $value) $Matches[2]
                return
            }
            if ($ProgressKind -eq 'Compile' -and $line -match '^\[(\d+)/(\d+)\]' -and [int]$Matches[2] -gt 0) {
                $percent = [int]$Matches[1] / [int]$Matches[2]
                Write-BuildProgress (0.48 + 0.43 * $percent) 'Compiling HD Remix Enhanced'
            }
            Write-Host $line
        }
        $code = $LASTEXITCODE
    } finally { $ErrorActionPreference = $old }
    if ($code) { throw "$([IO.Path]::GetFileName($Program)) exited with code $code." }
}

function Test-LocalBuild([string]$Executable, [string]$GameDir, [string]$Version) {
    $identity = (Get-Item -LiteralPath $Executable).VersionInfo
    if ($identity.ProductName -ne 'HD Remix Enhanced' -or $identity.ProductVersion -ne $Version) {
        throw 'The locally built executable has an unexpected identity.'
    }
    $start = [Diagnostics.ProcessStartInfo]::new($Executable)
    $start.Arguments = Quote-BuildArgument "--game_data_root=$GameDir"
    $start.WorkingDirectory = Split-Path -Parent $Executable
    $start.UseShellExecute = $false
    $start.CreateNoWindow = $true
    $start.EnvironmentVariables['HDREMIX_VERIFY_LOCAL_BUILD'] = '1'
    $start.EnvironmentVariables['Path'] = "$env:SystemRoot\System32;$env:SystemRoot"
    $probe = [Diagnostics.Process]::Start($start)
    try {
        if (-not $probe.WaitForExit(20000)) {
            $probe.Kill()
            throw 'The executable validation did not respond.'
        }
        if ($probe.ExitCode) { throw "The executable could not load the validated TU023 installation ($($probe.ExitCode))." }
    } finally { $probe.Dispose() }
}

$kit = $PSScriptRoot
$DataRoot = [IO.Path]::GetFullPath($DataRoot).TrimEnd('\', '/')
if ($DataRoot.Length -le [IO.Path]::GetPathRoot($DataRoot).Length) { throw 'Choose an installation directory.' }
$catalog = Get-Content -LiteralPath (Join-Path $kit 'build-kit.json') -Raw | ConvertFrom-Json
if ($catalog.format -ne 1 -or
    $catalog.version -notmatch '^(?<core>\d+\.\d+\.\d+)(?:-(?<channel>beta|rc|dev)(?:[0-9]+|\.[0-9]+(?:\.[0-9]+)*)?)?$' -or
    -not $catalog.files -or
    ($ExpectedVersion -and $ExpectedVersion -ne $catalog.version)) { throw 'The source kit version is invalid.' }
$coreVersion = $Matches.core
$updateChannel = switch ($Matches.channel) { 'dev' { 'dev' } { $_ -in 'beta','rc' } { 'beta' } default { 'stable' } }
if ($catalog.version -in '0.50.0','0.51.0','0.52.0','0.53.0','0.54.0','0.55.0','0.60.0','0.60.1','0.61.0','0.62.0','0.63.0','0.63.1','0.64.0','0.65.0','0.70.0') { $updateChannel = 'beta' }
$work = Get-LocalBuildPath $DataRoot 'build-cache'
New-Item -ItemType Directory -Path $work -Force | Out-Null
$lock = [IO.File]::Open((Get-LocalBuildPath $work 'build.lock'), 'OpenOrCreate', 'ReadWrite', 'None')
$ownedStage = $null
try {
    # Older launchers remove their temporary logs on failure. Keep a local build transcript.
    $diagnostic = Get-LocalBuildPath $work 'last-build.log'
    $transcript = if ($env:HDREMIX_NO_LOG_FILES -eq '1') {
        [IO.StreamWriter]::new([IO.Stream]::Null)
    } else {
        [IO.StreamWriter]::new($diagnostic, $false, [Text.UTF8Encoding]::new($false))
    }
    $transcript.AutoFlush = $true
    $drive = [IO.DriveInfo]::new([IO.Path]::GetPathRoot($DataRoot))
    $transcript.WriteLine("Windows build $([Environment]::OSVersion.Version), x64=$([Environment]::Is64BitOperatingSystem), free bytes=$($drive.AvailableFreeSpace), kit=$($catalog.version)")
    if (![Environment]::Is64BitOperatingSystem) { throw 'HD Remix Enhanced requires Windows x64.' }
    if ($drive.AvailableFreeSpace -lt 256MB) { throw 'Insufficient disk space. Free space on the installation drive and retry.' }
    if ($DataRoot.Length -gt 110) { Write-Host 'Long installation path. If extraction fails, choose a shorter folder near the drive root.' }
    Write-BuildProgress 0.04 'Validating your original game and Title Update'
    $setupArgs = @("--install=$DataRoot")
    if ($GamePackage) { $setupArgs += "--game=$GamePackage" }
    if (-not $TitleUpdate -and $catalog.title_update) {
        $installed = Join-Path $DataRoot 'game/default.xexp'
        $tu023 = 'a2e8e66b482c5d3a0d3a5d3f67a3cecb7a12ce1f6189196694fd3e765910606c'
        $installedMatches = (Test-Path -LiteralPath $installed -PathType Leaf) -and
            (Get-FileHash -LiteralPath $installed).Hash -eq $tu023
        if (-not $installedMatches) {
            $provider = $catalog.title_update
            $uri = [Uri]::new([string]$provider.url, [UriKind]::Absolute)
            if ($uri.Scheme -ne 'https' -or $uri.UserInfo -or $provider.sha256 -notmatch '^[a-f0-9]{64}$') {
                throw 'The authorized Title Update entry is invalid.'
            }
            $TitleUpdate = Get-PinnedArchive $work 'authorized-tu023.stfs' $uri.AbsoluteUri $provider.sha256
        }
    }
    if ($TitleUpdate) { $setupArgs += "--title-update=$TitleUpdate" }
    Invoke-LocalBuildCommand (Join-Path $kit 'ssf2t-setup.exe') $setupArgs 'Game'

    Write-BuildProgress 0.11 'Verifying port sources and build dependencies'
    Sync-LocalBuildSource $kit $work $catalog
    $source = Join-Path $work 'source'
    Set-LauncherRefresh $source $work $kit $catalog
    $game = Join-Path $DataRoot 'game'
    $cmakeBuild = Join-Path $work 'cmake'
    $tools = Get-LocalBuildTools (Join-Path $work 'tools') -AllowInstall:$AllowToolInstall
    $transcript.WriteLine("MSVC $env:VCToolsVersion / Windows SDK $env:WindowsSDKVersion / LLVM 20.1.8")
    $ps = Join-Path $PSHOME 'powershell.exe'
    $sdk = Join-Path $source 'tools/rexglue/win-amd64'
    $generator = (Get-FileHash -LiteralPath (Join-Path $sdk 'bin/rexglue.exe')).Hash
    $generatorStamp = Join-Path $work 'generator.sha256'
    $codegenArgs = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File',
        (Join-Path $source 'tools/codegen.ps1'), '-GameDirectory', $game, '-RequireTitleUpdate')
    if (-not [IO.File]::Exists($generatorStamp) -or [IO.File]::ReadAllText($generatorStamp) -ne $generator) {
        $codegenArgs += '-Force'
    }
    Write-BuildProgress 0.32 'Generating recompiled code from your game'
    Invoke-LocalBuildCommand $ps $codegenArgs
    Write-AtomicText $generatorStamp $generator
    Write-BuildProgress 0.46 'Configuring the incremental build'
    $ggpo = Join-Path $source 'dependencies/ggpo/lib/cmake/GGPO'
    $buildSuffix = "$($env:VCToolsVersion.Trim())-$($env:WindowsSDKVersion.TrimEnd('\'))"
    $cmakeBuild = Get-LocalBuildPath $work "cmake-$buildSuffix"
    # A relocated data directory cannot reuse CMake's absolute paths.
    $cache = Get-LocalBuildPath $cmakeBuild 'CMakeCache.txt'
    $configureOptions = @()
    if ([IO.File]::Exists($cache)) {
        $entries = @{}
        foreach ($line in [IO.File]::ReadLines($cache)) {
            if ($line -match '^(CMAKE_(?:CACHEFILE_DIR|HOME_DIRECTORY|GENERATOR|CXX_COMPILER)):[^=]+=(.*)$') {
                $entries[$Matches[1]] = $Matches[2].Replace('/', '\')
            }
        }
        if ($entries.CMAKE_CACHEFILE_DIR -ne $cmakeBuild.Replace('/', '\') -or
            $entries.CMAKE_HOME_DIRECTORY -ne $source.Replace('/', '\') -or
            $entries.CMAKE_GENERATOR -ne 'Ninja' -or $entries.CMAKE_CXX_COMPILER -ne $tools.Clang.Replace('/', '\')) {
            Write-Host 'Refreshing incompatible CMake configuration (keeping game, tools and generated code).'
            $configureOptions = @('--fresh')
        }
    }
    $eos = Join-Path $source 'eos'
    $liveClient = Join-Path $eos 'eos-live-client.json'
    $eosChannel = if ([IO.File]::Exists($liveClient)) { 'live' } else { 'dev' }
    $eosConfig = if ($eosChannel -eq 'live') { $liveClient } else { '' }
    Invoke-LocalBuildCommand $tools.CMake ($configureOptions + @('-S', $source, '-B', $cmakeBuild, '-G', 'Ninja',
        "-DCMAKE_C_COMPILER=$((Join-Path (Split-Path -Parent $tools.Clang) 'clang.exe'))",
        "-DCMAKE_CXX_COMPILER=$($tools.Clang)", "-DCMAKE_MAKE_PROGRAM=$($tools.Ninja)",
        '-DCMAKE_BUILD_TYPE=Release', '-DCMAKE_CXX_FLAGS_RELEASE=-O2 -DNDEBUG', '-DCMAKE_C_FLAGS_RELEASE=-O2 -DNDEBUG',
        '-DSSF2T_TITLE_UPDATE_IMAGE=ON', '-DSSF2T_REQUIRE_TITLE_UPDATE=ON', '-DSSF2T_GGPO_SYNCTEST=ON',
        "-DGGPO_DIR=$ggpo", '-DSSF2T_USE_RECORDED_RUNTIME_COMPILER=ON',
        "-DSSF2T_RELEASE_KIT=$(if ($catalog.release_sdk -eq $true) { 'ON' } else { 'OFF' })", "-DSSF2T_WINDOWS_POWERSHELL=$ps",
        "-DSSF2T_UPDATE_CHANNEL=$updateChannel", "-DSSF2T_EOS_CHANNEL=$eosChannel", "-DSSF2T_EOS_CONFIG_LIVE=$eosConfig"))
    $jobs = [Math]::Max(1, [Math]::Min(8, [Environment]::ProcessorCount))
    Invoke-LocalBuildCommand $tools.CMake @('--build', $cmakeBuild, '--parallel', "$jobs", '--target', 'ssf2t_hd_remix') 'Compile'

    Write-BuildProgress 0.93 'Validating and staging the new executable'
    $id = [guid]::NewGuid().ToString('N')
    $runtime = Get-LocalBuildPath $DataRoot 'runtime'
    $install = -not $StageDirectory
    if ($install) { $StageDirectory = Join-Path $runtime "$id-preparing" }
    if (Test-Path -LiteralPath $StageDirectory) { throw 'The new runtime staging folder already exists.' }
    [void][IO.Directory]::CreateDirectory((Join-Path $StageDirectory 'assets/launcher'))
    $ownedStage = $StageDirectory
    [void][IO.Directory]::CreateDirectory((Join-Path $StageDirectory 'licenses'))
    foreach ($file in 'ssf2t_hd_remix.exe','ssf2t_hd_remix.toml','trg-updater.exe','rexruntime.dll','rexgpu-xenos.dll') {
        Copy-Item -LiteralPath (Join-Path $cmakeBuild $file) -Destination $StageDirectory
    }
    foreach ($file in 'rexruntime.dll','rexgpu-xenos.dll') {
        if ((Get-FileHash -LiteralPath (Join-Path $StageDirectory $file)).Hash -ne (Get-FileHash -LiteralPath (Join-Path $sdk "bin/$file")).Hash) {
            throw "The build staged an unexpected $file."
        }
    }
    # Use the redistributable from the player's installed toolset. The source kit carries no MSVC binaries.
    $redist = Get-ChildItem -LiteralPath (Join-Path $env:VCToolsRedistDir 'x64') -Directory -Filter 'Microsoft.VC*.CRT' |
        Select-Object -First 1
    if (-not $redist) { throw 'The x64 Visual C++ runtime is missing from Build Tools.' }
    foreach ($file in 'msvcp140.dll','msvcp140_1.dll','msvcp140_2.dll','msvcp140_atomic_wait.dll',
                      'msvcp140_codecvt_ids.dll','vcruntime140.dll','vcruntime140_1.dll','concrt140.dll') {
        Copy-Item -LiteralPath (Join-Path $redist.FullName $file) -Destination $StageDirectory
    }
    if ([IO.File]::Exists((Join-Path $eos 'ssf2t-eos-bridge.dll'))) {
        $bridge = New-Item -ItemType Directory -Path (Join-Path $StageDirectory 'eos')
        foreach ($file in 'ssf2t-eos-bridge.dll','EOSSDK-Win64-Shipping.dll') {
            Copy-Item -LiteralPath (Join-Path $eos $file) -Destination $bridge.FullName
        }
        $audio = Join-Path $eos 'xaudio2_9redist.dll'
        if ([IO.File]::Exists($audio)) { Copy-Item -LiteralPath $audio -Destination $bridge.FullName }
        foreach ($file in 'EOSBootstrapper.exe','EOSBootstrapper.ini') {
            $item = Join-Path $eos $file
            if ([IO.File]::Exists($item)) { Copy-Item -LiteralPath $item -Destination $StageDirectory }
        }
    }
    if ($eosChannel -eq 'live' -and $install -and !$ManagedSetup) {
        Invoke-LocalBuildCommand $ps @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File',
            (Join-Path $source 'tools/prepare-eos-runtime.ps1'), '-EosConfig', $liveClient, '-Destination', $eos,
            '-BuildCache', $work, '-DownloadHelper', (Join-Path $kit 'bootstrap-tools.ps1'))
    }
    Copy-Item -LiteralPath (Join-Path $cmakeBuild 'assets/launcher/header-art.png') -Destination (Join-Path $StageDirectory 'assets/launcher')
    Copy-Item -LiteralPath (Join-Path $source 'LICENSE'),(Join-Path $source 'CREDITS.md') -Destination $StageDirectory
    Copy-Item -LiteralPath (Join-Path $source 'packaging/licenses/ReXGlue-LICENSE.txt'),
        (Join-Path $source 'packaging/licenses/THIRD-PARTY-LICENSES.txt') -Destination (Join-Path $StageDirectory 'licenses')
    Write-AtomicText (Join-Path $StageDirectory 'hdremix-local-build') "$($catalog.version)`n"
    Test-LocalBuild (Join-Path $StageDirectory 'ssf2t_hd_remix.exe') $game $coreVersion
    $canonicalStage = (Get-Item -LiteralPath $StageDirectory).FullName
    $sums = Get-ChildItem -LiteralPath $StageDirectory -Recurse -File | Sort-Object FullName | ForEach-Object {
        "$((Get-FileHash -LiteralPath $_.FullName).Hash.ToLowerInvariant())  $($_.FullName.Substring($canonicalStage.Length + 1).Replace('\','/'))"
    }
    Write-AtomicText (Join-Path $StageDirectory 'install-manifest.sha256') (($sums -join "`n") + "`n")
    if ($install) {
        [IO.Directory]::Move($StageDirectory, (Join-Path $runtime $id))
        Write-AtomicText (Join-Path $runtime "$($catalog.version).ready") $id
        Write-AtomicText (Join-Path $runtime 'active') $id
    }
    $ownedStage = $null
    # The expanded tools have been verified and used. Keep those and the incremental build.
    foreach ($archive in 'llvm-20.1.8.tar.xz','cmake-3.31.8.zip','ninja-1.13.2.zip') {
        try {
            $file = Get-LocalBuildPath $work "tools/$archive"
            if ([IO.File]::Exists($file)) { [IO.File]::Delete($file) }
        } catch { $transcript.WriteLine("Could not reclaim $archive.") }
    }
    # The signed redistributable is recoverable through the pinned installer on repair.
    if ($install -and !$ManagedSetup -and $eosChannel -eq 'live') {
        try {
            $file = Get-LocalBuildPath $work 'EpicOnlineServicesInstaller.exe'
            if ([IO.File]::Exists($file) -and (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash -eq
                '702e2e143af2d973712f44a7381663edb45aa58f15331fe42e4c09c1655295a4') {
                [IO.File]::Delete($file)
            }
        } catch { $transcript.WriteLine('Could not reclaim the verified installer.') }
    }
    Write-BuildProgress 1.0 'Build ready'
} catch {
    $failure = $_.Exception.Message
    if ($transcript) { $transcript.WriteLine($failure) }
    if ($env:HDREMIX_NO_LOG_FILES -eq '1') { Write-Host "Build failed. $failure" }
    else { Write-Host "Build failed. See build-cache/last-build.log. $failure" }
    exit 1
} finally {
    if ($ownedStage -and (Test-Path -LiteralPath $ownedStage -PathType Container)) {
        $entry = Get-Item -LiteralPath $ownedStage -Force
        if (!($entry.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
            Remove-Item -LiteralPath $ownedStage -Recurse -Force -ErrorAction SilentlyContinue
        }
    }
    if ($transcript) { $transcript.Dispose() }
    $lock.Dispose()
}
