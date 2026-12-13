#Requires -Version 5.1
<#
.SYNOPSIS
    Builds a portable Windows release package for Plugin Builder Next Gen.

.DESCRIPTION
    Configures a Release build with MinGW, compiles the application, installs
    it into dist/, deploys the Qt runtime and QML modules with windeployqt,
    copies the licence and README files, and optionally creates a versioned
    ZIP under release/.

    The output is a portable folder: no installer and no code signing are
    performed. See docs/en/build-and-test.md for the manual equivalent.

.PARAMETER QtDir
    Qt kit directory, for example C:\Qt\6.11.1\mingw_64.

.PARAMETER MinGwDir
    MinGW toolchain directory, for example C:\Qt\Tools\mingw1310_64.

.PARAMETER CMake
    Path to cmake.exe.

.PARAMETER BuildDir
    Release build tree. Removed and recreated on every run.

.PARAMETER DistDir
    Portable package folder. Removed and recreated on every run.

.PARAMETER ReleaseDir
    Folder that receives the versioned ZIP.

.PARAMETER SkipZip
    Keep the deployed folder but do not create the ZIP.

.EXAMPLE
    .\scripts\build-release.ps1

.EXAMPLE
    .\scripts\build-release.ps1 -QtDir C:\Qt\6.9.3\mingw_64 -SkipZip
#>
[CmdletBinding()]
param(
    [string]$QtDir      = "C:\Qt\6.11.1\mingw_64",
    [string]$MinGwDir   = "C:\Qt\Tools\mingw1310_64",
    [string]$CMake      = "C:\Qt\Tools\CMake_64\bin\cmake.exe",
    [string]$BuildDir   = "build-release",
    [string]$DistDir    = "dist",
    [string]$ReleaseDir = "release",
    [switch]$SkipZip
)

$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

function Assert-FileExists {
    param([string]$Path, [string]$Label)
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) {
        throw "$Label not found: $Path"
    }
}

function Invoke-Checked {
    param([string]$Program, [string[]]$Arguments)
    & $Program @Arguments
    if ($LASTEXITCODE -ne 0) {
        throw "$Program failed with exit code $LASTEXITCODE"
    }
}

Assert-FileExists $CMake "CMake"
Assert-FileExists (Join-Path $QtDir "bin\windeployqt.exe") "windeployqt"
Assert-FileExists (Join-Path $MinGwDir "bin\g++.exe") "MinGW g++"

$source = Join-Path $root "PluginBuilderNextGen"
$buildPath = Join-Path $root $BuildDir
$distPath = Join-Path $root $DistDir
$releasePath = Join-Path $root $ReleaseDir

$cmakeLists = Get-Content (Join-Path $source "CMakeLists.txt") -Raw
if ($cmakeLists -notmatch 'set\(PB_VERSION\s+"([^"]+)"\)') {
    throw "Could not read PB_VERSION from $source\CMakeLists.txt"
}
$version = $Matches[1]

Write-Host "Plugin Builder Next Gen $version - Windows x64 release" -ForegroundColor Cyan

# The MinGW bin directory must be on PATH for cc1plus and the linker.
$env:PATH = (Join-Path $MinGwDir "bin") + ";" + $env:PATH

if (Test-Path -LiteralPath $buildPath) {
    Write-Host "Removing previous build tree: $buildPath"
    Remove-Item -LiteralPath $buildPath -Recurse -Force
}
if (Test-Path -LiteralPath $distPath) {
    Write-Host "Removing previous package folder: $distPath"
    Remove-Item -LiteralPath $distPath -Recurse -Force
}

Write-Host "Configuring Release..."
Invoke-Checked $CMake @(
    "-S", $source,
    "-B", $buildPath,
    "-G", "MinGW Makefiles",
    "-DCMAKE_BUILD_TYPE=Release",
    "-DCMAKE_PREFIX_PATH=$QtDir",
    "-DCMAKE_C_COMPILER=$(Join-Path $MinGwDir 'bin\gcc.exe')",
    "-DCMAKE_CXX_COMPILER=$(Join-Path $MinGwDir 'bin\g++.exe')",
    "-DCMAKE_MAKE_PROGRAM=$(Join-Path $MinGwDir 'bin\mingw32-make.exe')",
    "-DBUILD_PB_TESTS=OFF"
)

Write-Host "Building..."
Invoke-Checked $CMake @(
    "--build", $buildPath,
    "--target", "PluginBuilderNextGenApp",
    "--parallel", "$([Environment]::ProcessorCount)"
)

Write-Host "Installing to $distPath..."
Invoke-Checked $CMake @("--install", $buildPath, "--prefix", $distPath)

Write-Host "Deploying Qt runtime and QML modules..."
$appExe = Join-Path $distPath "bin\PluginBuilderNextGenApp.exe"
Assert-FileExists $appExe "Application executable"
Invoke-Checked (Join-Path $QtDir "bin\windeployqt.exe") @(
    "--release",
    "--compiler-runtime",
    "--qmldir", (Join-Path $source "PluginBuilderNextGenContent"),
    $appExe
)

foreach ($extra in @("LICENSE", "README.md", "README_FR.md")) {
    $sourceFile = Join-Path $root $extra
    if (Test-Path -LiteralPath $sourceFile -PathType Leaf) {
        Copy-Item -LiteralPath $sourceFile -Destination $distPath -Force
    }
}

Write-Host "Verifying the deployed package..."
$env:PATH = "C:\Windows\System32;C:\Windows"
$env:QT_QPA_PLATFORM = "windows"
$process = Start-Process -FilePath $appExe -PassThru -WindowStyle Hidden
Start-Sleep -Seconds 4
if ($process.HasExited) {
    throw "The deployed application exited immediately with code $($process.ExitCode)"
}
Stop-Process -Id $process.Id -Force
Remove-Item Env:QT_QPA_PLATFORM -ErrorAction SilentlyContinue

if (-not $SkipZip) {
    New-Item -ItemType Directory -Path $releasePath -Force | Out-Null
    $zipPath = Join-Path $releasePath "PluginBuilderNextGen-$version-win64.zip"
    if (Test-Path -LiteralPath $zipPath) {
        Remove-Item -LiteralPath $zipPath -Force
    }
    Write-Host "Creating $zipPath..."
    Compress-Archive -Path (Join-Path $distPath "*") -DestinationPath $zipPath -CompressionLevel Optimal
    Write-Host "ZIP: $zipPath" -ForegroundColor Green
}

Write-Host "Portable package: $distPath" -ForegroundColor Green
Write-Host "Executable: $appExe" -ForegroundColor Green
