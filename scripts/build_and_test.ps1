<#
.SYNOPSIS
    Builds Spark Assembler on this computer and runs all tests.
.EXAMPLE
    scripts\build_and_test.ps1
    scripts\build_and_test.ps1 -Preset windows-debug
.EXAMPLE
    scripts\build_and_test.ps1 -Jobs 4 -Tests WithoutWindows
    Leaves room for other work: at most 4 things at once, and no test opens a window on the screen.
#>
param(
    [ValidateSet('windows-release', 'windows-debug')]
    [string]$Preset = 'windows-release',
    [ValidateRange(1, 256)]
    [int]$Jobs = [Environment]::ProcessorCount,
    [ValidateSet('All', 'WithoutWindows', 'OnlyWindows')]
    [string]$Tests = 'All'
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot

# CMake and Ninja come with Visual Studio, so nothing has to be on PATH.
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
if (-not (Test-Path $vswhere)) { throw 'Visual Studio is not installed.' }
$studio = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $studio) { throw 'Visual Studio has no C++ tools. Add "Desktop development with C++" in its installer.' }

# Take over the variables that the developer command prompt sets.
cmd /c "`"$studio\VC\Auxiliary\Build\vcvars64.bat`" >nul && set" | ForEach-Object {
    if ($_ -match '^([^=]+)=(.*)$') { Set-Item -Path "Env:$($Matches[1])" -Value $Matches[2] }
}
$tools = "$studio\Common7\IDE\CommonExtensions\Microsoft\CMake"
$env:PATH = "$tools\CMake\bin;$tools\Ninja;$env:PATH"

# Set after vcvars64.bat, which points VCPKG_ROOT to the copy inside Visual Studio.
$env:VCPKG_ROOT = if ($env:INSTRUCTOR_VCPKG) { $env:INSTRUCTOR_VCPKG } else { 'C:\vcpkg' }
if (-not (Test-Path "$env:VCPKG_ROOT\vcpkg.exe")) { throw "vcpkg is not in $env:VCPKG_ROOT. Set INSTRUCTOR_VCPKG to its folder." }

$env:VCPKG_MAX_CONCURRENCY = $Jobs
$which = switch ($Tests) {
    'WithoutWindows' { '--label-exclude', 'window' }
    'OnlyWindows' { '--label-regex', 'window' }
    default { @() }
}

function Invoke-Step([string]$name, [scriptblock]$command) {
    Write-Host "== $name"
    & $command
    if ($LASTEXITCODE -ne 0) { throw "$name failed with code $LASTEXITCODE." }
}

Push-Location $root
try {
    Invoke-Step 'Configure' { cmake --preset $Preset }
    Invoke-Step 'Build' { cmake --build --preset $Preset --parallel $Jobs -- -k 0 } # Lists the errors of all files at once
    Invoke-Step 'Test' { ctest --preset $Preset --parallel ([Math]::Min($Jobs, 8)) @which }
    Write-Host "== All done. The apps are in build\$Preset\bin"
} finally {
    Pop-Location
}
