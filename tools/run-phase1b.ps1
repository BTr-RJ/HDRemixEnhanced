param([switch]$BuildOnly, [switch]$SyncTest, [switch]$ReuseBuild, [switch]$Loopback, [string]$ResultDirectory,
      [switch]$EosP2P, [string]$EosSdkDir, [ValidateSet('Direct', 'Relay')][string]$EosRoute, [switch]$EosLobby,
      [switch]$EosCasual, [ValidateSet('Private', 'Casual')][string]$EosMenu, [switch]$MenuPadFiles, [switch]$MenuAutoplay,
      [ValidateSet('Normal', 'Dispute', 'Disconnect')][string]$EosRanked, [switch]$RankedVerifyOnly, [switch]$RankedMenu,
      [switch]$RankedTrace)

$ErrorActionPreference = 'Stop'
if ($RankedMenu) {
    if ($EosRanked -or $RankedVerifyOnly -or $MenuAutoplay) { throw '-RankedMenu prepares the normal menus. Use it independently of ranked diagnostics.' }
    $EosRanked = 'Normal'
}
if ($RankedVerifyOnly -and -not $EosRanked) { throw '-RankedVerifyOnly requires -EosRanked.' }
if ($RankedTrace -and -not $RankedMenu) { throw '-RankedTrace requires -RankedMenu.' }
if ($EosRanked) {
    if (-not $EosP2P -or ($EosMenu -and $EosMenu -ne 'Casual')) { throw '-EosRanked requires -EosP2P and uses the search flow.' }
    $EosMenu = 'Casual'
    if (-not $RankedMenu) {
        $MenuPadFiles = $true
        $MenuAutoplay = $true
    }
}
if (([int][bool]$Loopback + [int][bool]$SyncTest + [int][bool]$EosP2P) -gt 1) {
    throw 'Choose one of -Loopback, -SyncTest or -EosP2P.'
}
if ($EosRoute -and -not $EosP2P) { throw '-EosRoute requires -EosP2P.' }
if ($EosLobby -and $EosCasual) { throw 'Choose one of -EosLobby or -EosCasual.' }
if ($EosMenu -and (-not $EosP2P -or $EosLobby -or $EosCasual -or ($EosRoute -and -not $RankedMenu))) {
    throw '-EosMenu requires -EosP2P. A forced menu route requires -RankedMenu.'
}
if ($MenuPadFiles -and -not $EosMenu) { throw '-MenuPadFiles requires -EosMenu.' }
if ($MenuAutoplay -and ($EosMenu -ne 'Casual' -or -not $MenuPadFiles)) { throw '-MenuAutoplay requires -EosMenu Casual -MenuPadFiles.' }
$withLobby = $EosLobby -or $EosCasual
if ($withLobby -and -not $EosP2P) { throw '-EosLobby and -EosCasual require -EosP2P.' }
$expectedEosRoute = $EosRoute.ToLowerInvariant()
$peerTest = $Loopback -or $EosP2P
$withGgpo = $SyncTest -or $peerTest
$root = Split-Path $PSScriptRoot
$base = Join-Path (Split-Path $root) 'phase0-v0.4.0'
$build = Join-Path $base 'build'
$output = Join-Path $root 'out\phase1b-release'
$exe = Join-Path $output 'ssf2t_hd_remix.exe'
$game = Join-Path $base 'game\extracted'
$bridgeBuild = Join-Path $root 'out\phase3a-eos-bridge'
$bridgeExe = Join-Path $bridgeBuild 'eos-p2p-bridge.exe'

if ($EosP2P -and -not $BuildOnly) {
    $configPath = Join-Path $root 'out\eos-phase3a.local.json'
    if (-not (Test-Path -LiteralPath $configPath -PathType Leaf)) {
        throw 'Missing out\eos-phase3a.local.json. Use tools\eos-phase3a.example.json and two Dev Auth sandbox users.'
    }
    try { $eos = Get-Content -LiteralPath $configPath -Raw | ConvertFrom-Json }
    catch { throw 'Invalid JSON in out\eos-phase3a.local.json.' }
    foreach ($name in 'ProductId','SandboxId','DeploymentId','ClientId','ClientSecret','DevAuthAddress') {
        $value = $eos.$name
        if ($value -isnot [string] -or [string]::IsNullOrWhiteSpace($value)) { throw "Missing EOS config field $name." }
    }
    if ($eos.DevAuthCredentials -isnot [array] -or $eos.DevAuthCredentials.Count -ne 2 -or
        $eos.DevAuthCredentials[0] -ceq $eos.DevAuthCredentials[1]) {
        throw 'EOS config needs two distinct DevAuthCredentials.'
    }
    foreach ($name in $eos.DevAuthCredentials) {
        if ($name -isnot [string] -or [string]::IsNullOrWhiteSpace($name)) { throw 'Empty EOS Dev Auth credential name.' }
    }
    if ($null -ne $eos.ProvisionMissingUsers -and $eos.ProvisionMissingUsers -isnot [bool]) {
        throw 'ProvisionMissingUsers must be a JSON boolean.'
    }
    if ($expectedEosRoute -and $eos.ProvisionMissingUsers) {
        throw '-EosRoute requires two existing sandbox users. Set ProvisionMissingUsers to false.'
    }
    if (($withLobby -or $EosMenu) -and $eos.ProvisionMissingUsers) {
        throw 'EOS lobby tests require two existing sandbox users. Set ProvisionMissingUsers to false.'
    }
    if ($EosRanked -and -not $RankedVerifyOnly) {
        $rankedConfig = Join-Path $root 'out\eos-ranked.local.json'
        if (-not (Test-Path -LiteralPath $rankedConfig -PathType Leaf)) {
            throw 'Missing out\eos-ranked.local.json (dedicated EOS Dev ClientId and ClientSecret).'
        }
        try { $ranked = Get-Content -LiteralPath $rankedConfig -Raw | ConvertFrom-Json }
        catch { throw 'Invalid JSON in out\eos-ranked.local.json.' }
        foreach ($name in 'ClientId','ClientSecret','SandboxId','DeploymentId') {
            if ($ranked.$name -isnot [string] -or [string]::IsNullOrWhiteSpace($ranked.$name)) { throw "Missing ranked EOS field $name." }
        }
        if ($ranked.ClientId -ceq $eos.ClientId -or $ranked.SandboxId -cne $eos.SandboxId -or $ranked.DeploymentId -cne $eos.DeploymentId) {
            throw 'Ranked requires a separate trusted client in the configured EOS Dev sandbox and deployment.'
        }
    }
}

if ($EosP2P -and -not $ReuseBuild) {
    if (-not $EosSdkDir) { $EosSdkDir = $env:SSF2T_EOS_SDK_DIR }
    if (-not $EosSdkDir -and $eos) { $EosSdkDir = $eos.SdkDir }
    if (-not $EosSdkDir) { throw 'Set -EosSdkDir to the Windows x64 EOS C SDK directory containing Include, Lib and Bin.' }
    $EosSdkDir = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($EosSdkDir)
    foreach ($required in 'Include\eos_sdk.h','Include\eos_p2p.h','Lib\EOSSDK-Win64-Shipping.lib','Bin\EOSSDK-Win64-Shipping.dll') {
        if (-not (Test-Path -LiteralPath (Join-Path $EosSdkDir $required) -PathType Leaf)) {
            throw "EOS SDK missing $required. Point -EosSdkDir to the Windows x64 C SDK root."
        }
    }
}

function Build-GgpoSdk([string]$CMake, [string]$Ninja) {
    $revision = 'c8e1dbb5c40e92d56b5c5c86b1a4e9da8835847e'
    $source = Join-Path $root 'out\ggpo-next-v0.7.0'
    $sdkBuild = Join-Path $root 'out\ggpo-next-build'
    $install = Join-Path $root 'out\ggpo-next-sdk'
    $git = (Get-Command git.exe -ErrorAction SilentlyContinue).Source
    if (-not $git) { $git = (Get-Item (Join-Path (Split-Path $CMake) '..\..\..\git\cmd\git.exe')).FullName }
    if (-not (Test-Path -LiteralPath $source)) {
        & $git clone --quiet --branch v0.7.0 --depth 1 https://github.com/irregularthanis/ggpo-next.git $source
        if ($LASTEXITCODE) { throw 'Could not fetch GGPO-Next v0.7.0.' }
    }
    if ((& $git -C $source rev-parse HEAD) -ne $revision -or
        (& $git -C $source rev-parse 'v0.7.0^{commit}') -ne $revision) {
        throw 'Expected GGPO-Next v0.7.0 at the pinned commit.'
    }
    & $git -C $source diff --quiet HEAD --
    if ($LASTEXITCODE) { throw 'The pinned GGPO-Next checkout has local tracked changes.' }

    # MSVC's /GL objects are not native COFF and cannot be linked by the game's lld-link.
    $coff = Join-Path $root 'out\ggpo-next-native-coff.cmake'
    Set-Content -LiteralPath $coff -Value 'cmake_language(DEFER CALL target_compile_options GGPO_static PRIVATE /GL-)' -Encoding Ascii
    & $CMake -S $source -B $sdkBuild -G Ninja "-DCMAKE_MAKE_PROGRAM:FILEPATH=$Ninja" `
        "-DCMAKE_PROJECT_INCLUDE:FILEPATH=$coff" -DCMAKE_BUILD_TYPE=Release `
        -DBUILD_SHARED_LIBS=OFF -DBUILD_TESTING=OFF -DGGPO_BUILD_VECTORWAR=OFF | Out-Host
    if ($LASTEXITCODE) { throw 'GGPO-Next SDK configure failed.' }
    & $CMake --build $sdkBuild --target GGPO_static --parallel 6 | Out-Host
    if ($LASTEXITCODE) { throw 'GGPO-Next SDK build failed.' }
    & $CMake --install $sdkBuild --prefix $install | Out-Host
    if ($LASTEXITCODE) { throw 'GGPO-Next SDK install failed.' }
    Write-Host "GGPO-Next v0.7.0 $revision"
    return $install
}

function Build-Phase1b {
    $cache = ConvertFrom-StringData ((Get-Content (Join-Path $build 'CMakeCache.txt') |
        Where-Object { $_ -match '^CMAKE_(CXX_COMPILER|MAKE_PROGRAM|BUILD_TYPE|COMMAND):|^SSF2T_TITLE_UPDATE_IMAGE:' } |
        ForEach-Object { $_ -replace '\\', '\\' }) -join "`n")
    if ($cache['CMAKE_BUILD_TYPE:STRING'] -ne 'Release' -or $cache['SSF2T_TITLE_UPDATE_IMAGE:STRING'] -ne 'OFF') {
        throw 'Expected the Phase 1A Release Base013 build.'
    }
    $compiler = $cache['CMAKE_CXX_COMPILER:STRING']
    $ninja = $cache['CMAKE_MAKE_PROGRAM:FILEPATH']
    $vsDevCmd = (Get-Item (Join-Path $base 'out\vs-env\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat')).FullName
    foreach ($line in (cmd.exe /d /c "`"$vsDevCmd`" -arch=x64 -host_arch=x64 -no_logo >nul && set")) {
        if ($line -match '^([^=]+)=(.*)$') {
            Set-Item -LiteralPath "Env:$($Matches[1])" -Value $Matches[2]
        }
    }
    if (-not $env:VCToolsVersion) { throw 'Could not initialize the Phase 1A compiler environment.' }
    if ($withGgpo) { $ggpo = Build-GgpoSdk $cache['CMAKE_COMMAND:INTERNAL'] $ninja }
    if ($EosP2P) {
        New-Item -ItemType Directory -Path $bridgeBuild -Force | Out-Null
        & $compiler -std=c++20 -O2 -Wall -Wextra -Werror -DNOMINMAX -DWIN32_LEAN_AND_MEAN `
            -isystem (Join-Path $EosSdkDir 'Include') (Join-Path $PSScriptRoot 'eos-p2p-bridge.cpp') `
            -I (Join-Path $root 'src') (Join-Path $root 'src\updater\json.cpp') `
            (Join-Path $EosSdkDir 'Lib\EOSSDK-Win64-Shipping.lib') -lws2_32 -lwinhttp -fuse-ld=lld -o $bridgeExe
        if ($LASTEXITCODE) { throw 'EOS P2P bridge build failed.' }
        Copy-Item -LiteralPath (Join-Path $EosSdkDir 'Bin\EOSSDK-Win64-Shipping.dll') -Destination $bridgeBuild -Force
        & $bridgeExe --self-test
        if ($LASTEXITCODE) { throw 'EOS bridge local datagram self-test failed.' }
    }

    New-Item -ItemType Directory -Path $output -Force | Out-Null
    $ltoCache = Join-Path $output 'lto-cache'
    if (-not (Test-Path -LiteralPath $ltoCache)) {
        Copy-Item -LiteralPath (Join-Path $build 'lto-cache') -Destination $ltoCache -Recurse
    }
    $objPaths = @{}
    foreach ($source in 'netplay_hook.cpp', 'player_match_hook.cpp', 'online_runtime.cpp', 'online_menu.cpp', 'online_menu_hook.cpp', 'netplay/session.cpp', 'character/akuma.cpp') {
        $target = "CMakeFiles/ssf2t_hd_remix.dir/src/$source.obj"
        $object = Join-Path $output ([IO.Path]::GetFileName($source) + '.obj')
        $command = & $ninja -C $build -t commands -s $target
        if ($LASTEXITCODE -or -not $command) { throw "Could not read the Phase 1A compile command for $source." }
        $objPaths[$target] = $object
        $original = (Join-Path $base "src\$source").Replace('\', '/')
        $replacement = (Join-Path $root "src\$source").Replace('\', '/')
        $command = $command.Replace($original, $replacement).Replace($target, $object.Replace('\', '/'))
        $command = $command.Replace('-I' + $base.Replace('\', '/') + '/src ', '-I' + $root.Replace('\', '/') + '/src ')
        if ($withGgpo -and $source -eq 'netplay_hook.cpp') {
            $command += ' -DSSF2T_GGPO_SYNCTEST=1 -isystem "' + (Join-Path $ggpo 'include').Replace('\', '/') + '"'
        }
        $deps = $target.Replace('/', '\') + '.d'
        $command = $command.Replace($deps, "$object.d")
        $batch = Join-Path $output 'compile.cmd'
        Set-Content -LiteralPath $batch -Value "@echo off`r`n$command" -Encoding Ascii
        & $batch
        if ($LASTEXITCODE) { throw "Phase 1B compile failed for $source ($LASTEXITCODE)." }
    }

    $link = & $ninja -C $build -t compdb -x CXX_EXECUTABLE_LINKER__ssf2t_hd_remix_Release |
        Out-String | ConvertFrom-Json
    if ($LASTEXITCODE -or $link.output -ne 'ssf2t_hd_remix.exe' -or
        $link.command -notmatch '^.*?&& \S+ (.*?) && C:') {
        throw 'Could not read the Phase 1A link command.'
    }
    $arguments = $Matches[1].Replace('\', '/')
    foreach ($target in $objPaths.Keys) {
        $arguments = $arguments.Replace($target, ('"' + $objPaths[$target].Replace('\', '/') + '"'))
    }
    $arguments = $arguments.Replace((Join-Path $build 'lto-cache').Replace('\', '/'), $ltoCache.Replace('\', '/'))
    $arguments = $arguments.Replace('-o ssf2t_hd_remix.exe', ('-o "' + $exe.Replace('\', '/') + '"'))
    $arguments = $arguments.Replace('/implib:ssf2t_hd_remix.lib', ('"/implib:' + (Join-Path $output 'ssf2t_hd_remix.lib').Replace('\', '/') + '"'))
    $arguments = $arguments.Replace('/pdb:ssf2t_hd_remix.pdb', ('"/pdb:' + (Join-Path $output 'ssf2t_hd_remix.pdb').Replace('\', '/') + '"'))
    if ($withGgpo) { $arguments += ' "' + (Join-Path $ggpo 'lib\libGGPO.lib').Replace('\', '/') + '" -lwinmm' }
    $response = Join-Path $output 'link.rsp'
    Set-Content -LiteralPath $response -Value $arguments -Encoding Ascii
    Push-Location -LiteralPath $build
    try {
        & $compiler "@$response"
        if ($LASTEXITCODE) { throw "Phase 1B link failed ($LASTEXITCODE)." }
    } finally { Pop-Location }
    foreach ($name in 'rexruntime.dll', 'rexgpu-xenos.dll', 'ssf2t_hd_remix.toml', 'assets') {
        Copy-Item -LiteralPath (Join-Path $build $name) -Destination $output -Recurse -Force
    }
}

if (-not $ReuseBuild) { Build-Phase1b }
if (-not (Test-Path -LiteralPath $exe)) { throw "Build missing at $exe." }
if ($EosP2P -and -not (Test-Path -LiteralPath $bridgeExe -PathType Leaf)) { throw 'EOS bridge build missing.' }
if ($BuildOnly) { return }

$phase = if ($RankedTrace -and $expectedEosRoute) { "phase5c-$expectedEosRoute" } elseif ($RankedTrace) { 'phase5c' }
         elseif ($RankedMenu) { 'phase5b' } elseif ($EosRanked) { 'phase5a-' + $EosRanked.ToLowerInvariant() } elseif ($EosMenu) { 'phase4c-' + $EosMenu.ToLowerInvariant() } elseif ($EosCasual) { 'phase4b' } elseif ($EosLobby) { 'phase4a' }
         elseif ($expectedEosRoute) { "phase3b-$expectedEosRoute" } elseif ($EosP2P) { 'phase3a' }
         elseif ($Loopback) { 'phase2b' } elseif ($SyncTest) { 'phase2a' } else { 'phase1b' }
$session = if ($ResultDirectory) { $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($ResultDirectory) }
           else { Join-Path $root ('out\' + $phase + '-' + (Get-Date -Format 'yyyyMMdd-HHmmss-fff')) }
if (Test-Path -LiteralPath $session) { throw "Result directory already exists at $session." }
if ($peerTest) {
    New-Item -ItemType Directory -Path $session | Out-Null
    if (-not $EosMenu) {
        $reference = Join-Path $session 'offline'
        $referenceLog = Join-Path $session 'offline.log'
        & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $PSCommandPath -ReuseBuild -ResultDirectory $reference > $referenceLog
        if ($LASTEXITCODE) { throw "Could not validate the offline reference. See $referenceLog." }
    }

    $allocated = @()
    try {
        $allocated += [Net.Sockets.UdpClient]::new(0)
        $allocated += [Net.Sockets.UdpClient]::new(0)
        if ($EosP2P) {
            $allocated += [Net.Sockets.UdpClient]::new(0)
            $allocated += [Net.Sockets.UdpClient]::new(0)
        }
        if ($EosMenu) { for ($i = 0; $i -lt 4; $i++) { $allocated += [Net.Sockets.UdpClient]::new(0) } }
        $ports = @($allocated | ForEach-Object { $_.Client.LocalEndPoint.Port })
    } finally { foreach ($socket in $allocated) { $socket.Dispose() } }
    if (-not $EosMenu) { Write-Output "Offline reference validated | loopback ports $($ports -join '/')" }
}
$runs = @('A', 'B' | ForEach-Object { Join-Path $session $_ })
$processes = @()
$bridges = @()
$developerBefore = $env:SSF2T_DEVELOPER
$phaseBefore = $env:SSF2T_PHASE1B_DIR
$menuControlBefore = $env:SSF2T_EOS_MENU_CONTROL
$menuPortBefore = $env:SSF2T_EOS_MENU_PORT
$menuPadBefore = $env:SSF2T_EOS_MENU_PAD
$ggpoPortBefore = $env:SSF2T_EOS_GGPO_PORT
$ggpoBridgeBefore = $env:SSF2T_EOS_GGPO_BRIDGE
$rankedMenuBefore = $env:SSF2T_EOS_RANKED_MENU
$rankedUiBefore = $env:SSF2T_EOS_RANKED_UI
$rankedTraceBefore = $env:SSF2T_EOS_RANKED_TRACE
$rankedProcess = $null
$rankedPort = ''
$rankedLock = $null
$menuSequence = 0

function Assert-EosBridgesRunning {
    for ($i = 0; $i -lt $bridges.Count; $i++) {
        if (-not $bridges[$i].HasExited) { continue }
        $log = Join-Path $runs[$i] 'eos\eos.log'
        $last = if (Test-Path -LiteralPath $log) {
            Select-String -LiteralPath $log -Pattern '^error=' | Select-Object -Last 1 -ExpandProperty Line
        }
        throw "EOS bridge P$($i + 1) exited with $($bridges[$i].ExitCode) | $last"
    }
}

function Start-EosBridge([int]$Side, [string]$SocketName) {
    $own = Join-Path $runs[$Side] 'eos'
    $remote = Join-Path $runs[1 - $Side] 'eos'
    New-Item -ItemType Directory -Path $own -Force | Out-Null
    $info = [Diagnostics.ProcessStartInfo]::new($bridgeExe)
    $info.UseShellExecute = $false
    $info.CreateNoWindow = $true
    $info.Arguments = "$($ports[2 + $Side]) $($ports[$Side]) `"$own`" `"$remote`" $SocketName"
    $info.WorkingDirectory = $bridgeBuild
    $info.EnvironmentVariables['SSF2T_EOS_PRODUCT_ID'] = $eos.ProductId
    $info.EnvironmentVariables['SSF2T_EOS_SANDBOX_ID'] = $eos.SandboxId
    $info.EnvironmentVariables['SSF2T_EOS_DEPLOYMENT_ID'] = $eos.DeploymentId
    $info.EnvironmentVariables['SSF2T_EOS_CLIENT_ID'] = $eos.ClientId
    $info.EnvironmentVariables['SSF2T_EOS_CLIENT_SECRET'] = $eos.ClientSecret
    $info.EnvironmentVariables['SSF2T_EOS_DEV_AUTH_ADDRESS'] = $eos.DevAuthAddress
    $info.EnvironmentVariables['SSF2T_EOS_DEV_AUTH_CREDENTIAL'] = $eos.DevAuthCredentials[$Side]
    $info.EnvironmentVariables['SSF2T_EOS_PROVISION_MISSING_USERS'] = if ($eos.ProvisionMissingUsers) { '1' } else { '0' }
    $info.EnvironmentVariables['SSF2T_EOS_ROUTE'] = $expectedEosRoute
    $info.EnvironmentVariables['SSF2T_EOS_LOBBY_ROLE'] = if ($withLobby -or $EosMenu) { @('owner', 'guest')[$Side] } else { '' }
    $info.EnvironmentVariables['SSF2T_EOS_CASUAL'] = if ($EosCasual) { '1' } else { '0' }
    $info.EnvironmentVariables['SSF2T_EOS_MENU'] = $EosMenu.ToLowerInvariant()
    $info.EnvironmentVariables['SSF2T_EOS_RANKED_PORT'] = $rankedPort
    $info.EnvironmentVariables['SSF2T_EOS_RANKED_UI'] = if ($RankedMenu) { '1' } else { '0' }
    $info.EnvironmentVariables['SSF2T_EOS_RANKED_DISPUTE'] = if ($EosRanked -eq 'Dispute') { '1' } else { '0' }
    $info.EnvironmentVariables['SSF2T_EOS_RANKED_VERIFY_ONLY'] = if ($RankedVerifyOnly) { '1' } else { '0' }
    if ($EosMenu) {
        $info.EnvironmentVariables['SSF2T_EOS_GGPO_PORT'] = [string]$ports[4 + $Side]
        $info.EnvironmentVariables['SSF2T_EOS_GGPO_BRIDGE'] = [string]$ports[6 + $Side]
    }
    try { return [Diagnostics.Process]::Start($info) }
    catch { throw "Could not start the EOS bridge for P$($Side + 1)." }
}

function Start-RankedService {
    $portFile = Join-Path $session 'ranked-port'
    $js = Join-Path $root 'server\ssf2t-lobby\local\ranked-server.js'
    $db = if ($RankedVerifyOnly) { Join-Path $session 'ranked-verify.sqlite' } else { Join-Path $root 'out\ranked-dev.sqlite' }
    try { $script:rankedLock = [IO.File]::Open("$db.lock", 'OpenOrCreate', 'ReadWrite', 'None') }
    catch { throw 'The local Dev ranked database is already in use.' }
    $info = [Diagnostics.ProcessStartInfo]::new((Get-Command node.exe).Source)
    $info.UseShellExecute = $false
    $info.CreateNoWindow = $true
    $info.RedirectStandardInput = $true
    $info.Arguments = "`"$js`" `"$bridgeExe`" `"$db`" `"$portFile`""
    $info.EnvironmentVariables['SSF2T_EOS_PRODUCT_ID'] = $eos.ProductId
    $info.EnvironmentVariables['SSF2T_EOS_SANDBOX_ID'] = $eos.SandboxId
    $info.EnvironmentVariables['SSF2T_EOS_DEPLOYMENT_ID'] = $eos.DeploymentId
    $info.EnvironmentVariables['SSF2T_EOS_RANKED_GAME_CLIENT'] = $eos.ClientId
    $info.EnvironmentVariables['SSF2T_EOS_RANKED_CLIENT_ID'] = if ($RankedVerifyOnly) { $eos.ClientId } else { $ranked.ClientId }
    $info.EnvironmentVariables['SSF2T_EOS_RANKED_CLIENT_SECRET'] = if ($RankedVerifyOnly) { $eos.ClientSecret } else { $ranked.ClientSecret }
    $info.EnvironmentVariables['SSF2T_EOS_RANKED_VERIFY_ONLY'] = if ($RankedVerifyOnly) { '1' } else { '0' }
    $script:rankedProcess = [Diagnostics.Process]::Start($info)
    $deadline = [DateTime]::UtcNow.AddSeconds(15)
    while (-not (Test-Path -LiteralPath $portFile)) {
        if ($rankedProcess.HasExited -or [DateTime]::UtcNow -gt $deadline) { throw 'Ranked EOS service did not start.' }
        Start-Sleep -Milliseconds 100
    }
    $script:rankedPort = (Get-Content -LiteralPath $portFile -Raw).Trim()
}

function Wait-PhaseLog([string]$Pattern, [int]$Seconds) {
    $timer = [Diagnostics.Stopwatch]::StartNew()
    do {
        Assert-EosBridgesRunning
        $ready = $true
        for ($i = 0; $i -lt $runs.Count; $i++) {
            $log = Join-Path $runs[$i] 'determinism.log'
            if ((Test-Path -LiteralPath $log) -and (Select-String -LiteralPath $log -Pattern '\[error\].*phase(1b|2a|2b)' -Quiet)) {
                throw (Select-String -LiteralPath $log -Pattern '\[error\].*phase(1b|2a|2b)' | Select-Object -First 1).Line
            }
            if ($processes[$i].HasExited) { throw "PID $($processes[$i].Id) exited. See $log." }
            if (-not (Test-Path -LiteralPath $log) -or -not (Select-String -LiteralPath $log -Pattern $Pattern -Quiet)) {
                $ready = $false
            }
        }
        if ($ready) { return }
        Start-Sleep -Milliseconds 250
    } while ($timer.Elapsed.TotalSeconds -lt $Seconds)
    throw "Timed out waiting for '$Pattern'. See $session."
}

function Set-MenuPads([string]$Buttons, [int[]]$Sides = @(0, 1)) {
    $script:menuSequence++
    foreach ($side in $Sides) {
        $pad = Join-Path $runs[$side] 'menu.txt'
        for ($attempt = 1; ; $attempt++) {
            try {
                [IO.File]::WriteAllText($pad, "$menuSequence $Buttons`r`n", [Text.Encoding]::ASCII)
                break
            } catch {
                if ($attempt -ge 10 -or $_.Exception.GetBaseException() -isnot [IO.IOException]) { throw }
                Start-Sleep -Milliseconds 15
            }
        }
    }
}

function Send-MenuPads([string]$Buttons, [int]$After = 650, [int[]]$Sides = @(0, 1)) {
    Set-MenuPads $Buttons $Sides
    Start-Sleep -Milliseconds 180
    Set-MenuPads '0 0' $Sides
    if ($After) { Start-Sleep -Milliseconds $After }
}

function Wait-RankedResult([string]$Pattern, [int[]]$Sides, [int]$Seconds = 90) {
    $deadline = [DateTime]::UtcNow.AddSeconds($Seconds)
    do {
        if ($rankedProcess.HasExited) { throw 'Ranked EOS service exited.' }
        $results = @()
        foreach ($side in $Sides) {
            $eosLog = Join-Path $runs[$side] 'eos\eos.log'
            $results += Select-String -LiteralPath $eosLog -Pattern $Pattern | Select-Object -First 1
        }
        if ($results.Count -eq $Sides.Count) {
            if (@($results.Line | Select-Object -Unique).Count -ne 1) { throw 'Ranked clients reported different results.' }
            $results | ForEach-Object { Write-Output $_.Line }
            return
        }
        Start-Sleep -Milliseconds 250
    } while ([DateTime]::UtcNow -lt $deadline)
    throw "Ranked result '$Pattern' was not observed. See $session."
}

function Run-MenuAutoplay {
    Wait-PhaseLog 'skip intro: startup presentation bypassed guest=base013' 60
    Start-Sleep -Seconds 3
    Send-MenuPads '10 0' 1200
    Send-MenuPads '2 0'
    Send-MenuPads '1000 0'
    Wait-PhaseLog 'multiplayer menu enter guest=base013' 10
    Send-MenuPads '2 0'
    Send-MenuPads '1000 0' 1200
    Send-MenuPads '2 0' 650 @(0)
    Send-MenuPads '1000 0' 850 @(0)
    Send-MenuPads '2 0' 650 @(0)
    Send-MenuPads '8 0' 650 @(0)  # Infinite timer, so Results follows a KO.
    Send-MenuPads '2 0' 650 @(0)
    Send-MenuPads '4 0' 650 @(0)  # One round.
    Send-MenuPads '1000 0' 7000 @(0)
    if ($EosRanked) {
        $probe = Join-Path $runs[1] 'eos\ranked-probe'
        New-Item -ItemType File -Path $probe -Force | Out-Null
        $deadline = [DateTime]::UtcNow.AddSeconds(30)
        while (-not (Test-Path -LiteralPath "$probe-ready")) {
            Assert-EosBridgesRunning
            if ([DateTime]::UtcNow -gt $deadline) { throw 'Ranked lobby filter probes timed out.' }
            Start-Sleep -Milliseconds 150
        }
    }
    Send-MenuPads '1000 0' 1000 @(1)
    Wait-PhaseLog 'GameLobby players value=2' 50
    Send-MenuPads '1000 0' 2500 @(0)
    Send-MenuPads '2 0' 650 @(1)
    Send-MenuPads '1000 0' 7500
    Wait-PhaseLog 'EOS GGPO fight synchronized' 30
    if ($EosRanked -eq 'Disconnect') {
        New-Item -ItemType File -Path (Join-Path $runs[1] 'eos\stop') -Force | Out-Null
        Wait-RankedResult '^ranked report status=interrupted$' @(1)
        if (-not $bridges[1].WaitForExit(8000) -or
            -not (Select-String -LiteralPath (Join-Path $runs[1] 'eos\eos.log') -Pattern '^connection=closed$' -Quiet)) {
            throw 'EOS transport closure was not observed for the interrupted match.'
        }
        return
    }
    $hostLog = Join-Path $runs[0] 'determinism.log'
    for ($i = 0; $i -lt 180; $i++) {
        if (Select-String -LiteralPath $hostLog -Pattern 'EOS GGPO fight closed' -Quiet) { break }
        Set-MenuPads '8 0' @(0)
        Start-Sleep -Milliseconds 255
        $attack = if ($i % 2) { '4008 0' } else { '8008 0' }
        Send-MenuPads $attack 0 @(0)
    }
    Wait-PhaseLog 'EOS GGPO fight closed .*checksums=[1-9][0-9]* mismatches=0' 20
    Wait-PhaseLog 'fight telemetry end started=true completed=true winner=p1' 10
    if ($EosRanked) {
        $expected = if ($EosRanked -eq 'Dispute') { 'disputed' } else { 'scored' }
        Wait-RankedResult "^ranked final status=$expected( |$)" @(0, 1)
        if ($EosRanked -eq 'Normal' -and -not $RankedVerifyOnly) {
            foreach ($run in $runs) {
                Select-String -LiteralPath (Join-Path $run 'eos\eos.log') -Pattern '^ranked eos_stats ' |
                    Select-Object -Last 1 -ExpandProperty Line
            }
        }
    } else {
        Send-MenuPads '1000 0' 2000
        Send-MenuPads '1000 0' 2500 @(0)
        Send-MenuPads '1000 0' 7500
        Wait-PhaseLog 'netplay takeover begin .*fight=1 guest=base013' 30
        Write-Output 'Casual reached Results, checksums matched, and rematch synchronized.'
    }
}

try {
    $env:SSF2T_DEVELOPER = '1'
    $env:SSF2T_EOS_RANKED_MENU = if ($EosRanked -or $RankedMenu) { '1' } else { $null }
    $env:SSF2T_EOS_RANKED_UI = if ($RankedMenu) { '1' } else { $null }
    $env:SSF2T_EOS_RANKED_TRACE = if ($RankedTrace) { '1' } else { $null }
    if ($EosRanked) { Start-RankedService }
    if ($EosP2P) {
        $socketName = 'SSF2T' + [Guid]::NewGuid().ToString('N').Substring(0, 24)
        $bridges += Start-EosBridge 0 $socketName
        $bridges += Start-EosBridge 1 $socketName
        $readyMarker = if ($EosMenu) { 'eos\menu-auth-ready' } elseif ($withLobby) { 'eos\delayed-ready' } else { 'eos\ready' }
        $timer = [Diagnostics.Stopwatch]::StartNew()
        do {
            Assert-EosBridgesRunning
            if ((Test-Path -LiteralPath (Join-Path $runs[0] $readyMarker)) -and
                (Test-Path -LiteralPath (Join-Path $runs[1] $readyMarker))) { break }
            if ($timer.Elapsed.TotalSeconds -gt 150) { throw "EOS P2P readiness timed out. See bridge logs in $session." }
            Start-Sleep -Milliseconds 200
        } while ($true)
    }
    foreach ($run in $runs) {
        $profile = Join-Path $run 'user_data'
        New-Item -ItemType Directory -Path $profile -Force | Out-Null
        Set-Content -LiteralPath (Join-Path $run 'menu.txt') -Value '0 0 0' -Encoding Ascii
        $env:SSF2T_PHASE1B_DIR = $run
        $arguments = @(
            "--game_data_root=`"$game`""
            "--user_data_root=`"$profile`""
            "--log_file=`"$(Join-Path $run 'determinism.log')`""
            '--ssf2t_skip_launcher=true'
            '--ssf2t_skip_intro=true'
            '--ssf2t_online_enabled=false'
            '--ssf2t_netplay_role=off'
            '--ssf2t_netplay_determinism_test=true'
            '--ssf2t_infinite_time=true'
        )
        $workingDirectory = $output
        if ($EosMenu) {
            $arguments = @($arguments | Where-Object { $_ -notmatch '^--ssf2t_(online_enabled|netplay_determinism_test|infinite_time)=' })
            $arguments += '--ssf2t_online_enabled=true'
            $env:SSF2T_EOS_MENU_CONTROL = Join-Path $run 'eos'
            $env:SSF2T_EOS_MENU_PORT = [string]$ports[$processes.Count]
            $env:SSF2T_EOS_MENU_PAD = if ($MenuPadFiles) { Join-Path $run 'menu.txt' } else { $null }
            $env:SSF2T_EOS_GGPO_PORT = [string]$ports[4 + $processes.Count]
            $env:SSF2T_EOS_GGPO_BRIDGE = [string]$ports[6 + $processes.Count]
        } elseif ($peerTest) {
            $side = $processes.Count
            $arguments += "--ssf2t_ggpo_loopback_player=$($side + 1)"
            $arguments += "--ssf2t_ggpo_loopback_port=$($ports[$side])"
            $peerPort = if ($EosP2P) { $ports[2 + $side] } else { $ports[1 - $side] }
            $arguments += "--ssf2t_ggpo_loopback_peer_port=$peerPort"
            New-Item -ItemType Directory -Path (Join-Path $run 'delayed') | Out-Null
            if ($EosP2P) { $arguments += '--ssf2t_ggpo_eos_bridge=true' }
            else { New-Item -ItemType Directory -Path (Join-Path $run 'direct') | Out-Null }
            if ($withLobby) {
                $arguments += '--ssf2t_ggpo_eos_lobby=true'
                New-Item -ItemType Directory -Path (Join-Path $run 'reopened') | Out-Null
            }
        } elseif ($SyncTest) {
            $depth = @(1, 6)[$processes.Count]
            $arguments += "--ssf2t_ggpo_synctest_depth=$depth"
            $workingDirectory = $run  # Upstream SyncTest writes synclogs relative to the process directory.
        }
        $window = if ($EosMenu) { 'Normal' } else { 'Hidden' }
        $processes += Start-Process -FilePath $exe -WorkingDirectory $workingDirectory -ArgumentList $arguments -WindowStyle $window -PassThru
    }
    Write-Output "PIDs $($processes.Id -join '/') | $session"
    if ($EosMenu) {
        if ($MenuAutoplay) {
            Run-MenuAutoplay
            return
        }
        while (-not ($processes | Where-Object HasExited)) {
            Assert-EosBridgesRunning
            Start-Sleep -Milliseconds 200
        }
        return
    }
    Wait-PhaseLog 'skip intro: startup presentation bypassed guest=base013' 60
    Start-Sleep -Seconds 2
    Send-MenuPads '10 0' 1200  # Start
    Send-MenuPads '2 0'        # Multiplayer
    Send-MenuPads '1000 0'     # Select Multiplayer
    Wait-PhaseLog 'multiplayer menu enter guest=base013' 10
    Send-MenuPads '1000 0'     # Local Match
    Send-MenuPads '1000 0'     # HD Remix
    Send-MenuPads '0 1000'     # P2 joins the lobby
    Send-MenuPads '1000 0'     # Start Game. The guest-frame script selects Ryu, Ken and Japan.
    if ($withLobby) { Wait-PhaseLog 'phase4a complete frames=241 sessions=2 reopened=1' 195 }
    elseif ($EosP2P) { Wait-PhaseLog 'phase3a complete frames=241 sessions=1' 120 }
    elseif ($Loopback) { Wait-PhaseLog 'phase2b complete frames=241 sessions=2 reopened=1' 90 }
    else { Wait-PhaseLog 'phase1b complete frames=241' 45 }
} finally {
    $env:SSF2T_DEVELOPER = $developerBefore
    $env:SSF2T_PHASE1B_DIR = $phaseBefore
    $env:SSF2T_EOS_MENU_CONTROL = $menuControlBefore
    $env:SSF2T_EOS_MENU_PORT = $menuPortBefore
    $env:SSF2T_EOS_MENU_PAD = $menuPadBefore
    $env:SSF2T_EOS_GGPO_PORT = $ggpoPortBefore
    $env:SSF2T_EOS_GGPO_BRIDGE = $ggpoBridgeBefore
    $env:SSF2T_EOS_RANKED_MENU = $rankedMenuBefore
    $env:SSF2T_EOS_RANKED_UI = $rankedUiBefore
    $env:SSF2T_EOS_RANKED_TRACE = $rankedTraceBefore
    if ($EosRanked -and $bridges.Count -eq 2 -and -not $bridges[1].HasExited) {
        # Let the guest leave while the owner's EOS lobby still exists.
        New-Item -ItemType File -Path (Join-Path $runs[1] 'eos\stop') -Force | Out-Null
        if (-not $bridges[1].WaitForExit(12000)) { Stop-Process -Id $bridges[1].Id }
    }
    for ($i = 0; $i -lt $bridges.Count; $i++) {
        if (-not $bridges[$i].HasExited) {
            New-Item -ItemType File -Path (Join-Path $runs[$i] 'eos\stop') -Force | Out-Null
        }
    }
    foreach ($bridge in $bridges) {
        if (-not $bridge.WaitForExit(5000)) { Stop-Process -Id $bridge.Id }
    }
    if ($rankedProcess -and -not $rankedProcess.HasExited) {
        $rankedProcess.StandardInput.Close()
        if (-not $rankedProcess.WaitForExit(8000)) { $rankedProcess.Kill() }
    }
    if ($rankedLock) { $rankedLock.Dispose() }
    foreach ($process in $processes) {
        if (-not $process.HasExited) {
            $null = $process.CloseMainWindow()
            if (-not $process.WaitForExit(2000)) { Stop-Process -Id $process.Id }
        }
    }
}

Add-Type -TypeDefinition @'
using System;
using System.IO;

public static class Phase1bStates {
    public static int FirstDifference(string pathA, string pathB, int expectedLength) {
        byte[] a = File.ReadAllBytes(pathA), b = File.ReadAllBytes(pathB);
        if (a.Length != expectedLength || b.Length != expectedLength)
            throw new InvalidDataException("Incomplete phase 1B snapshots.");
        for (int i = 0; i < a.Length; ++i)
            if (a[i] != b[i]) return i;
        return -1;
    }
}
'@
$describeStateOffset = {
    param([int]$Byte)
    switch ($Byte) {
        { $_ -lt 0x10000 } { 'arena+0x{0:X}' -f $_; break }
        { $_ -lt 0x39A00 } { 'globals+0x{0:X} (@{1:X8})' -f ($_ - 0x10000), (0x83E0E2C8L + $_ - 0x10000); break }
        { $_ -lt 0x39C70 } { 'input_table+0x{0:X}' -f ($_ - 0x39A00); break }
        { $_ -lt 0x39CB0 } { 'input_ring+0x{0:X}' -f ($_ - 0x39C70); break }
        { $_ -lt 0x39D34 } { 'rng+0x{0:X}' -f ($_ - 0x39CB0); break }
        { $_ -lt 0x39D44 } { 'side_order+0x{0:X}' -f ($_ - 0x39D34); break }
        { $_ -lt 0x39D48 } { 'previous_input+0x{0:X}' -f ($_ - 0x39D44); break }
        default { 'host+0x{0:X}' -f ($_ - 0x39D48) }
    }
}
if ($peerTest) {
    $baseline = Join-Path $reference 'A\states.bin'
    $frameCount = 241
    $length = (Get-Item -LiteralPath $baseline).Length
    if ($length % $frameCount) { throw 'Offline reference has an invalid snapshot length.' }
    $stateSize = [int]($length / $frameCount)
    $scenarios = if ($withLobby) { 'delayed', 'reopened' } elseif ($EosP2P) { 'delayed' } else { 'direct', 'delayed' }
    foreach ($scenario in $scenarios) {
        $paths = @($runs | ForEach-Object { Join-Path $_ "$scenario\states.bin" })
        for ($i = 0; $i -lt $paths.Count; $i++) {
            $offset = [Phase1bStates]::FirstDifference($baseline, $paths[$i], $length)
            if ($offset -ge 0) {
                $frame = [int][Math]::Floor($offset / $stateSize)
                $region = & $describeStateOffset ($offset % $stateSize)
                throw "$scenario P$($i + 1) first divergence from offline at frame $frame $region. See $session."
            }
            Select-String -LiteralPath (Join-Path $runs[$i] 'determinism.log') `
                -Pattern "phase2b $scenario P$($i + 1) (first restore=|saves=|frame=\d+ predicted|releasing input)" |
                ForEach-Object { $_.Line -replace '^.*phase2b ', '' }
        }
        Write-Output "$scenario frames 0-240 match byte-for-byte between peers and offline, including fade at 57."
    }
    if ($EosP2P) {
        for ($i = 0; $i -lt $bridges.Count; $i++) {
            $log = Join-Path $runs[$i] 'eos\eos.log'
            $routes = @(Select-String -LiteralPath $log -Pattern '^route=(direct|relay)$' | ForEach-Object { $_.Line.Split('=')[1] } | Select-Object -Unique)
            $datagrams = Select-String -LiteralPath $log -Pattern '^ggpo_datagrams sent=[1-9]\d* received=[1-9]\d*$'
            if ($bridges[$i].ExitCode -ne 0 -or -not $routes -or -not $datagrams) {
                throw "No complete EOS route and datagram evidence for P$($i + 1). See $log."
            }
            if ($expectedEosRoute) {
                if ($routes.Count -ne 1 -or $routes[0] -cne $expectedEosRoute) {
                    throw "EOS P$($i + 1) expected $expectedEosRoute, observed $($routes -join ','). See $log."
                }
                foreach ($event in 'connection=new', 'connection=closed') {
                    if (-not (Select-String -LiteralPath $log -SimpleMatch -Pattern $event -Quiet)) {
                        throw "EOS P$($i + 1) missing $event. See $log."
                    }
                }
            }
            if ($withLobby) {
                $logParts = (Get-Content -LiteralPath $log -Raw) -split '(?m)^lobby_session='
                $sections = @($logParts | Select-Object -Skip 1)
                if ($sections.Count -ne $scenarios.Count) { throw "Expected two EOS lobbies for P$($i + 1). See $log." }
                if ($EosCasual) {
                    $probeEvent = if ($i -eq 0) { 'search_probe' } else { 'search_excluded' }
                    foreach ($probe in 'private','game-version','protocol-version','mode') {
                        if ("$probeEvent=$probe" -cnotin ($logParts[0] -split '\r?\n')) {
                            throw "Missing EOS casual probe $probe for P$($i + 1). See $log."
                        }
                    }
                    $roleEvents = if ($i -eq 0) { 'lobby=created-casual', 'connection=initiated', 'lobby=destroyed' }
                                  else { 'search=empty', 'search=compatible', 'lobby=joined-by-search', 'lobby=left' }
                } else {
                    $roleEvents = if ($i -eq 0) { 'lobby=created-private', 'invite=sent', 'connection=initiated', 'lobby=destroyed' }
                                  else { 'invite=received', 'invite=accepted', 'lobby=left' }
                }
                $events = @($roleEvents) + @('lobby_members=2', 'connection=new', 'connection=closed')
                for ($j = 0; $j -lt $sections.Count; $j++) {
                    $lines = $sections[$j] -split '\r?\n'
                    if ($lines[0] -cne $scenarios[$j] -or ($i -eq 1 -and 'connection=initiated' -in $lines)) {
                        throw "Unexpected EOS lobby sequence for P$($i + 1). See $log."
                    }
                    foreach ($event in $events) {
                        if ($event -cnotin $lines) { throw "EOS $($scenarios[$j]) P$($i + 1) missing $event. See $log." }
                    }
                    $observed = @($lines | Where-Object { $_ -cmatch '^route=(direct|relay)$' } | Select-Object -Unique)
                    if (-not $observed) { throw "Missing EOS lobby route for P$($i + 1). See $log." }
                    Write-Output "EOS $($scenarios[$j]) P$($i + 1) $($observed -join ',') | $($roleEvents -join ' ') | members=2 connection=closed"
                }
            }
            Write-Output "EOS P$($i + 1) route=$($routes -join ',') | $($datagrams.Line)"
        }
    } else {
        Write-Output 'Both sessions closed. The second synchronized in the same processes on the same ports.'
    }
    return
}
$logs = @($runs | ForEach-Object { Get-Content -LiteralPath (Join-Path $_ 'determinism.log') })
$setup = @($logs | Select-String -Pattern 'phase1b setup ' | ForEach-Object { $_.Line -replace '^.*phase1b setup ', '' })
if ($setup.Count -ne 2 -or ($setup[0] -replace 'guest_frame=\d+ ', '') -cne ($setup[1] -replace 'guest_frame=\d+ ', '')) {
    throw "Fight configurations differ. See $session."
}
Write-Output $setup[0]
$completion = @($logs | Select-String -Pattern 'phase1b complete frames=(\d+) bytes_per_state=(\d+)')
$frameCount = [int]$completion[0].Matches[0].Groups[1].Value
$stateSize = [int]$completion[0].Matches[0].Groups[2].Value
$states = @($runs | ForEach-Object { Join-Path $_ 'states.bin' })
$offset = [Phase1bStates]::FirstDifference($states[0], $states[1], $frameCount * $stateSize)
$recordsA = @(Get-Content -LiteralPath (Join-Path $runs[0] 'confirmed.txt'))
$recordsB = @(Get-Content -LiteralPath (Join-Path $runs[1] 'confirmed.txt'))
if ($recordsA.Count -ne $frameCount -or $recordsB.Count -ne $frameCount) { throw 'Incomplete confirmed-frame records.' }
$firstChecksum = $null
for ($frame = 0; $frame -lt $frameCount; $frame++) {
    $a = $recordsA[$frame] -split ' '
    $b = $recordsB[$frame] -split ' '
    if ([int]$a[0] -ne $frame -or [int]$b[0] -ne $frame -or $a[3] -ne $b[3] -or $a[4] -ne $b[4]) {
        throw "Frame or input trace mismatch at $frame."
    }
    if ($a[2] -ne $b[2] -and $null -eq $firstChecksum) { $firstChecksum = $frame }
    if ($frame -in 0, 6, 60, 120, 180, 240) {
        Write-Output ("frame {0} blob {1:X16}/{2:X16} guest {3:X8}/{4:X8}" -f $frame,
            [Convert]::ToUInt64($a[1],16), [Convert]::ToUInt64($b[1],16), [Convert]::ToUInt32($a[2],16), [Convert]::ToUInt32($b[2],16))
    }
}
if ($offset -ge 0) {
    $frame = [int][Math]::Floor($offset / $stateSize)
    $byte = $offset % $stateSize
    $region = & $describeStateOffset $byte
    $values = foreach ($path in $states) {
        $stream = [IO.File]::OpenRead($path)
        try { $stream.Position = $offset; $stream.ReadByte() } finally { $stream.Dispose() }
    }
    Write-Output ('First state mismatch frame={0} {1} A={2:X2} B={3:X2}' -f $frame, $region, $values[0], $values[1])
} else {
    Write-Output "State identical for all $frameCount frames."
}
if ($null -ne $firstChecksum) { Write-Output "First native checksum mismatch frame=$firstChecksum" }
$failed = $offset -ge 0 -or $null -ne $firstChecksum
foreach ($run in $runs) {
    foreach ($result in (Select-String -LiteralPath (Join-Path $run 'determinism.log') -Pattern 'phase1b rollback ')) {
        Write-Output ((Split-Path $run -Leaf) + ' ' + ($result.Line -replace '^.*phase1b ', ''))
        if ($result.Line -match ' failed=[1-9]') { $failed = $true }
    }
}
if ($SyncTest) {
    for ($i = 0; $i -lt $runs.Count; $i++) {
        $depth = @(1, 6)[$i]
        $loads = 240 / $depth
        $log = Join-Path $runs[$i] 'determinism.log'
        $expected = "phase2a depth=$depth saves=481 restores=$loads replay=240 compared=240 failed=0 fade57=1"
        $result = Select-String -LiteralPath $log -SimpleMatch $expected
        if (-not $result) { throw "Missing successful SyncTest callback counts for depth $depth. See $log." }
        Write-Output ($result.Line -replace '^.*phase2a ', 'SyncTest ')
    }
}
if ($failed) { exit 1 }
