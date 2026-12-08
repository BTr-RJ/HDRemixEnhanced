[CmdletBinding(DefaultParameterSetName = 'Stage')]
param(
    [Parameter(Mandatory)][string]$Destination,
    [Parameter(Mandatory, ParameterSetName = 'Stage')][string]$SdkArchive,
    [Parameter(Mandatory, ParameterSetName = 'Install')][string]$EosConfig
)

$ErrorActionPreference = 'Stop'

function Confirm-EpicInstaller([string]$Path) {
    $signature = Get-AuthenticodeSignature -LiteralPath $Path
    if ($signature.Status -ne 'Valid' -or $signature.SignerCertificate.Subject -notmatch 'Epic Games') {
        throw 'The EOS redistributable does not have a valid Epic Games signature.'
    }
}

$destinationPath = [IO.Path]::GetFullPath($Destination)
$installerName = 'EpicOnlineServicesInstaller.exe'
$bootstrapperName = 'EOSBootstrapper.exe'
$installerPath = Join-Path $destinationPath $installerName

if ($PSCmdlet.ParameterSetName -eq 'Install') {
    $config = Get-Content -LiteralPath $EosConfig -Raw -Encoding UTF8 | ConvertFrom-Json
    if ($config.ProductId -notmatch '^[0-9a-fA-F]{32}$') {
        throw 'The EOS configuration must contain a valid ProductId.'
    }
    Confirm-EpicInstaller $installerPath
    $setup = Start-Process -FilePath $installerPath -Verb RunAs -WindowStyle Hidden -Wait -PassThru `
        -ArgumentList @('/install', "productId=$($config.ProductId)", '/quiet')
    if ($setup.ExitCode -eq 3010) {
        Write-Output 'EOS redistributable installed. Restart Windows before launching the game.'
    } elseif ($setup.ExitCode -ne 0) {
        throw "EOS redistributable installation failed (exit $($setup.ExitCode))."
    } else {
        Write-Output 'EOS redistributable installed.'
    }
    exit $setup.ExitCode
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
        foreach ($name in @($installerName, $bootstrapperName)) {
            $entry = $archive.GetEntry("SDK/Tools/$name")
            if (!$entry) { throw "EOS SDK entry missing: $name" }
            [IO.Compression.ZipFileExtensions]::ExtractToFile($entry, (Join-Path $stage $name))
        }
    } finally {
        $archive.Dispose()
    }
    Confirm-EpicInstaller (Join-Path $stage $installerName)
    $ini = 'EOSBootstrapper.ini'
    $iniLines = @('ApplicationPath=ssf2t_hd_remix.exe', 'WorkingDirectory=', 'NoOperation=0', 'WaitForExit=1')
    [IO.File]::WriteAllLines((Join-Path $stage $ini), $iniLines, [Text.Encoding]::ASCII)
    New-Item -ItemType Directory -Path $destinationPath -Force | Out-Null
    foreach ($name in @($installerName, $bootstrapperName, $ini)) {
        Copy-Item -LiteralPath (Join-Path $stage $name) -Destination (Join-Path $destinationPath $name) -Force
    }
    Write-Output 'Official EOS installer, bootstrapper, and game configuration staged.'
} finally {
    foreach ($name in @($installerName, $bootstrapperName, 'EOSBootstrapper.ini')) {
        $path = Join-Path $stage $name
        if (Test-Path -LiteralPath $path) { Remove-Item -LiteralPath $path }
    }
    Remove-Item -LiteralPath $stage
}
