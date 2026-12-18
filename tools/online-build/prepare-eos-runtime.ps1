[CmdletBinding(DefaultParameterSetName = 'Stage')]
param(
    [Parameter(Mandatory)][string]$Destination,
    [Parameter(Mandatory, ParameterSetName = 'Stage')][string]$SdkArchive,
    [Parameter(Mandatory, ParameterSetName = 'Install')][string]$EosConfig,
    [Parameter(ParameterSetName = 'Install')][string]$BuildCache,
    [Parameter(ParameterSetName = 'Install')][string]$DownloadHelper
)

$ErrorActionPreference = 'Stop'

function Test-EpicSignature([string]$Path) {
    $signature = Get-AuthenticodeSignature -LiteralPath $Path
    return $signature.Status -eq 'Valid' -and
        $signature.SignerCertificate.Subject -match '(?:^|,\s*)O=Epic Games(?:,? Inc\.?),'
}

function Confirm-EpicInstaller([string]$Path) {
    if (!(Test-EpicSignature $Path)) {
        throw 'The EOS redistributable does not have a valid Epic Games signature.'
    }
}

function Test-CompatibleEpicService([version]$MinimumVersion) {
    $service = Get-ItemProperty -LiteralPath 'HKLM:\SYSTEM\CurrentControlSet\Services\EpicOnlineServices' -ErrorAction SilentlyContinue
    if (!$service.ImagePath -or $service.Start -eq 4) { return $false }
    if ($service.ImagePath -notmatch '^\s*"?([^"]+?\\EpicOnlineServicesHost\.exe)"?(?:\s|$)') { return $false }
    $binary = Get-Item -LiteralPath ([Environment]::ExpandEnvironmentVariables($Matches[1])) -ErrorAction SilentlyContinue
    $installed = $null
    return $binary -and !$binary.PSIsContainer -and
        [version]::TryParse($binary.VersionInfo.FileVersion, [ref]$installed) -and
        $installed -ge $MinimumVersion -and (Test-EpicSignature $binary.FullName)
}

$destinationPath = [IO.Path]::GetFullPath($Destination)
$installerName = 'EpicOnlineServicesInstaller.exe'
$bootstrapperName = 'EOSBootstrapper.exe'
$audioName = 'xaudio2_9redist.dll'
$installerPath = Join-Path $destinationPath $installerName

if ($PSCmdlet.ParameterSetName -eq 'Install') {
    $config = Get-Content -LiteralPath $EosConfig -Raw -Encoding UTF8 | ConvertFrom-Json
    if ($config.ProductId -notmatch '^[0-9a-fA-F]{32}$') {
        throw 'The EOS configuration must contain a valid ProductId.'
    }
    $lockFile = Join-Path $destinationPath 'redistributable.json'
    if (Test-Path -LiteralPath $lockFile -PathType Leaf) {
        $pin = Get-Content -LiteralPath $lockFile -Raw -Encoding UTF8 | ConvertFrom-Json
        $minimum = $null
        if (!$BuildCache -or !$DownloadHelper -or $pin.sha256 -cnotmatch '^[a-f0-9]{64}$' -or
            ![version]::TryParse($pin.minimumServiceVersion, [ref]$minimum)) {
            throw 'The EOS redistributable lock is invalid.'
        }
        if (Test-CompatibleEpicService $minimum) {
            Write-Output 'Compatible Epic Online Services installation found.'
            exit 0
        }
        . $DownloadHelper
        $cachedName = "EpicOnlineServicesInstaller-$($pin.sha256).exe"
        $cached = Join-Path $BuildCache $cachedName
        $legacy = Join-Path $BuildCache $installerName
        if (!(Test-Path -LiteralPath $cached -PathType Leaf) -and
            (Test-Path -LiteralPath $legacy -PathType Leaf) -and
            (Get-FileHash -LiteralPath $legacy).Hash -eq $pin.sha256) {
            Move-Item -LiteralPath $legacy -Destination $cached
        }
        Write-BuildProgress 0.94 'Preparing the official Epic Online Services installer'
        try {
            $installerPath = Get-PinnedArchive $BuildCache $cachedName $pin.url $pin.sha256
        } catch {
            throw "The official Epic Online Services installer could not be downloaded or verified. Retry setup to resume. $($_.Exception.Message)"
        }
    }
    Confirm-EpicInstaller $installerPath
    Write-Host 'progress 0.950 Installing Epic Online Services for Windows'
    try {
        $setup = Start-Process -FilePath $installerPath -Verb RunAs -WindowStyle Hidden -Wait -PassThru `
            -ArgumentList @('/install', "productId=$($config.ProductId)", '/quiet')
    } catch {
        throw "Epic Online Services setup could not start. Confirm the Windows prompt and resume setup. $($_.Exception.Message)"
    }
    if ($setup.ExitCode -in 1641,3010) {
        throw 'Epic Online Services requires a Windows restart. Restart Windows and then resume installation.'
    } elseif ($setup.ExitCode -ne 0) {
        throw "EOS redistributable installation failed (exit $($setup.ExitCode))."
    } else {
        Write-Output 'EOS redistributable installed.'
    }
    exit 0
}

$versions = Join-Path $PSScriptRoot 'versions.env'
$pin = (Select-String -LiteralPath $versions -Pattern '^EOS_SDK_ZIP_SHA256=([0-9a-fA-F]{64})$').Matches.Groups[1].Value
if ((Get-FileHash -LiteralPath $SdkArchive -Algorithm SHA256).Hash -ne $pin) {
    throw 'The archive does not match the pinned EOS SDK.'
}

Add-Type -AssemblyName System.IO.Compression.FileSystem
$stage = Join-Path ([IO.Path]::GetTempPath()) ("ssf2t-eos-" + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $stage | Out-Null
try {
    $archive = [IO.Compression.ZipFile]::OpenRead((Resolve-Path -LiteralPath $SdkArchive).Path)
    try {
        foreach ($path in "SDK/Tools/$installerName", "SDK/Tools/$bootstrapperName", "SDK/Bin/x64/$audioName") {
            $entry = $archive.GetEntry($path)
            if (!$entry) { throw "EOS SDK entry missing: $path" }
            [IO.Compression.ZipFileExtensions]::ExtractToFile($entry, (Join-Path $stage $entry.Name))
        }
    } finally {
        $archive.Dispose()
    }
    Confirm-EpicInstaller (Join-Path $stage $installerName)
    $ini = 'EOSBootstrapper.ini'
    $iniLines = @('ApplicationPath=ssf2t_hd_remix.exe', 'WorkingDirectory=', 'NoOperation=0', 'WaitForExit=1')
    [IO.File]::WriteAllLines((Join-Path $stage $ini), $iniLines, [Text.Encoding]::ASCII)
    New-Item -ItemType Directory -Path $destinationPath -Force | Out-Null
    foreach ($name in @($installerName, $bootstrapperName, $audioName, $ini)) {
        Copy-Item -LiteralPath (Join-Path $stage $name) -Destination (Join-Path $destinationPath $name) -Force
    }
    Write-Output 'Official EOS installer, bootstrapper, and game configuration staged.'
} finally {
    foreach ($name in @($installerName, $bootstrapperName, $audioName, 'EOSBootstrapper.ini')) {
        $path = Join-Path $stage $name
        if (Test-Path -LiteralPath $path) { Remove-Item -LiteralPath $path }
    }
    Remove-Item -LiteralPath $stage
}
