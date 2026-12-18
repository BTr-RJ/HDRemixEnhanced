# Portable build tools. Adapted from RedBaron_Recomp's launcher/bootstrap-tools.ps1.
function Write-BuildProgress([double]$Fraction, [string]$Message) {
    Write-Host ('progress ' + $Fraction.ToString('0.000', [Globalization.CultureInfo]::InvariantCulture) + ' ' + $Message)
}

function Quote-BuildArgument([string]$Value) {
    # CommandLineToArgvW escaping, including paths ending in a backslash.
    if ($Value.Contains('"')) { throw 'Invalid double quote in a build path.' }
    return '"' + [regex]::Replace($Value, '\\+$', '$0$0') + '"'
}

function Get-PinnedArchive([string]$Root, [string]$Name, [string]$Url, [string]$Sha256) {
    $file = Join-Path $Root $Name
    $cached = Get-Item -LiteralPath $file -Force -ErrorAction SilentlyContinue
    if ($cached) {
        if ($cached.PSIsContainer -or ($cached.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
            throw "Invalid cached download path for $Name."
        }
        if ((Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash -eq $Sha256) { return $file }
    }
    $partial = "$file.partial"
    $partialItem = Get-Item -LiteralPath $partial -Force -ErrorAction SilentlyContinue
    if ($partialItem -and ($partialItem.PSIsContainer -or
        ($partialItem.Attributes -band [IO.FileAttributes]::ReparsePoint))) {
        throw "Invalid partial download path for $Name."
    }
    if (-not $partialItem -or (Get-FileHash -LiteralPath $partial).Hash -ne $Sha256) {
        $uri = [Uri]::new($Url, [UriKind]::Absolute)
        if ($uri.Scheme -ne 'https' -or $uri.UserInfo) { throw "Invalid download URL for $Name." }
        $offset = if ($partialItem) { $partialItem.Length } else { 0L }
        $response = $null
        for ($redirect = 0; $redirect -le 5; $redirect++) {
            $request = [Net.HttpWebRequest]::CreateHttp($uri)
            $request.UserAgent = 'HDRemixEnhanced-Setup'
            $request.AllowAutoRedirect = $false
            $request.Timeout = 30000
            $request.ReadWriteTimeout = 30000
            if ($offset) { $request.AddRange([long]$offset) }
            try {
                $response = $request.GetResponse()
            } catch [Net.WebException] {
                if ($offset -and $_.Exception.Response -and [int]$_.Exception.Response.StatusCode -eq 416) {
                    $_.Exception.Response.Dispose()
                    $offset = 0
                    continue
                }
                if ($_.Exception.Response) { $_.Exception.Response.Dispose() }
                throw
            }
            if ([int]$response.StatusCode -notin 301,302,303,307,308) { break }
            $location = $response.Headers['Location']
            $response.Dispose()
            $response = $null
            if (!$location) { throw "Missing download redirect for $Name." }
            $uri = [Uri]::new($uri, $location)
            if ($uri.Scheme -ne 'https' -or $uri.UserInfo) { throw "Invalid download redirect for $Name." }
        }
        if (!$response) { throw "Could not open the download for $Name." }
        try {
            $status = [int]$response.StatusCode
            $total = $response.ContentLength
            if ($status -eq 200) {
                $offset = 0
            } elseif ($status -eq 206 -and $offset -gt 0 -and
                $response.Headers['Content-Range'] -match '^bytes (\d+)-(\d+)/(\d+)$' -and
                [long]$Matches[1] -eq $offset -and [long]$Matches[2] -lt [long]$Matches[3]) {
                $total = [long]$Matches[3]
            } else { throw "Invalid download response for $Name." }
            $mode = if ($offset) { [IO.FileMode]::Append } else { [IO.FileMode]::Create }
            $stream = $response.GetResponseStream()
            $output = [IO.File]::Open($partial, $mode, [IO.FileAccess]::Write, [IO.FileShare]::Read)
            try {
                $bytes = [byte[]]::new(128KB)
                $watch = [Diagnostics.Stopwatch]::StartNew()
                $last = -1000L
                while (($count = $stream.Read($bytes, 0, $bytes.Length)) -gt 0) {
                    $output.Write($bytes, 0, $count)
                    if ($watch.ElapsedMilliseconds - $last -ge 400) {
                        $rate = [long](($output.Position - $offset) / [Math]::Max(0.001, $watch.Elapsed.TotalSeconds))
                        Write-Host "download $($output.Position) $total $rate"
                        $last = $watch.ElapsedMilliseconds
                    }
                }
                if ($total -ge 0 -and $output.Position -ne $total) {
                    throw "The download for $Name ended early. Retry to resume."
                }
                $rate = [long](($output.Position - $offset) / [Math]::Max(0.001, $watch.Elapsed.TotalSeconds))
                Write-Host "download $($output.Position) $total $rate"
            } finally {
                $output.Dispose()
                $stream.Dispose()
            }
        } finally { $response.Dispose() }
    }
    if ((Get-FileHash -LiteralPath $partial -Algorithm SHA256).Hash -ne $Sha256) {
        Remove-Item -LiteralPath $partial
        throw "Checksum mismatch for $Name."
    }
    Move-Item -LiteralPath $partial -Destination $file -Force
    return $file
}

function Install-PinnedArchive([string]$Root, [string]$Id, [string]$Name, [string]$Url, [string]$Sha256,
                               [string]$Executable, [string]$CMake = '') {
    $target = Join-Path $Root "$Id-$($Sha256.Substring(0, 12))"
    $stage = "$target.extracting"
    foreach ($path in $target, $stage) {
        $entry = Get-Item -LiteralPath $path -Force -ErrorAction SilentlyContinue
        if ($entry -and (($entry.Attributes -band [IO.FileAttributes]::ReparsePoint) -or
            $entry.Parent.FullName -ne [IO.Path]::GetFullPath($Root))) { throw 'Invalid tool cache directory.' }
    }
    $program = Join-Path $target $Executable
    $record = Join-Path $target 'exe.sha256'
    if ((Test-Path -LiteralPath $program -PathType Leaf) -and (Test-Path -LiteralPath $record -PathType Leaf) -and
        (Get-FileHash -LiteralPath $program).Hash -eq [IO.File]::ReadAllText($record)) { return $program }
    $archive = Get-PinnedArchive $Root $Name $Url $Sha256
    if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Recurse -Force }
    New-Item -ItemType Directory -Path $stage | Out-Null
    if ($CMake) {
        & $CMake -E chdir $stage $CMake -E tar xf $archive | Out-Host
        if ($LASTEXITCODE) { throw "Could not extract $Name." }
    } else {
        Add-Type -AssemblyName System.IO.Compression.FileSystem
        [IO.Compression.ZipFile]::ExtractToDirectory($archive, $stage)
    }
    $exe = Join-Path $stage $Executable
    if (-not (Test-Path -LiteralPath $exe -PathType Leaf)) { throw "Executable missing after extracting $Name." }
    [IO.File]::WriteAllText((Join-Path $stage 'exe.sha256'), (Get-FileHash -LiteralPath $exe).Hash)
    if (Test-Path -LiteralPath $target) { Remove-Item -LiteralPath $target -Recurse -Force }
    [IO.Directory]::Move($stage, $target)
    return $program
}

function Get-MsvcEnvironment([string]$Root, [switch]$AllowInstall) {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
    $components = @('Microsoft.VisualStudio.Component.VC.Tools.x86.x64', 'Microsoft.VisualStudio.Component.Windows11SDK.26100')
    $locate = {
        if (Test-Path -LiteralPath $vswhere) {
            & $vswhere -latest -products '*' -requires @components -property installationPath | Select-Object -First 1
        }
    }
    $vs = & $locate
    if (-not $vs -and $AllowInstall) {
        Write-BuildProgress 0.28 'Preparing Microsoft Build Tools. Windows may request approval.'
        $hash = 'b25d20faf12653a27421e4209daadfeb81aa44e9339d160541bb806e13e8769a'
        $url = "https://download.visualstudio.microsoft.com/download/pr/d9ce9498-b5ec-4730-a7b2-b0589eab2d27/$hash/vs_BuildTools.exe"
        $installer = Get-PinnedArchive $Root 'vs-buildtools-17.14.31.exe' $url $hash
        $signature = Get-AuthenticodeSignature -LiteralPath $installer
        if ($signature.Status -ne 'Valid' -or $signature.SignerCertificate.Subject -notmatch '(^|, )O=Microsoft Corporation(,|$)') {
            throw 'Microsoft Build Tools signature verification failed.'
        }
        $arguments = @('--quiet', '--wait', '--norestart', '--noUpdateInstaller', '--add', $components[0], '--add', $components[1])
        $process = Start-Process -FilePath $installer -ArgumentList $arguments -Verb RunAs -WindowStyle Hidden -Wait -PassThru
        if ($process.ExitCode -eq 3010) { throw 'Restart Windows to finish installing Build Tools, then reopen setup.' }
        if ($process.ExitCode) { throw "Microsoft Build Tools installation failed ($($process.ExitCode))." }
        $vs = & $locate
    }
    if (-not $vs) { throw 'Microsoft C++ Build Tools and Windows SDK 10.0.26100 are required. Open setup to finish installing them.' }
    $env:HDREMIX_VSDEVCMD = Join-Path $vs 'Common7/Tools/VsDevCmd.bat'
    try {
        $lines = & $env:ComSpec /d /c 'call "%HDREMIX_VSDEVCMD%" -arch=x64 -host_arch=x64 -winsdk=10.0.26100.0 -no_logo >nul && set'
        if ($LASTEXITCODE) { throw 'Could not initialize the x64 Windows SDK.' }
        foreach ($line in $lines) {
            if ($line -match '^([^=]+)=(.*)$') { [Environment]::SetEnvironmentVariable($Matches[1], $Matches[2], 'Process') }
        }
    } finally {
        Remove-Item Env:HDREMIX_VSDEVCMD -ErrorAction SilentlyContinue
    }
    if (-not $env:VCToolsVersion -or $env:WindowsSDKVersion.TrimEnd('\') -ne '10.0.26100.0') {
        throw 'The selected Visual C++ or Windows SDK environment is incomplete.'
    }
}

function Get-LocalBuildTools([string]$Root, [switch]$AllowInstall) {
    New-Item -ItemType Directory -Path $Root -Force | Out-Null
    Write-BuildProgress 0.18 'Preparing CMake and Ninja'
    $cmake = Install-PinnedArchive $Root 'cmake' 'cmake-3.31.8.zip' `
        'https://github.com/Kitware/CMake/releases/download/v3.31.8/cmake-3.31.8-windows-x86_64.zip' `
        '81aa9964dbabd71fe02e7ec50472fd3ad56138c49944515ece9001efbff8d719' 'cmake-3.31.8-windows-x86_64/bin/cmake.exe'
    $ninja = Install-PinnedArchive $Root 'ninja' 'ninja-1.13.2.zip' `
        'https://github.com/ninja-build/ninja/releases/download/v1.13.2/ninja-win.zip' `
        '07fc8261b42b20e71d1720b39068c2e14ffcee6396b76fb7a795fb460b78dc65' 'ninja.exe'
    Write-BuildProgress 0.22 'Preparing LLVM 20.1.8'
    $clang = Install-PinnedArchive $Root 'llvm' 'llvm-20.1.8.tar.xz' `
        'https://github.com/llvm/llvm-project/releases/download/llvmorg-20.1.8/clang%2Bllvm-20.1.8-x86_64-pc-windows-msvc.tar.xz' `
        'f229769f11d6a6edc8ada599c0cda964b7dee6ab1a08c6cf9dd7f513e85b107f' `
        'clang+llvm-20.1.8-x86_64-pc-windows-msvc/bin/clang++.exe' $cmake
    Get-MsvcEnvironment $Root -AllowInstall:$AllowInstall
    $env:Path = "$(Split-Path -Parent $clang);$(Split-Path -Parent $ninja);$(Split-Path -Parent $cmake);$env:Path"
    return @{ CMake = $cmake; Ninja = $ninja; Clang = $clang }
}
