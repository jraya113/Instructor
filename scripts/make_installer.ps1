# Makes the Windows installer from the ZIP file of pack_windows.ps1, so that both hold the same programs. It publishes nothing.
#
#   powershell -ExecutionPolicy Bypass -File scripts\make_installer.ps1 -Test
#
# -Test makes a second installer with the same files, which calls itself "Spark Assembler Test" and is not compressed. It installs
# that one into build\pack, starts both apps and uninstalls it again. A Spark Assembler on this computer is not touched.
param([switch]$Test)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$pack = "$root\build\pack"
. "$PSScriptRoot\version.ps1"
$version = Get-ProgramVersion $root
$folder = "SparkAssembler-$version-windows-x64"
$setup = "$pack\$folder-setup.exe"
$testSetup = "$pack\setup for the test.exe"
$source = "$pack\for the installer\$folder"
$nsisVersion = '3.13'
$nsisSha256 = 'ba63dffc4410ee89193e1cb5a41989991bd77c61068da17e3156d136b7b0b3d8'
$nsis = "$root\build\tools\nsis-$nsisVersion\nsis-$nsisVersion"
$uninstallKey = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\Spark Assembler Test'
$classes = 'HKCU:\Software\Spark Assembler Test\Classes'

Add-Type -AssemblyName System.IO.Compression.FileSystem

function Get-Nsis {
    if (Test-Path "$nsis\makensis.exe") { return }
    $download = "$root\build\tools\nsis-$nsisVersion.zip"
    New-Item -ItemType Directory -Force (Split-Path $download) | Out-Null
    & "$env:SystemRoot\System32\curl.exe" --fail --silent --show-error --location --proto-redir =https -o $download `
        "https://downloads.sourceforge.net/project/nsis/NSIS%203/$nsisVersion/nsis-$nsisVersion.zip"
    if ($LASTEXITCODE) { throw 'NSIS could not be downloaded' }
    if ((Get-FileHash $download).Hash -ne $nsisSha256) { throw 'The download of NSIS has a wrong checksum' }
    [IO.Compression.ZipFile]::ExtractToDirectory($download, "$root\build\tools\nsis-$nsisVersion")
}

function Expand-Package {
    $parent = Split-Path $source
    if (Test-Path $parent) { Remove-Item -Recurse -Force $parent } # Only this script makes it.
    [IO.Compression.ZipFile]::ExtractToDirectory("$pack\$folder.zip", $parent)
    Confirm-ProgramVersion $version "$source\SparkAssemblerAuthor.exe", "$source\SparkAssemblerOperator.exe"
    Copy-Item "$nsis\COPYING" "$source\licenses\nsis.txt"
    # The one in an older ZIP file may not know the installer.
    $text = [IO.File]::ReadAllText("$root\packaging\windows\READ ME FIRST.txt").Replace("`r`n", "`n").Replace("`n", "`r`n")
    [IO.File]::WriteAllText("$source\READ ME FIRST.txt", $text)
}

# In NSIS, $ starts a variable.
function ConvertTo-NsisPath($path) { '"$INSTDIR' + $path.Substring($source.Length).Replace('$', '$$') + '"' }

# Commands that delete the files and folders of the package, and nothing else
function Write-UninstallList($file) {
    $lines = @(Get-ChildItem $source -Recurse -File | ForEach-Object { "Delete $(ConvertTo-NsisPath $_.FullName)" })
    $lines += Get-ChildItem $source -Recurse -Directory | Sort-Object { $_.FullName.Length } -Descending |
        ForEach-Object { "RMDir $(ConvertTo-NsisPath $_.FullName)" }
    [IO.File]::WriteAllLines($file, $lines)
}

function New-Installer($output, [string[]]$more = @()) {
    $list = "$pack\uninstall-list.nsh"
    Write-UninstallList $list
    $size = [int]((Get-ChildItem $source -Recurse -File | Measure-Object Length -Sum).Sum / 1KB)
    & "$nsis\makensis.exe" -V2 -WX -INPUTCHARSET UTF8 "-DVERSION=$version" "-DFILE_VERSION=$version.0" "-DSIZE_KB=$size" `
        "-DSOURCE=$source" "-DUNINSTALL_LIST=$list" "-DOUTPUT=$output" "-DICONS=$root\packaging\icons" @more `
        "$root\packaging\windows\setup.nsi"
    if ($LASTEXITCODE) { throw 'NSIS could not make the installer' }
}

function Invoke-Program($file, $arguments) {
    $p = Start-Process $file $arguments -PassThru -WorkingDirectory $env:SystemRoot
    $null = $p.Handle # Otherwise the exit code is lost.
    if (-not $p.WaitForExit(300000)) { $p.Kill(); return 'did not end' }
    if ($p.ExitCode) { return "ended with $($p.ExitCode)" }
}

function Get-Traces {
    $places = [Environment]::GetFolderPath('Programs'), [Environment]::GetFolderPath('Desktop')
    Get-ChildItem $places -Filter 'Spark Assembler Test*.lnk' | ForEach-Object FullName
    $uninstallKey, "$classes\Instructor.Instruction", "$classes\.winst" | Where-Object { Test-Path $_ }
    foreach ($app in 'SparkAssemblerAuthor', 'SparkAssemblerOperator', 'InstructorAuthor', 'InstructorOperator') { # The last two for Spark Vault
        $key = "$classes\Applications\$app.exe\shell\open\command"
        if (Test-Path $key) { $key }
    }
}

function Test-Installer {
    if (Get-Traces) { throw "Look at these first. An earlier test left them: $((Get-Traces) -join ', ')" }
    New-Installer $testSetup '-DTEST'
    $to = "$pack\installed copy" # With a space, as people have
    if (Test-Path $to) { throw "Look at $to first. An earlier test left it." }

    foreach ($round in 'install', 'install again') { # The second time replaces the first one.
        $problem = Invoke-Program $testSetup "/S /D=$to"
        if ($problem) { "${round}: the setup $problem" }
        foreach ($file in Get-ChildItem $source -Recurse -File) {
            $copy = $to + $file.FullName.Substring($source.Length)
            if (-not (Test-Path -LiteralPath $copy)) { "${round}: $copy is missing"; continue }
            if ((Get-FileHash -LiteralPath $copy).Hash -ne (Get-FileHash -LiteralPath $file.FullName).Hash) { "${round}: $copy differs" }
        }
    }
    if (@(Get-Traces).Count -ne 10) { "Expected 3 shortcuts and 7 keys, but there are: $((Get-Traces) -join ', ')" }

    $shown = (Get-ItemProperty $uninstallKey).DisplayVersion
    if ($shown -ne $version) { "Windows shows the version '$shown'" }

    $env:PATH = "$env:SystemRoot\System32;$env:SystemRoot"
    $env:QT_QPA_PLATFORM = 'offscreen'
    $env:QT_QUICK_BACKEND = 'software'
    foreach ($app in 'SparkAssemblerAuthor', 'SparkAssemblerOperator') {
        $problem = Invoke-Program "$to\$app.exe" '--self-test'
        if ($problem) { "$app $problem" }
    }

    [IO.File]::WriteAllText("$to\samples\own file.txt", 'Uninstalling must not delete this.')
    # Without _?= the uninstaller goes on from a copy, and nobody could wait for it.
    $problem = Invoke-Program "$to\Uninstall.exe" "/S _?=$to"
    if ($problem) { "The uninstaller $problem" }
    $left = @(Get-ChildItem $to -Recurse -File | ForEach-Object { $_.FullName.Substring($to.Length + 1) } | Sort-Object)
    if (($left -join '|') -ne 'samples\own file.txt|Uninstall.exe') { "Left after uninstalling: $($left -join ', ')" }
    if (Get-Traces) { "Left after uninstalling: $((Get-Traces) -join ', ')" }
    Remove-Item -Recurse -Force $to
    Remove-Item $testSetup
    if (Test-Path $classes) { Remove-Item -Recurse (Split-Path $classes) } # Empty by now
}

Get-Nsis
Expand-Package
if ($Test) {
    $problems = @(Test-Installer)
    if ($problems) { $problems | ForEach-Object { "PROBLEM: $_" }; exit 1 }
    'No problem found'
}
New-Installer $setup
"Installer: $setup, $([math]::Round((Get-Item $setup).Length / 1MB)) MB"
"SHA-256: $((Get-FileHash $setup).Hash)"
