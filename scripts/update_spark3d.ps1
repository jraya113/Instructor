<#
.SYNOPSIS
    Copies the Spark3D modules that Instructor uses into third_party\spark3d, without changing them.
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
$modules = 'package', 'process', 'kernel', 'io', 'assembly'
$target = Join-Path (Split-Path -Parent $PSScriptRoot) 'third_party\spark3d'

foreach ($module in $modules) {
    $from = Join-Path $Source "core\$module"
    if (-not (Test-Path (Join-Path $from 'CMakeLists.txt'))) { throw "There is no module '$module' in $Source." }
    $to = Join-Path $target $module
    if (Test-Path $to) { Remove-Item -Recurse -Force $to }
    Copy-Item -Recurse $from $to
}
[IO.File]::WriteAllText((Join-Path $target 'COMMIT'), "$Commit`n")
Write-Host "Copied $($modules -join ', ') from commit $Commit."
