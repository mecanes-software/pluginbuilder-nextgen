#Requires -Version 5.1
<#
.SYNOPSIS
    Builds the portable distribution and compiles the Inno Setup installer.

.DESCRIPTION
    Rebuilds dist/portable (and optionally the ZIP) through make-release.ps1,
    checks that installer\PluginBuilderNextGen.iss uses the same version as
    PB_VERSION, then compiles the Windows installer with Inno Setup and copies
    it into dist/installer.

    Inno Setup 6 or 7 must be installed. ISCC.exe is found automatically in the
    standard Program Files locations, the registry or PATH. Use -Iscc to point
    to it explicitly.

.PARAMETER ExePath
    Path to the Release executable or its build directory, forwarded to
    make-release.ps1. Optional when a Release build is auto-detected.

.PARAMETER QtDir
    Qt kit directory, forwarded to make-release.ps1.

.PARAMETER Iscc
    Explicit path to ISCC.exe. Optional.

.PARAMETER UseExistingDist
    Skip make-release.ps1 and compile the installer from the existing
    dist/portable folder.

.PARAMETER Zip
    Also create the portable ZIP through make-release.ps1.

.EXAMPLE
    .\scripts\make-installer.ps1 -ExePath "C:\path\to\build-Release" -Zip

.EXAMPLE
    .\scripts\make-installer.ps1 -UseExistingDist
#>
[CmdletBinding()]
param(
    [string]$ExePath = "",
    [string]$QtDir = "C:\Qt\6.11.1\mingw_64",
    [string]$Iscc = "",
    [switch]$UseExistingDist,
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

function Find-Iscc {
    param([string]$ExplicitPath)

    if (-not [string]::IsNullOrWhiteSpace($ExplicitPath)) {
        if (-not (Test-Path -LiteralPath $ExplicitPath -PathType Leaf)) {
            Fail "ISCC.exe not found: $ExplicitPath"
        }
        return (Resolve-Path -LiteralPath $ExplicitPath).Path
    }

    $fromPath = Get-Command ISCC.exe -ErrorAction SilentlyContinue
    if ($fromPath) {
        return $fromPath.Source
    }

    $candidates = @()
    $uninstallRoots = @(
        "HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\*",
        "HKLM:\SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall\*",
        "HKCU:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\*"
    )
    Get-ItemProperty $uninstallRoots -ErrorAction SilentlyContinue |
        Where-Object { $_.DisplayName -match '^Inno Setup' -and $_.InstallLocation } |
        ForEach-Object {
            $candidates += (Join-Path $_.InstallLocation "ISCC.exe")
        }

    $candidates += @(
        "C:\Program Files (x86)\Inno Setup 6\ISCC.exe",
        "C:\Program Files\Inno Setup 6\ISCC.exe",
        "C:\Program Files (x86)\Inno Setup 7\ISCC.exe",
        "C:\Program Files\Inno Setup 7\ISCC.exe",
        (Join-Path $env:LOCALAPPDATA "Programs\Inno Setup 6\ISCC.exe"),
        (Join-Path $env:LOCALAPPDATA "Programs\Inno Setup 7\ISCC.exe")
    )

    foreach ($candidate in $candidates) {
        if (Test-Path -LiteralPath $candidate -PathType Leaf) {
            return (Resolve-Path -LiteralPath $candidate).Path
        }
    }

    Fail "ISCC.exe not found. Install Inno Setup 6/7 or pass -Iscc '<path-to-ISCC.exe>'."
}

# EN: Resolve ISCC.exe before touching anything.
# FR: Localiser ISCC.exe avant de modifier quoi que ce soit.
$isccPath = Find-Iscc -ExplicitPath $Iscc

$installerScript = Join-Path $repoRoot "installer\PluginBuilderNextGen.iss"
if (-not (Test-Path -LiteralPath $installerScript -PathType Leaf)) {
    Fail "Installer script not found: $installerScript"
}
$distPath = Join-Path $repoRoot "dist"
$portablePath = Join-Path $distPath "portable"

# EN: Rebuild dist/portable unless the caller wants to reuse it.
# FR: Reconstruire dist/portable sauf si l'appelant demande de le reutiliser.
if ($UseExistingDist) {
    if (-not (Test-Path -LiteralPath (Join-Path $portablePath "PluginBuilderNextGenApp.exe") -PathType Leaf)) {
        Fail "dist\portable\PluginBuilderNextGenApp.exe is missing. Run scripts\make-release.cmd first or omit -UseExistingDist."
    }
    Write-Host "Using existing dist\portable folder." -ForegroundColor DarkGray
} else {
    $releaseScript = Join-Path $PSScriptRoot "make-release.ps1"
    if (-not (Test-Path -LiteralPath $releaseScript -PathType Leaf)) {
        Fail "make-release.ps1 not found: $releaseScript"
    }
    $releaseParams = @{}
    if (-not [string]::IsNullOrWhiteSpace($ExePath)) {
        $releaseParams.ExePath = $ExePath
    }
    if (-not [string]::IsNullOrWhiteSpace($QtDir)) {
        $releaseParams.QtDir = $QtDir
    }
    if ($Zip) {
        $releaseParams.Zip = $true
    }
    & $releaseScript @releaseParams
}

# EN: Check that the installer version matches PB_VERSION.
# FR: Verifier que la version de l'installateur correspond a PB_VERSION.
$cmakeLists = Join-Path $repoRoot "PluginBuilderNextGen\CMakeLists.txt"
$cmakeText = Get-Content -LiteralPath $cmakeLists -Raw
if ($cmakeText -notmatch 'set\(PB_VERSION\s+"([^"]+)"\)') {
    Fail "Could not read PB_VERSION from $cmakeLists"
}
$pbVersion = $Matches[1]

$issText = Get-Content -LiteralPath $installerScript -Raw
if ($issText -notmatch '#define\s+MyAppVersion\s+"([^"]+)"') {
    Fail "Could not read MyAppVersion from $installerScript"
}
$issVersion = $Matches[1]

if ($pbVersion -ne $issVersion) {
    Fail "Version mismatch: PB_VERSION is '$pbVersion', MyAppVersion in installer is '$issVersion'. Update installer\PluginBuilderNextGen.iss."
}

# EN: Compile the installer with Inno Setup.
# FR: Compiler l'installateur avec Inno Setup.
$releaseDir = Join-Path $repoRoot "release"
New-Item -ItemType Directory -Path $releaseDir -Force | Out-Null

& $isccPath $installerScript
if ($LASTEXITCODE -ne 0) {
    Fail "ISCC.exe exited with code $LASTEXITCODE"
}

$setupPath = Join-Path $releaseDir "PluginBuilderNextGen-$issVersion-win64-setup.exe"
if (-not (Test-Path -LiteralPath $setupPath -PathType Leaf)) {
    Fail "Installer was not produced at $setupPath"
}

# EN: Also place the installer in dist/installer for local distribution.
# FR: Placer aussi l'installateur dans dist/installer pour la distribution locale.
$installerPath = Join-Path $distPath "installer"
New-Item -ItemType Directory -Path $installerPath -Force | Out-Null
$distSetupPath = Join-Path $installerPath "PluginBuilderNextGen-$issVersion-win64-setup.exe"
Copy-Item -LiteralPath $setupPath -Destination $distSetupPath -Force

Write-Host "Installer (release): $setupPath" -ForegroundColor Green
Write-Host "Installer (dist):    $distSetupPath" -ForegroundColor Green
