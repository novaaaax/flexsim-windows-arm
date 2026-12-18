# Build the local compatibility host from source. No downloads, elevation, or changes
# to Program Files. Close FlexSim before making the working copy.
[CmdletBinding()]
param(
    [string]$Toolchain,
    [string]$InstallDir = "$env:ProgramFiles\Autodesk\FlexSim 2027 Update 1",
    [switch]$CheckOnly,
    [switch]$BuildOnly
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$expected = 'A94ABA046820C25A4D45A425C19EE1EC8F971D96C6C7EF79525914F80AB280DC'
$source = (Resolve-Path -LiteralPath $InstallDir).ProviderPath
$engine = Join-Path $source 'program\flexsim.dll'
$dest = Join-Path $env:LOCALAPPDATA 'FlexSimArm\27.1'
$program = Join-Path $dest 'program'

if ((Get-FileHash -LiteralPath $engine -Algorithm SHA256).Hash -ne $expected) {
    throw 'Unrecognized engine. This launcher supports only the documented Update 1 build.'
}
$signature = Get-AuthenticodeSignature -LiteralPath $engine
if ($signature.Status -ne 'Valid' -or $signature.SignerCertificate.Subject -notmatch 'Autodesk') {
    throw 'Could not verify Autodesk signature. Check the original installation.'
}
Write-Host 'Engine version and Autodesk signature match.'
if ($CheckOnly) { return }

if (!$Toolchain) {
    $compiler = Get-Command x86_64-w64-mingw32-clang.exe -CommandType Application -ErrorAction SilentlyContinue
    if (!$compiler) { throw 'Specify -Toolchain with the extracted LLVM-MinGW directory.' }
    $bin = Split-Path $compiler.Source
} else {
    $bin = (Resolve-Path -LiteralPath (Join-Path $Toolchain 'bin')).ProviderPath
}
$cc = Join-Path $bin 'x86_64-w64-mingw32-clang.exe'
$windres = Join-Path $bin 'x86_64-w64-mingw32-windres.exe'
if (!(Test-Path -LiteralPath $cc) -or !(Test-Path -LiteralPath $windres)) {
    throw 'Need both x86_64 clang and windres from LLVM-MinGW.'
}
if (!$BuildOnly) {
    if (Test-Path -LiteralPath $dest) { throw "Destination already exists. Back up your work and move the old copy before reinstalling. $dest" }
    if ($dest.StartsWith($source + '\',[StringComparison]::OrdinalIgnoreCase)) { throw 'Destination inside source.' }
    if (Get-Process flexsim,ArmEditor,FlexSimArm -ErrorAction SilentlyContinue) { throw 'Close FlexSim first.' }
    if (Get-ChildItem -LiteralPath $source -Recurse -Attributes ReparsePoint -Force | Select-Object -First 1) {
        throw 'Copy stopped because the source contains a link.'
    }
}
$build = Join-Path $env:TEMP ('FlexSimArmBuild' + [guid]::NewGuid().ToString('N'))
$null = New-Item -ItemType Directory -Path $build
Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'ArmEditor.c'),(Join-Path $PSScriptRoot 'App.manifest') -Destination $build
Push-Location -LiteralPath $build
try {
    '1 24 "App.manifest"' | Set-Content -LiteralPath 'App.rc' -Encoding ASCII
    & $windres App.rc -O coff -o App.res
    if ($LASTEXITCODE -ne 0) { throw 'Manifest build failed.' }
    & $cc -O1 -Wall -fno-optimize-sibling-calls '-Wl,--stack,33554432' -mwindows -municode -o FlexSimArm.exe ArmEditor.c App.res -luser32 -lbcrypt
    if ($LASTEXITCODE -ne 0) { throw 'Compilation failed.' }
} finally {
    Pop-Location
}
$built = Join-Path $build 'FlexSimArm.exe'
if ($BuildOnly) { Write-Output $built; return }

$null = New-Item -ItemType Directory -Path $dest
& robocopy.exe $source $dest /E /XJ /R:1 /W:1 /NFL /NDL /NP /NJH /NJS
if ($LASTEXITCODE -ge 8) { throw "Copy failed. Check available space and inspect $dest." }
$target = Join-Path $program 'FlexSimArm.exe'
if (Test-Path -LiteralPath $target) { throw 'Unexpected existing launcher.' }
Copy-Item -LiteralPath $built -Destination $target
$test = Start-Process -FilePath $target -ArgumentList '--check' -WorkingDirectory $program -WindowStyle Hidden -PassThru -Wait
if ($test.ExitCode -ne 0) { throw 'The copied engine failed launcher validation.' }
Write-Host "Ready. Open $target"

