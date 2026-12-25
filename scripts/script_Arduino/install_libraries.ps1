# 2026 - by Jay Fox
# Created with Claude MCP for Lattice XO4 and Arduino MKR
# resources : https://github.com/javos65/XO4_Companion_Archive
#
# install_libraries.ps1 - packs every library in Arduino_library (XO4Companion, ZMT6Gamepad_nRF52840,
# ZMT6_Blue32) as a standard Arduino library ZIP (Arduino_library\dist\<name>-<version>.zip, root
# folder = library name) and installs
# it in the arduino-cli sketchbook "libraries" folder, the same place as "Add .ZIP Library" in the IDE.
# An installed older copy goes to the Recycle Bin first.
#
# Usage:  .\install_libraries.ps1              all libraries
#         .\install_libraries.ps1 XO4Companion  one library
param([string[]]$Name)

$ErrorActionPreference = 'Stop'
$cli  = 'C:\Program Files\Arduino CLI\arduino-cli.exe'
$here = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..\Arduino_library'))   # the master library folder
$dist = Join-Path $here 'dist'
$user = (& $cli config get directories.user | Where-Object { $_.Trim() } | Select-Object -Last 1).Trim()   # skips blank lines
$libs = Join-Path $user 'libraries'
New-Item -ItemType Directory -Force $dist, $libs | Out-Null
Add-Type -AssemblyName Microsoft.VisualBasic

foreach ($dir in Get-ChildItem $here -Directory | Where-Object { Test-Path (Join-Path $_.FullName 'library.properties') }) {
    if ($Name -and $Name -notcontains $dir.Name) { continue }
    $props = @{}
    Get-Content (Join-Path $dir.FullName 'library.properties') | Where-Object { $_ -match '^\s*([^#=]+)=(.*)$' } |
        ForEach-Object { $props[$Matches[1].Trim()] = $Matches[2].Trim() }
    if ($props['name'] -ne $dir.Name) { throw "$($dir.Name): name= in library.properties must match the folder name" }
    $zip = Join-Path $dist ("{0}-{1}.zip" -f $props['name'], $props['version'])
    if (Test-Path $zip) { Remove-Item $zip }
    Compress-Archive -Path $dir.FullName -DestinationPath $zip      # root folder inside the ZIP = library name

    $dst = Join-Path $libs $dir.Name
    if (Test-Path $dst) {
        [Microsoft.VisualBasic.FileIO.FileSystem]::DeleteDirectory($dst, 'OnlyErrorDialogs', 'SendToRecycleBin')
    }
    Expand-Archive -Path $zip -DestinationPath $libs
    "{0} {1} -> {2}" -f $props['name'], $props['version'], $dst
}
& $cli lib list | Select-String -Pattern '^(Name|XO4Companion|ZMT6Gamepad_nRF52840|ZMT6_Blue32)\b'
