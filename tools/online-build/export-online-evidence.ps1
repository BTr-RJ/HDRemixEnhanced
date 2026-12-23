# Run locally after closing the game. Share only the generated text file.
[CmdletBinding()]
param([Parameter(Mandatory=$true)][string]$GameLog, [string]$EosDir)
$ErrorActionPreference = 'Stop'
$file = Get-Item -LiteralPath $GameLog
if ($file.Name -notmatch '^ssf2t_hd_remix(_[0-9]+)?\.log$' -or $file.Directory.Name -ne 'logs') { throw 'Select the game log from Marquee > About > Open logs folder.' }
$runtime = $file.Directory.Parent.FullName
$data = $file.Directory.Parent.Parent.Parent.FullName
$result = [Collections.Generic.List[string]]::new()
function Add-EvidenceHash([string]$Label, [string]$Path) {
    if (Test-Path -LiteralPath $Path -PathType Leaf) {
        $result.Add("$Label " + (Get-FileHash -Algorithm SHA256 -LiteralPath $Path).Hash)
    }
}
$stamp = Join-Path $runtime 'hdremix-local-build'
if (Test-Path -LiteralPath $stamp) {
    $version = Get-Content -LiteralPath $stamp -TotalCount 1
    if ($version -match '^\d{1,3}\.\d{1,3}\.\d{1,3}$') { $result.Add("installed $version") }
}
Add-EvidenceHash 'core' (Join-Path $runtime 'ssf2t_hd_remix.exe')
Add-EvidenceHash 'manifest' (Join-Path $runtime 'install-manifest.sha256')
$cache = Join-Path $data 'build-cache'
foreach ($name in 'packet.h','packet.cpp','session.cpp') {
    $path = Join-Path $cache "source/src/netplay/$name"
    Add-EvidenceHash $name $path
    if ($name -eq 'packet.h' -and (Test-Path -LiteralPath $path)) {
        foreach ($line in [IO.File]::ReadLines($path)) {
            if ($line -match 'constexpr uint16_t kNetplayBuild = ([0-9]{1,5});') { $result.Add("source-build " + $Matches[1]) }
        }
    }
}
Get-ChildItem -LiteralPath $cache -Directory -Filter 'cmake-*' -ErrorAction SilentlyContinue | ForEach-Object {
    Add-EvidenceHash 'session.obj' (Join-Path $_.FullName 'CMakeFiles/ssf2t_hd_remix.dir/src/netplay/session.cpp.obj')
}
# Emit known event names and bounded values only. Never copy a line, a path or a user field.
$start = $null
foreach ($line in [IO.File]::ReadLines($file.FullName)) {
    if ($line -notmatch '^\[(\d{4}-\d\d-\d\d \d\d:\d\d:\d\d)\.(\d{3})\]') { continue }
    $time = $Matches[1] + '.' + $Matches[2]
    if (!$start) { $start = [datetime]::ParseExact($Matches[1], 'yyyy-MM-dd HH:mm:ss', $null) }
    if ($line -match '\] (invite state (?:accepted|teardown|complete)|netplay (?:session started role=(?:host|join)|disconnect reason=(?:rejected|timeout|disconnected|closed)|match cleanup generation=\d{1,5} reason=(?:build_mismatch|guest_mismatch|fight_start_timeout|peer_left|busy)|compat (?:tx|rx) guest=\d{1,3} build=\d{1,5} local=\d{1,5}|fight phase=(?:idle|barrier|running)))\b') {
        $result.Add("$time " + $Matches[1])
    }
}
if (!$EosDir -and $start) {
    $sessions = Join-Path $data 'user/online/sessions'
    $found = @(Get-ChildItem -LiteralPath $sessions -Directory -ErrorAction SilentlyContinue | Where-Object {
        $_.Name -match '^\d{8}-\d{6}$' -and [Math]::Abs(([datetime]::ParseExact($_.Name,'yyyyMMdd-HHmmss',$null) - $start).TotalSeconds) -lt 45
    })
    if ($found.Count -eq 1) { $EosDir = Join-Path $found[0].FullName 'eos' }
}
if ($EosDir -and (Test-Path -LiteralPath (Join-Path $EosDir 'eos.log'))) {
    foreach ($line in [IO.File]::ReadLines((Join-Path $EosDir 'eos.log'))) {
        foreach ($event in [regex]::Matches($line,'\b(?:menu_lobby=(?:created|joined|closed|left)|menu_lobby_members=[1-6]|(?:overlay_invite|menu_invite|invite)=(?:sent|accepted|received|unavailable|pending)|overlay_join=EOS_(?:Success|TimedOut|NotFound)|connection=(?:new|closed|reconnected)|route=(?:direct|relay)|relay_control=(?:allow|force|disable)|effective=[0-7])\b')) { $result.Add($event.Value) }
    }
    $csv = Join-Path $EosDir 'bridge-events.csv'
    if (Test-Path -LiteralPath $csv) {
        foreach ($line in [IO.File]::ReadLines($csv)) {
            if ($line -match '^(\d{13}),route,([012])$') { $result.Add("route " + $Matches[1] + ' ' + $Matches[2]) }
        }
    }
} else { $result.Add('No unique EOS log for this launch') }
$outputPath = Join-Path $file.Directory.FullName ("online-" + [guid]::NewGuid().ToString('N').Substring(0,8) + '.txt')
[IO.File]::WriteAllLines($outputPath, $result)
Write-Output $outputPath
