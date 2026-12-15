#Requires -Version 5.1
<#
.SYNOPSIS
    Updates the release version in the project files.

.DESCRIPTION
    Sets PB_VERSION in PluginBuilderNextGen\CMakeLists.txt and MyAppVersion in
    installer\PluginBuilderNextGen.iss, then updates the versioned release file
    names in README.md, README_FR.md and the build documentation.

    Used by the GitHub Actions release workflow. The script only edits files;
    it does not commit, tag or push anything.

.PARAMETER Version
    Release version in X.Y.Z format, without leading v.

.PARAMETER RepoRoot
    Optional repository root override for local testing. Defaults to the parent
    of the scripts folder.

.EXAMPLE
    .\scripts\bump-version.ps1 -Version 1.0.0
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [string]$Version,
    [string]$RepoRoot = ""
)

$ErrorActionPreference = "Stop"

$Version = $Version.Trim()
if ($Version -notmatch '^\d+\.\d+\.\d+$') {
    throw "Invalid version '$Version'. Use X.Y.Z without leading v."
}

if ([string]::IsNullOrWhiteSpace($RepoRoot)) {
    $RepoRoot = Split-Path -Parent $PSScriptRoot
}
$RepoRoot = (Resolve-Path -LiteralPath $RepoRoot).Path

function Read-Text {
    param([string]$RelativePath)
    $path = Join-Path $RepoRoot $RelativePath
    if (-not (Test-Path -LiteralPath $path -PathType Leaf)) {
        throw "File not found: $path"
    }
    return [System.IO.File]::ReadAllText($path)
}

function Write-Text {
    param([string]$RelativePath, [string]$Content)
    $path = Join-Path $RepoRoot $RelativePath
    [System.IO.File]::WriteAllText(
        $path,
        $Content,
        (New-Object System.Text.UTF8Encoding($false))
    )
}

# EN: Update PB_VERSION and read the previous version.
# FR: Mettre a jour PB_VERSION et lire la version precedente.
$cmakeText = Read-Text "PluginBuilderNextGen\CMakeLists.txt"
if ($cmakeText -notmatch 'set\(PB_VERSION\s+"([^"]+)"\)') {
    throw "Could not read PB_VERSION from PluginBuilderNextGen\CMakeLists.txt"
}
$oldVersion = $Matches[1]
$newCmakeText = $cmakeText -replace 'set\(PB_VERSION\s+"[^"]+"\)', ('set(PB_VERSION "' + $Version + '")')
if ($newCmakeText -ne $cmakeText) {
    Write-Text "PluginBuilderNextGen\CMakeLists.txt" $newCmakeText
}

# EN: Update MyAppVersion in the Inno Setup script.
# FR: Mettre a jour MyAppVersion dans le script Inno Setup.
$issText = Read-Text "installer\PluginBuilderNextGen.iss"
$newIssText = $issText -replace '#define\s+MyAppVersion\s+"[^"]+"', ('#define MyAppVersion "' + $Version + '"')
if ($newIssText -ne $issText) {
    Write-Text "installer\PluginBuilderNextGen.iss" $newIssText
}

# EN: Update versioned release file names in the documentation examples.
# FR: Mettre a jour les noms de fichiers de release dans les exemples de doc.
$docFiles = @(
    "README.md",
    "README_FR.md",
    "docs\en\build-and-test.md",
    "docs\fr\build-and-test.md"
)
foreach ($docFile in $docFiles) {
    $text = Read-Text $docFile
    $newText = $text.Replace(
        "PluginBuilderNextGen-$oldVersion",
        "PluginBuilderNextGen-$Version"
    )
    if ($newText -ne $text) {
        Write-Text $docFile $newText
    }
}

Write-Host "Version updated: $oldVersion -> $Version"
