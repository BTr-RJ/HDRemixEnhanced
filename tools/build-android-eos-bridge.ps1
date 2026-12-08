param(
    [Parameter(Mandatory)][string]$EosHeaders,
    [Parameter(Mandatory)][string]$OutputDirectory
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$out = Join-Path $root 'out'
$headers = (Resolve-Path -LiteralPath $EosHeaders).Path
$clang = Join-Path $out 'toolchain\android-ndk-r30\toolchains\llvm\prebuilt\windows-x86_64\bin\clang++.exe'
$sdk = Join-Path $out 'eos-sdk-android-1.20.0.3\aar\jni\arm64-v8a\libEOSSDK.so'
foreach ($inputFile in @($clang, $sdk, (Join-Path $headers 'eos_sdk.h'))) {
    if (!(Test-Path -LiteralPath $inputFile -PathType Leaf)) {
        throw "Missing EOS Android bridge input: $inputFile"
    }
}

$directory = New-Item -ItemType Directory -Path $OutputDirectory -Force
$library = Join-Path $directory.FullName 'libssf2t_eos_bridge.so'
$source = Join-Path $root 'src'
& $clang --target=aarch64-linux-android30 -std=c++23 -O3 -shared -fPIC -DEOS_PLATFORM_ANDROID=1 `
    '-Wl,--no-undefined' '-Wl,-soname,libssf2t_eos_bridge.so' "-I$headers" "-I$source" `
    (Join-Path $PSScriptRoot 'eos-p2p-bridge.cpp') (Join-Path $source 'updater\json.cpp') $sdk -o $library
if ($LASTEXITCODE) { throw 'The ARM64 EOS bridge could not be linked.' }
Get-Item -LiteralPath $library | Select-Object FullName,Length
