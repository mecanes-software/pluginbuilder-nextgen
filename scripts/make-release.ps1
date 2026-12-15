#Requires -Version 5.1
<#
.SYNOPSIS
    Creates a portable Windows distribution folder from a Release build.

.DESCRIPTION
    Recreates dist/ at the repository root, copies PluginBuilderNextGenApp.exe
    into it, runs windeployqt next to the executable, then copies LICENSE,
    README.md, README_FR.md and docs/images/.

    The Release executable must already exist. Pass -ExePath explicitly, or let
    the script look for PluginBuilderNextGenApp.exe in a Release build directory
    under the repository or its parent.

    Use -Zip to also create release/PluginBuilderNextGen-<version>-win64.zip,
    ready to attach to a GitHub Release.

.PARAMETER ExePath
    Path to the Release executable, or to its build directory. Optional when a
    Release build directory is found next to the repository.

.PARAMETER QtDir
    Qt kit directory, for example C:\Qt\6.11.1\mingw_64.

.PARAMETER DistDir
    Output folder, relative to the repository root. Default: dist.

.PARAMETER Zip
    Also create release/PluginBuilderNextGen-<version>-win64.zip.

.EXAMPLE
    .\scripts\make-release.ps1 -ExePath "C:\path\to\build-Release"

.EXAMPLE
    .\scripts\make-release.ps1 -QtDir C:\Qt\6.9.3\mingw_64 -Zip
#>
[CmdletBinding()]
param(
    [string]$ExePath = "",
    [string]$QtDir = "C:\Qt\6.11.1\mingw_64",
    [string]$DistDir = "dist",
    [switch]$Zip
)

$ErrorActionPreference = "Stop"
$repoRoot = Split-Path -Parent $PSScriptRoot
Set-Location $repoRoot

function Fail {
    param([string]$Message)
    Write-Host "ERROR: $Message" -ForegroundColor Red
    exit 1
}

function Invoke-Checked {
    param([string]$Program, [string[]]$Arguments)
    & $Program @Arguments
    if ($LASTEXITCODE -ne 0) {
        Fail "$Program exited with code $LASTEXITCODE"
    }
}

# EN: Validate the Qt kit and locate windeployqt.
# FR: Valider le kit Qt et localiser windeployqt.
$windeployqt = Join-Path $QtDir "bin\windeployqt.exe"
if (-not (Test-Path -LiteralPath $windeployqt -PathType Leaf)) {
    Fail "windeployqt.exe not found under '$QtDir\bin'. Pass -QtDir '<Qt-kit-dir>'."
}

# EN: Resolve the Release executable, either explicit or auto-detected.
# FR: Resoudre l'executable Release, explicite ou detecte automatiquement.
if ([string]::IsNullOrWhiteSpace($ExePath)) {
    $candidates = @()
    $searchRoots = @($repoRoot)
    $parent = Split-Path -Parent $repoRoot
    if ($parent -and $parent -ne $repoRoot) {
        $searchRoots += $parent
    }

    foreach ($base in $searchRoots) {
        Get-ChildItem -LiteralPath $base -Directory -ErrorAction SilentlyContinue |
            Where-Object { $_.Name -match 'release' -and $_.Name -notmatch '^(dist|release)$' } |
            ForEach-Object {
                $candidate = Join-Path $_.FullName "PluginBuilderNextGenApp.exe"
                if (Test-Path -LiteralPath $candidate -PathType Leaf) {
                    $candidates += Get-Item -LiteralPath $candidate
                }
            }
    }

    if ($candidates.Count -eq 0) {
        Fail "No Release build found. Pass -ExePath '<Qt-Creator-build-dir>\PluginBuilderNextGenApp.exe'."
    }

    $ExePath = ($candidates | Sort-Object LastWriteTime -Descending | Select-Object -First 1).FullName
} else {
    if (Test-Path -LiteralPath $ExePath -PathType Container) {
        $ExePath = Join-Path $ExePath "PluginBuilderNextGenApp.exe"
    }
    if (-not (Test-Path -LiteralPath $ExePath -PathType Leaf)) {
        Fail "Executable not found: $ExePath"
    }
    $ExePath = (Resolve-Path -LiteralPath $ExePath).Path
}

if ([System.IO.Path]::GetFileName($ExePath) -ne "PluginBuilderNextGenApp.exe") {
    Fail "Expected PluginBuilderNextGenApp.exe, got '$ExePath'."
}

# EN: Recreate the distribution folder and copy only the executable.
# FR: Recreer le dossier de distribution et copier uniquement l'executable.
$distPath = Join-Path $repoRoot $DistDir
if (Test-Path -LiteralPath $distPath) {
    Remove-Item -LiteralPath $distPath -Recurse -Force
}
New-Item -ItemType Directory -Path $distPath -Force | Out-Null
Copy-Item -LiteralPath $ExePath -Destination (Join-Path $distPath "PluginBuilderNextGenApp.exe") -Force

# EN: Deploy Qt runtime, plugins and QML modules next to the executable.
# FR: Deployer le runtime Qt, les plugins et les modules QML a cote de l'executable.
$qmldir = Join-Path $repoRoot "PluginBuilderNextGen\PluginBuilderNextGenContent"
Push-Location $distPath
try {
    Invoke-Checked $windeployqt @(
        "--release",
        "--compiler-runtime",
        "--qmldir", $qmldir,
        ".\PluginBuilderNextGenApp.exe"
    )
} finally {
    Pop-Location
}

# EN: Copy the licence, README files and screenshot assets.
# FR: Copier la licence, les README et les images de capture.
foreach ($name in @("LICENSE", "README.md", "README_FR.md")) {
    $sourceFile = Join-Path $repoRoot $name
    if (Test-Path -LiteralPath $sourceFile -PathType Leaf) {
        Copy-Item -LiteralPath $sourceFile -Destination $distPath -Force
    }
}

$imagesDir = Join-Path $repoRoot "docs\images"
if (Test-Path -LiteralPath $imagesDir -PathType Container) {
    $docsTarget = Join-Path $distPath "docs"
    New-Item -ItemType Directory -Path $docsTarget -Force | Out-Null
    Copy-Item -LiteralPath $imagesDir -Destination $docsTarget -Recurse -Force
}

Write-Host "Release folder: $distPath" -ForegroundColor Green
Write-Host "Executable:     $(Join-Path $distPath 'PluginBuilderNextGenApp.exe')" -ForegroundColor Green

# EN: Optionally create the versioned ZIP used by GitHub Releases.
# FR: Creer optionnellement le ZIP versionne utilise par GitHub Releases.
if ($Zip) {
    $cmakeLists = Join-Path $repoRoot "PluginBuilderNextGen\CMakeLists.txt"
    $cmakeText = Get-Content -LiteralPath $cmakeLists -Raw
    if ($cmakeText -notmatch 'set\(PB_VERSION\s+"([^"]+)"\)') {
        Fail "Could not read PB_VERSION from $cmakeLists"
    }
    $version = $Matches[1]

    $releaseDir = Join-Path $repoRoot "release"
    New-Item -ItemType Directory -Path $releaseDir -Force | Out-Null
    $zipPath = Join-Path $releaseDir "PluginBuilderNextGen-$version-win64.zip"
    if (Test-Path -LiteralPath $zipPath) {
        Remove-Item -LiteralPath $zipPath -Force
    }

    Compress-Archive -Path (Join-Path $distPath "*") -DestinationPath $zipPath -CompressionLevel Optimal
    Write-Host "ZIP:           $zipPath" -ForegroundColor Green
} else {
    Write-Host "Add -Zip to also create release\PluginBuilderNextGen-<version>-win64.zip." -ForegroundColor DarkGray
}
