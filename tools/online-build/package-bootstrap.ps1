param(
    [Parameter(Mandatory)][string]$SetupExe,
    [Parameter(Mandatory)][string]$SdkRoot,
    [Parameter(Mandatory)][string]$GgpoRoot,
    [Parameter(Mandatory)][string]$OutputDirectory,
    [string]$StagingDirectory = $OutputDirectory,
    [string]$MarqueeDirectory,
    [string]$VcRedistDirectory,
    [ValidatePattern('^(beta|rc|dev)([0-9]+|\.[0-9]+(\.[0-9]+)*)?$')][string]$Prerelease,
    [string]$EosRuntimeDirectory,
    [string]$EosSdkArchive,
    [string]$EosLiveConfig,
    [string]$Git = 'git',
    [string]$GitDir
)
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$OutputDirectory = [IO.Path]::GetFullPath($OutputDirectory)
. (Join-Path (Split-Path $PSScriptRoot -Parent) 'rexruntime-patch.ps1')
$runtimeProblems = @(Test-PatchedRuntime $SdkRoot -UseRecordedCompiler)
if ($runtimeProblems.Count) { throw ($runtimeProblems -join "`n") }
if (-not (Test-Path -LiteralPath (Join-Path $SdkRoot 'bin/rexglue.exe') -PathType Leaf) -or
    -not (Test-Path -LiteralPath (Join-Path $GgpoRoot 'lib/cmake/GGPO/GGPOConfig.cmake') -PathType Leaf) -or
    -not (Test-Path -LiteralPath $SetupExe -PathType Leaf)) { throw 'The source kit needs the setup helper, code generator and patched GGPO.' }
$cmakeText = Get-Content -LiteralPath (Join-Path $root 'CMakeLists.txt') -Raw
if ($cmakeText -notmatch 'project\(ssf2t_hd_remix VERSION (\d+\.\d+\.\d+)') { throw 'Project version missing.' }
$version = $Matches[1]
if ($Prerelease) { $version += "-$Prerelease" }
$characterTool = Join-Path $root 'tools/release/character_delivery.py'
$includeCharacters = $version -in '0.65.0','0.70.0' -and $EosLiveConfig
if ($includeCharacters) {
    & python $characterTool review windows
    if ($LASTEXITCODE) { throw 'The Windows release lacks character distribution coverage.' }
}
if ($EosLiveConfig -and (!$EosRuntimeDirectory -or !$EosSdkArchive)) {
    throw 'Live requires the Windows EOS bridge and the pinned Epic SDK archive.'
}
if ($MarqueeDirectory -and !$VcRedistDirectory) {
    throw 'Specify the x64 Visual C++ redistributable folder for the standalone launcher.'
}
$name = "HDRemixEnhanced-v$version-windows-x64-bootstrap"
$stage = Join-Path ([IO.Path]::GetFullPath($StagingDirectory)) $name
$zipName = if ($version -eq "0.50.0") { "HDRemixEnhanced-v0.50-windows-x64" } else { $name }
$zip = Join-Path $OutputDirectory "$zipName.zip"
if ((Test-Path -LiteralPath $stage) -or (Test-Path -LiteralPath $zip)) { throw "Choose an output path without an existing $name." }
New-Item -ItemType Directory -Force $OutputDirectory | Out-Null
New-Item -ItemType Directory -Force (Join-Path $stage 'source') | Out-Null
$source = Join-Path $stage 'source'
$gitArgs = @('--no-pager', '-C', $root)
if ($GitDir) { $gitArgs += @("--git-dir=$GitDir", "--work-tree=$root") }
$paths = @('CMakeLists.txt','CMakePresets.json','LICENSE','CREDITS.md','assets/launcher','cmake','config',
    'packaging','patches/rexglue-sdk','src','tests','third_party','tools/codegen.ps1','tools/guest-code.ps1',
    'tools/rexruntime-patch.ps1','tools/build-patched-rexruntime.ps1','tools/character-packages.ps1','tools/StfsExtract.cs')
$files = & $Git @gitArgs ls-files -- @paths
if ($LASTEXITCODE -or -not $files) { throw 'Could not inventory the source tree.' }

function Copy-SourceKitFile([string]$From, [string]$Relative) {
    $item = Get-Item -LiteralPath $From -Force
    if ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "Link in kit source: $Relative" }
    if ($item.Extension -match '^\.(xex|xexp|iso|fpg|stfs|pdb|zip|7z|log)$' -or
        ($Relative -match '(?i)(^|/)(game|generated|user_data|settings\.toml)(/|$)' -and
         $Relative -ne 'config/guest/base/generated/rexglue.cmake')) {
        throw "Unexpected build-kit input: $Relative"
    }
    $handle = [IO.File]::OpenRead($item.FullName)
    try {
        $magic = New-Object byte[] 4
        if ($handle.Read($magic, 0, 4) -eq 4 -and [Text.Encoding]::ASCII.GetString($magic) -in @('LIVE','PIRS','CON ','XEX2')) {
            throw "Original Xbox 360 content in kit: $Relative"
        }
    } finally { $handle.Dispose() }
    $target = Join-Path $source $Relative
    New-Item -ItemType Directory -Force (Split-Path -Parent $target) | Out-Null
    Copy-Item -LiteralPath $item.FullName -Destination $target
    return @{ path = $Relative; sha256 = (Get-FileHash -LiteralPath $target).Hash.ToLowerInvariant() }
}

function Copy-Dependency([string]$Directory, [string]$Prefix, [switch]$ReleaseSdk) {
    $base = (Get-Item -LiteralPath $Directory).FullName
    # These SDK binary families are emitted as <name>, <name>d and <name>rd.
    # Match by whole family: the letter d can also end a legitimate library name.
    $sdkVariants = '^(aes128|disasm|fmt|libavcodec|libavutil|mspack|o1heap|rexgpu-xenos|rexruntime|SDL3-static|SDL3_test|spdlog|TracyClient|xxhash)(d|rd)\.(dll|lib)$'
    foreach ($file in Get-ChildItem -LiteralPath $base -File -Recurse) {
        if ($file.Extension -eq '.pdb') { continue }
        $relative = $file.FullName.Substring($base.Length + 1).Replace('\','/')
        if ($ReleaseSdk -and ($relative -match '^(bin|lib)/[^/]+$' -and $file.Name -match $sdkVariants -or
            $file.Name -match '(Targets|targets)-(debug|relwithdebinfo)\.cmake$')) { continue }
        Copy-SourceKitFile $file.FullName "$Prefix/$relative"
    }
}

$inventory = @(
    foreach ($file in $files) { Copy-SourceKitFile (Join-Path $root $file) $file }
    Copy-Dependency $SdkRoot 'tools/rexglue/win-amd64' -ReleaseSdk
    Copy-Dependency $GgpoRoot 'dependencies/ggpo'
    if ($EosRuntimeDirectory) {
        foreach ($file in 'ssf2t-eos-bridge.dll','EOSSDK-Win64-Shipping.dll') {
            Copy-SourceKitFile (Join-Path $EosRuntimeDirectory $file) "eos/$file"
        }
    }
    if ($EosSdkArchive) {
        $redist = Join-Path $stage 'eos-redist'
        & (Join-Path $PSScriptRoot 'prepare-eos-runtime.ps1') -Destination $redist -SdkArchive $EosSdkArchive | Out-Host
        $installer = Get-Item -LiteralPath (Join-Path $redist 'EpicOnlineServicesInstaller.exe')
        if ($version -eq '0.50.0') {
            Copy-SourceKitFile $installer.FullName 'eos/EpicOnlineServicesInstaller.exe'
            [IO.File]::Delete($installer.FullName)
        } else {
            $sha = (Get-FileHash -LiteralPath $installer.FullName).Hash.ToLowerInvariant()
            $minimum = [string]([version]$installer.VersionInfo.FileVersion)
            $dependency = "EpicOnlineServicesInstaller-$sha.exe"
            $dependencies = Join-Path $OutputDirectory 'dependencies'
            New-Item -ItemType Directory -Path $dependencies -Force | Out-Null
            $payload = Join-Path $dependencies $dependency
            if (!(Test-Path -LiteralPath $payload -PathType Leaf)) {
                [IO.File]::Move($installer.FullName, $payload)
            } elseif ((Get-FileHash -LiteralPath $payload).Hash -eq $sha) {
                [IO.File]::Delete($installer.FullName)
            } else { throw 'The Epic installer staged for distribution has an unexpected SHA-256.' }
            $lock = Join-Path $redist 'redistributable.json'
            $metadata = @{
                minimumServiceVersion = $minimum
                sha256 = $sha
                url = "https://github.com/BTr-RJ/HDRemixEnhanced-Sources/releases/download/dependencies-eos/$dependency"
            }
            [IO.File]::WriteAllText($lock, ($metadata | ConvertTo-Json -Compress), [Text.UTF8Encoding]::new($false))
            Copy-SourceKitFile $lock 'eos/redistributable.json'
            [IO.File]::Delete($lock)
        }
        foreach ($file in 'EOSBootstrapper.exe','EOSBootstrapper.ini','xaudio2_9redist.dll') {
            Copy-SourceKitFile (Join-Path $redist $file) "eos/$file"
            [IO.File]::Delete((Join-Path $redist $file))
        }
        [IO.Directory]::Delete($redist)
        Copy-SourceKitFile (Join-Path $PSScriptRoot 'prepare-eos-runtime.ps1') 'tools/prepare-eos-runtime.ps1'
    }
    if ($EosLiveConfig) {
        $inputConfig = Get-Content -LiteralPath $EosLiveConfig -Raw -Encoding UTF8 | ConvertFrom-Json
        $client = [ordered]@{}
        foreach ($field in 'ProductId','SandboxId','DeploymentId','ClientId','ClientSecret') {
            if ([string]$inputConfig.$field -cnotmatch '^[!-~]{1,256}$') { throw "Invalid EOS client field $field." }
            $client[$field] = [string]$inputConfig.$field
        }
        $path = Join-Path $source 'eos/eos-live-client.json'
        [IO.File]::WriteAllText($path, ($client | ConvertTo-Json -Compress), [Text.UTF8Encoding]::new($false))
        @{path = 'eos/eos-live-client.json'; sha256 = (Get-FileHash -LiteralPath $path).Hash.ToLowerInvariant()}
    }
)
$utf8 = [Text.UTF8Encoding]::new($false)
$catalog = @{ format = 1; version = $version; release_sdk = $true; files = $inventory } | ConvertTo-Json -Depth 5
[IO.File]::WriteAllText((Join-Path $stage 'build-kit.json'), $catalog, $utf8)
if ($includeCharacters) {
    & python $characterTool stage windows $stage
    if ($LASTEXITCODE) { throw 'Could not stage verified Windows character resources.' }
}
Copy-Item -LiteralPath $SetupExe -Destination (Join-Path $stage 'ssf2t-setup.exe')
Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'bootstrap-tools.ps1'),
    (Join-Path $PSScriptRoot 'build-local.ps1') -Destination $stage
if ($MarqueeDirectory) {
    $primary = Join-Path $MarqueeDirectory 'HDRemixEnhanced.exe'
    if ((Get-Item -LiteralPath $primary).VersionInfo.ProductVersion -ne ($version -replace '-.*$')) {
        throw 'The standalone Marquee has an unexpected version.'
    }
    Copy-Item -LiteralPath $primary,(Join-Path $MarqueeDirectory 'ssf2t_hd_remix.toml') -Destination $stage
    Copy-Item -LiteralPath (Join-Path $SdkRoot 'bin/rexruntime.dll'),(Join-Path $SdkRoot 'bin/rexgpu-xenos.dll') -Destination $stage
    foreach ($dll in 'msvcp140.dll','msvcp140_atomic_wait.dll','vcruntime140.dll','vcruntime140_1.dll') {
        Copy-Item -LiteralPath (Join-Path $VcRedistDirectory $dll) -Destination $stage
    }
    $launcherAssets = Join-Path $stage 'assets/launcher'
    New-Item -ItemType Directory -Force $launcherAssets | Out-Null
    Copy-Item -LiteralPath (Join-Path $root 'assets/launcher/header-art.png') -Destination $launcherAssets
}
$csc = Join-Path $env:WINDIR 'Microsoft.NET/Framework64/v4.0.30319/csc.exe'
$icon = Join-Path $root 'packaging/icons/app-icon.ico'
$entry = 'HDRemixEnhanced-bootstrap.exe'
$frontEnd = @('/reference:System.Windows.Forms.dll', '/reference:System.Drawing.dll')
if ($MarqueeDirectory) {
    $entry = 'tools/HDRemixEnhanced-sdk.exe'
    New-Item -ItemType Directory -Force (Join-Path $stage 'tools') | Out-Null
    $frontEnd = @('/define:HEADLESS')
}
$app = Join-Path $stage $entry
& $csc /nologo /target:winexe /platform:x64 "/out:$app" "/win32icon:$icon" @frontEnd (Join-Path $PSScriptRoot 'Bootstrap.cs')
if ($LASTEXITCODE) { throw 'The desktop setup front end could not be built.' }

# This manifest applies to the Windows source kit; the existing binary ZIP/AppImage manifest stays unchanged.
$launcher = Get-Content -Raw -Encoding UTF8 -LiteralPath (Join-Path $root 'recomplauncher.json') | ConvertFrom-Json
$launcher.prepare.program = @($entry)
$launcher.prepare.args = @('--prepare','--install={data}','--game={input:game}','--title-update={input:update}')
$launcher.prepare.done += "{data}/runtime/$version.ready"
if ($MarqueeDirectory) {
    $launcher.start.program = @('HDRemixEnhanced.exe')
    $launcher.start.args = @()
} else {
    $launcher.start.program = @($entry)
    $launcher.start.args = @('--play','--install={data}')
}
[IO.File]::WriteAllText((Join-Path $stage 'recomplauncher.json'), ($launcher | ConvertTo-Json -Depth 20), $utf8)
Add-Type -AssemblyName System.IO.Compression.FileSystem
[IO.Compression.ZipFile]::CreateFromDirectory($stage, $zip, [IO.Compression.CompressionLevel]::Optimal, $false)
if ($includeCharacters) {
    & python $characterTool verify windows $zip
    if ($LASTEXITCODE) { throw 'The packaged character resources failed validation.' }
}
if ($MarqueeDirectory) {
    & python (Join-Path $root 'tools/release/check_runtime_kit.py') $zip $version --retire-stage $stage
    if ($LASTEXITCODE -ne 0) { throw 'Invalid Windows bootstrap package.' }
}
$sha = (Get-FileHash -LiteralPath $zip).Hash.ToLowerInvariant()
[IO.File]::WriteAllText((Join-Path $OutputDirectory "$zipName.sha256"), "$sha  $zipName.zip`n", $utf8)
Write-Host "Windows source kit (local): $zip"
