<#
.SYNOPSIS
    Copies the Spark3D modules that Spark Assembler uses into third_party\spark3d, without changing them.
.DESCRIPTION
    Only modules on the list below may be copied. docs\THIRD_PARTY.md says why the others may not.
    Spark3D itself is only read.
.EXAMPLE
    scripts\update_spark3d.ps1 -Source D:\checkouts\SPARK3D -Commit 6d7c7e4ba8dc694831b311c62bae572de4038566
#>
param(
    [Parameter(Mandatory)] [string]$Source,
    [Parameter(Mandatory)] [ValidatePattern('^[0-9a-f]{40}$')] [string]$Commit
)

$ErrorActionPreference = 'Stop'
$modules = 'core\package', 'core\process', 'core\kernel', 'core\io', 'core\assembly', 'services\voice'
# The library of standard parts. The rest of this module depends on 'rocketry', which may not be copied.
$libraryFiles = @(
    'bearings', 'bolts', 'frames', 'library', 'profiles', 'threads' | ForEach-Object { "include\spark3d\generators\$_.hpp" }
    'bearing_shapes', 'extrusion_parts', 'library_rows', 'library_tables', 'modeled_threads', 'part_shapes', 'profile_tables',
    'shape_tools', 'slot_profiles' | ForEach-Object { "src\$_.hpp" }
    'bearing_shapes', 'bearings', 'bolts', 'extrusion_parts', 'frames', 'library', 'library_bearings', 'library_extrusion_hardware',
    'library_keys_and_seals', 'library_linear', 'library_lumber', 'library_materials', 'library_other_bearings',
    'library_pins_and_rings', 'library_tables', 'modeled_threads', 'part_shapes', 'profile_tables', 'profiles',
    'slot_profiles' | ForEach-Object { "src\$_.cpp" }
)
$target = Join-Path (Split-Path -Parent $PSScriptRoot) 'third_party\spark3d'

foreach ($module in $modules) {
    $from = Join-Path $Source $module
    if (-not (Test-Path (Join-Path $from 'CMakeLists.txt'))) { throw "There is no module '$module' in $Source." }
    $to = Join-Path $target (Split-Path -Leaf $module)
    if (Test-Path $to) { Remove-Item -Recurse -Force $to }
    Copy-Item -Recurse $from $to
}
$to = Join-Path $target 'generators'
if (Test-Path $to) { Remove-Item -Recurse -Force $to }
foreach ($file in $libraryFiles) {
    $copy = Join-Path $to $file
    New-Item -ItemType Directory -Force (Split-Path -Parent $copy) | Out-Null
    Copy-Item (Join-Path $Source "core\generators\$file") $copy
}
[IO.File]::WriteAllText((Join-Path $target 'COMMIT'), "$Commit`n")
Write-Host "Copied $($modules -join ', ') and the library of standard parts from commit $Commit."
