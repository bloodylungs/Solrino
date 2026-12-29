# Packs build\bin into Solrino-Setup.exe, a single self-contained installer.
# The setup uses the C# compiler that ships with Windows, the uninstaller the
# Visual Studio compiler the app itself is built with.
param(
    [string]$ProjectRoot = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path,
    [string]$Notes = '',
    # The release notes, one "- New ..." / "- Fixed ..." line per change. The
    # update card shows them in sections.
    [string]$NotesFile = ''
)

$ErrorActionPreference = 'Stop'
$bin = Join-Path $ProjectRoot 'build\bin'
$output = Join-Path $ProjectRoot 'build\Solrino-Setup.exe'
$work = Join-Path $ProjectRoot 'build\installer-work'
$csc = Join-Path $env:WINDIR 'Microsoft.NET\Framework64\v4.0.30319\csc.exe'

if (-not (Test-Path (Join-Path $bin 'Solrino.exe'))) { throw "Build Solrino first: $bin\Solrino.exe is missing." }
if (-not (Test-Path $csc)) { throw "The C# compiler wasn't found at $csc" }
if (Test-Path $work) { Remove-Item $work -Recurse -Force -Confirm:$false }
New-Item -ItemType Directory -Path $work | Out-Null

# A test copy could leave these behind. They'd change how a friend's copy runs.
foreach ($name in 'modes', 'portable', 'Settings', 'Logs', 'Cache', 'Crashes', 'Misc') {
    if (Test-Path (Join-Path $bin $name)) { throw "$bin\$name exists. Remove it before packaging." }
}

# Only the app itself: leftover test builds in the folder stay out of the setup
$items = Get-ChildItem $bin | Where-Object { $_.PSIsContainer -or $_.Extension -ne '.exe' -or $_.Name -eq 'Solrino.exe' }
$items = $items | Where-Object { $_.Extension -ne '.pdb' }
$zip = Join-Path $work 'app.zip'
Compress-Archive -Path $items.FullName -DestinationPath $zip -CompressionLevel Optimal

$versionFile = Get-Content (Join-Path $ProjectRoot 'src\common\SolrinoVersion.hpp') -Raw
if ($versionFile -notmatch '#define SOLRINO_VERSION "([0-9.]+)"') { throw 'SOLRINO_VERSION was not found.' }
$version = $Matches[1]

# File details Windows shows for the setup and uninstaller (Properties > Details).
# Unlabelled programs look more suspicious to antivirus.
function Write-FileDetails([string]$path, [string]$title) {
    $year = (Get-Date).Year
    Set-Content $path -Encoding UTF8 -Value @"
using System.Reflection;
[assembly: AssemblyTitle("$title")]
[assembly: AssemblyDescription("$title")]
[assembly: AssemblyCompany("Solrino")]
[assembly: AssemblyProduct("Solrino")]
[assembly: AssemblyCopyright("Solrino contributors $year")]
[assembly: AssemblyVersion("$version.0")]
[assembly: AssemblyFileVersion("$version.0")]
[assembly: AssemblyInformationalVersion("$version")]
"@
}
$setupDetails = Join-Path $work 'SetupDetails.cs'
Write-FileDetails $setupDetails 'Solrino Setup'

# The uninstaller the setup puts next to the app
$uninstaller = Join-Path $work 'uninstall.exe'
$numbers = ($version -replace '\.', ',') + ',0'
$icon = (Join-Path $ProjectRoot 'resources\icon.ico') -replace '\\', '/'
Set-Content (Join-Path $work 'uninstall.rc') -Encoding ASCII -Value @"
#include <winver.h>
1 ICON "$icon"
VS_VERSION_INFO VERSIONINFO
FILEVERSION $numbers
PRODUCTVERSION $numbers
FILEOS VOS__WINDOWS32
FILETYPE VFT_APP
BEGIN
  BLOCK "StringFileInfo"
  BEGIN
    BLOCK "040904b0"
    BEGIN
      VALUE "CompanyName", "Solrino"
      VALUE "FileDescription", "Solrino Uninstall"
      VALUE "FileVersion", "$version"
      VALUE "InternalName", "Uninstall Solrino"
      VALUE "LegalCopyright", "Solrino contributors $((Get-Date).Year)"
      VALUE "OriginalFilename", "Uninstall Solrino.exe"
      VALUE "ProductName", "Solrino"
      VALUE "ProductVersion", "$version"
    END
  END
  BLOCK "VarFileInfo"
  BEGIN
    VALUE "Translation", 0x409, 1200
  END
END
"@
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$studio = if (Test-Path $vswhere) { & $vswhere -latest -products * -property installationPath } else { $null }
if (-not $studio) { $studio = Join-Path $env:ProgramFiles 'Microsoft Visual Studio\18\Community' }
$vcvars = Join-Path $studio 'VC\Auxiliary\Build\vcvars64.bat'
if (-not (Test-Path $vcvars)) { throw "Visual Studio's compiler wasn't found at $vcvars" }
$steps = Join-Path $work 'uninstall.cmd'
Set-Content $steps -Encoding ASCII -Value @"
@echo off
call "$vcvars" >nul 2>nul
cd /d "$work"
rc /nologo /fo uninstall.res uninstall.rc || exit /b 1
cl /nologo /std:c++20 /O2 /MT /EHsc /W4 /DUNICODE /D_UNICODE /Founinstall.obj "$(Join-Path $PSScriptRoot 'SolrinoUninstall.cpp')" uninstall.res /Fe:"$uninstaller" /link /SUBSYSTEM:WINDOWS /MANIFEST:EMBED /MANIFESTUAC:NO /MANIFESTINPUT:"$(Join-Path $PSScriptRoot 'uninstall.manifest')" user32.lib shell32.lib ole32.lib advapi32.lib || exit /b 1
"@
$result = & cmd /c $steps
if ($LASTEXITCODE -ne 0 -or -not (Test-Path $uninstaller)) {
    $result | ForEach-Object { "$_" } | Select-Object -First 30
    throw 'Compiling the uninstaller failed.'
}

if (Test-Path $output) { Remove-Item $output -Force -Confirm:$false }
$arguments = @(
    '/nologo', '/optimize+', '/target:winexe', '/platform:anycpu',
    "/out:$output",
    "/win32icon:$(Join-Path $ProjectRoot 'resources\icon.ico')",
    "/win32manifest:$(Join-Path $PSScriptRoot 'setup.manifest')",
    "/resource:$zip,app.zip",
    "/resource:$(Join-Path $ProjectRoot 'resources\icon.png'),logo.png",
    "/resource:$uninstaller,uninstall.exe",
    '/r:System.dll', '/r:System.Core.dll', '/r:System.Drawing.dll', '/r:System.Windows.Forms.dll',
    '/r:System.IO.Compression.dll',
    $setupDetails, (Join-Path $PSScriptRoot 'SolrinoSetup.cs')
)
$result = & $csc @arguments 2>&1
if ($LASTEXITCODE -ne 0 -or -not (Test-Path $output)) {
    $result | ForEach-Object { "$_" } | Select-Object -First 30
    throw 'Compiling the installer failed.'
}
Remove-Item $work -Recurse -Force -Confirm:$false
"Created $output ($([int]((Get-Item $output).Length / 1MB)) MB)"

# What the app's updater reads. See RELEASING.md.
$manifest = [ordered]@{ version = $version; sha256 = (Get-FileHash $output -Algorithm SHA256).Hash.ToLower(); notes = $Notes }

# Each change for the card's sections: its kind, a short title from the first
# sentence (without the "New"/"Fixed" word, which the section already says), and
# the rest as detail. Older copies ignore this and show the notes.
if ($NotesFile) {
    $changes = @()
    # Under a "## New", "## Improved", "## Fixed" or "## Removed" heading, lines
    # are "- **Title:** detail" and don't need the word in front
    $section = ''
    foreach ($line in Get-Content $NotesFile -Encoding UTF8) {
        if ($line -match '^#+\s+(\w+)') { $section = $Matches[1].ToLower(); continue }
        if ($line -notmatch '^\s*[-*]\s+(.+)$') { continue }
        $text = $Matches[1].Trim()
        if ($section -and $text -match '^\*\*(.+?):?\*\*\s*(.*)$') {
            $title = $Matches[1]; $detail = $Matches[2]
            $kind = if ($section -in 'new', 'fixed', 'removed') { $section } else { 'changed' }
            $changes += [ordered]@{ kind = $kind; title = $title; detail = $detail }
            continue
        }
        $kind = 'changed'
        if ($text -match '^(New|Added|Add)\b') { $kind = 'new' }
        elseif ($text -match '^(Fixed|Fix)\b') { $kind = 'fixed' }
        elseif ($text -match '^(Removed|Remove)\b') { $kind = 'removed' }
        $sentences = [regex]::Split($text, '(?<=[.!?])\s+')
        $title = $sentences[0] -replace '^(New|Added|Add|Fixed|Fix|Removed|Remove)\s+', '' -replace '[.!]$', ''
        if ($title.Length -gt 0) { $title = $title.Substring(0, 1).ToUpper() + $title.Substring(1) }
        # Everything after the title, not only the next sentence
        $detail = if ($sentences.Count -gt 1) { ($sentences[1..($sentences.Count - 1)] -join ' ') } else { '' }
        $changes += [ordered]@{ kind = $kind; title = $title; detail = $detail }
    }
    $manifest.changes = $changes
}

$manifestPath = Join-Path $ProjectRoot 'build\solrino-update.json'
[IO.File]::WriteAllText($manifestPath, ($manifest | ConvertTo-Json -Depth 4))
"Created $manifestPath for version $version"
