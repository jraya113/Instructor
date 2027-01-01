# Puts both apps with everything they need into one ZIP file, and checks a copy of it. It publishes nothing.
#
#   powershell -ExecutionPolicy Bypass -File scripts\pack_windows.ps1 -Name trial-5
#
# Build and test first with build_and_test.ps1, from a clean checkout. The libraries come from a folder of their own,
# build\pack\libs, because those that were built by hand can contain the names of private folders.
param(
    [Parameter(Mandatory)][string]$Name,
    [switch]$WithWindows # Also opens the sample in both apps. That needs a screen.
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$bin = "$root\build\windows-release\bin"
$pack = "$root\build\pack"
$lib = "$pack\libs\x64-windows"
$folder = "SparkAssembler-$Name-windows-x64"
$to = "$pack\$folder"
$zip = "$to.zip"
$studio = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath

function Install-Libraries {
    $ErrorActionPreference = 'Continue' # vcpkg writes harmless lines to stderr.
    New-Item -ItemType Directory -Force $pack | Out-Null
    & "$env:VCPKG_ROOT\vcpkg.exe" install --triplet x64-windows "--x-manifest-root=$root" "--overlay-triplets=$root\cmake\triplets" `
        "--overlay-ports=$root\cmake\ports" "--x-install-root=$pack\libs" --x-wait-for-lock *> "$pack\libs.log"
    if ($LASTEXITCODE) { throw "The libraries could not be installed. See $pack\libs.log" }
}

function Copy-Apps {
    if (Test-Path $to) { Remove-Item -Recurse -Force $to } # Only this script makes it.
    New-Item -ItemType Directory "$to\licenses", "$to\plugins", "$to\qml", "$to\samples", "$to\speech" -Force | Out-Null
    Copy-Item "$bin\SparkAssemblerAuthor.exe", "$bin\SparkAssemblerOperator.exe", "$bin\cadmpeg.exe" $to
    Copy-Item "$bin\instructor-connect.exe", "$bin\SparkAssembler.mcpb" $to # For AI programs
    Copy-Item "$bin\speech\*.bin" "$to\speech"
    Copy-Item "$root\samples\shaft_support.*" "$to\samples"
    foreach ($kind in 'iconengines', 'imageformats', 'multimedia', 'networkinformation', 'platforms', 'styles', 'tls') {
        Copy-Item -Recurse "$lib\Qt6\plugins\$kind" "$to\plugins\$kind"
    }
    foreach ($kind in 'QML', 'Qt', 'QtCore', 'QtMultimedia', 'QtNetwork', 'QtQml', 'QtQuick') {
        if (Test-Path "$lib\Qt6\qml\$kind") { Copy-Item -Recurse "$lib\Qt6\qml\$kind" "$to\qml\$kind" }
    }
    Get-ChildItem $to -Recurse -Include *.pdb, *.qmltypes, *.lib, *.exp | Remove-Item -Force
    [IO.File]::WriteAllText("$to\qt6.conf", "[Paths]`nPrefix=.`nPlugins=plugins`nQmlImports=qml`n")
}

# Copies every library that a program, a plugin or another library names, until none is new.
function Copy-Libraries {
    $redist = Get-ChildItem "$studio\VC\Redist\MSVC\*\x64\Microsoft.VC*.CRT" | Select-Object -Last 1
    $dumpbin = Get-ChildItem "$studio\VC\Tools\MSVC\*\bin\Hostx64\x64\dumpbin.exe" | Select-Object -Last 1
    Copy-Item "$($redist.FullName)\*.dll" $to
    $queue = [Collections.Generic.Queue[string]]::new()
    Get-ChildItem $to -Recurse -Include *.exe, *.dll | ForEach-Object { $queue.Enqueue($_.FullName) }
    $seen = @{}
    $missing = @()
    while ($queue.Count) {
        $file = $queue.Dequeue()
        foreach ($line in (& $dumpbin.FullName /nologo /dependents $file)) {
            if ($line -notmatch '^\s+(\S+\.dll)\s*$') { continue }
            $dll = $Matches[1]
            if ($seen.ContainsKey($dll.ToLower())) { continue }
            $seen[$dll.ToLower()] = $true
            if (Test-Path "$to\$dll") { continue }
            if (Test-Path "$lib\bin\$dll") {
                Copy-Item "$lib\bin\$dll" $to
                $queue.Enqueue("$to\$dll")
            } elseif ($dll -notmatch '^(api|ext)-ms-' -and -not (Test-Path "$env:SystemRoot\System32\$dll")) {
                $missing += "$dll for $(Split-Path -Leaf $file)"
            }
        }
    }
    if ($missing) { throw "Libraries are missing: $($missing -join ', ')" }
}

function Copy-Texts {
    # These are only for our tests, or tools that build the libraries. The About window of the apps shows all others.
    $onlyTools = '^(gtest|gperf|pkgconf|ffmpeg-bin2c|vcpkg-.*)$'
    Get-ChildItem "$lib\share" -Directory | Where-Object { $_.Name -notmatch $onlyTools -and (Test-Path "$($_.FullName)\copyright") } | ForEach-Object {
        Copy-Item "$($_.FullName)\copyright" "$to\licenses\$($_.Name).txt"
    }
    Copy-Item "$root\packaging\licenses\*" "$to\licenses"
    Copy-Item "$root\build\tools\cadmpeg-*\LICENSE" "$to\licenses\cadmpeg.txt"
    Copy-Item "$root\docs\THIRD_PARTY.md" "$to\licenses"
    $text = [IO.File]::ReadAllText("$root\packaging\windows\READ ME FIRST.txt").Replace("`r`n", "`n").Replace("`n", "`r`n")
    [IO.File]::WriteAllText("$to\READ ME FIRST.txt", $text)
}

function New-Zip {
    if (Test-Path $zip) { Remove-Item $zip }
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    [IO.Compression.ZipFile]::CreateFromDirectory($to, $zip, 'Optimal', $true)
}

# The name of a private folder may not be in what we give away. cadmpeg comes from its makers as it is.
function Test-Private($app) {
    $latin = [Text.Encoding]::GetEncoding(28591)
    $anyCase = [StringComparison]::OrdinalIgnoreCase
    foreach ($file in Get-ChildItem $app -Recurse -File | Where-Object { $_.Name -ne 'cadmpeg.exe' -and $_.Extension -ne '.bin' }) {
        $text = $latin.GetString([IO.File]::ReadAllBytes($file.FullName))
        $wide = $text.Replace("`0", '')
        if ($text.IndexOf($env:USERNAME, $anyCase) -ge 0 -or $wide.IndexOf($env:USERNAME, $anyCase) -ge 0) {
            "$($file.Name) contains the name of the user"
        }
    }
}

# Libraries that would put the apps under the GPL, and those that only tests need
function Test-Unwanted($app) {
    Get-ChildItem $app -Recurse -File | Where-Object Name -match '^(lib)?(x264|x265|fftw|jack|gtest|gmock|Qt6Test)|\.pdb$' | ForEach-Object { "$($_.Name) must not be there" }
}

# What an AI program sees when it starts instructor-connect while Author is closed. The one in the extension runs alone in
# another folder, so it may need nothing but Windows.
function Test-Connection($app) {
    $dumpbin = Get-ChildItem "$studio\VC\Tools\MSVC\*\bin\Hostx64\x64\dumpbin.exe" | Select-Object -Last 1
    foreach ($line in (& $dumpbin.FullName /nologo /dependents "$app\instructor-connect.exe")) {
        if ($line -match '^\s+(\S+\.dll)\s*$' -and ((Test-Path "$app\$($Matches[1])") -or -not (Test-Path "$env:SystemRoot\System32\$($Matches[1])"))) {
            "instructor-connect needs $($Matches[1])"
        }
    }
    $env:INSTRUCTOR_CONNECTION_FILE = "$app\none.json"
    $answer = '{"jsonrpc":"2.0","id":1,"method":"ping"}' | & "$app\instructor-connect.exe"
    Remove-Item Env:INSTRUCTOR_CONNECTION_FILE
    if ($answer -notmatch '"result"') { "instructor-connect does not answer: $answer" }
}

# Starts the apps with nothing but Windows on the search path, as on another computer.
function Test-Apps($app) {
    $runs = @('SparkAssemblerAuthor', ''), @('SparkAssemblerOperator', '')
    if ($WithWindows) {
        $sample = "$app\samples\shaft_support.winst"
        $runs += @('SparkAssemblerAuthor', $sample), @('SparkAssemblerOperator', $sample)
    } else {
        $env:QT_QPA_PLATFORM = 'offscreen'
    }
    $env:PATH = "$env:SystemRoot\System32;$env:SystemRoot"
    Remove-Item Env:QT_PLUGIN_PATH, Env:QML2_IMPORT_PATH, Env:QML_IMPORT_PATH -ErrorAction SilentlyContinue
    foreach ($run in $runs) {
        $env:QT_QUICK_BACKEND = if ($WithWindows) { '' } else { 'software' }
        $arguments = if ($run[1]) { "--self-test `"$($run[1])`"" } else { '--self-test' }
        $p = Start-Process "$app\$($run[0]).exe" $arguments -PassThru -WorkingDirectory $env:SystemRoot
        $null = $p.Handle # Otherwise the exit code is lost.
        $used = @{}
        while (-not $p.WaitForExit(20)) {
            try { $p.Refresh(); $p.Modules | ForEach-Object { $used[$_.FileName] = 1 } } catch { } # It may have just ended.
            if (((Get-Date) - $p.StartTime).TotalSeconds -gt 60) { $p.Kill(); "$($run[0]) did not end" }
        }
        if ($p.ExitCode) { "$($run[0]) $($run[1]) ended with $($p.ExitCode)" }
        $used.Keys | Where-Object { $_ -notlike "$app\*" -and $_ -notlike "$env:SystemRoot\*" } | ForEach-Object { "$($run[0]) took $_ from elsewhere" }
    }
}

$release = 'Trial ' + ($Name -replace '^trial-')
if (-not (Select-String -Path "$root\CMakeLists.txt" -SimpleMatch "INSTRUCTOR_RELEASE `"$release`"")) {
    throw "The apps do not show the name $release. Change INSTRUCTOR_RELEASE in CMakeLists.txt, and build and test again."
}
$commit = git -C $root rev-parse HEAD # Now, because Test-Apps takes git off the search path.
$changes = git -C $root status --porcelain
if ($changes) { Write-Warning 'There are changes that are not committed. Do not publish this package.' }
Install-Libraries
Copy-Apps
Copy-Libraries
Copy-Texts
New-Zip

$copy = "$pack\unpacked copy" # With a space, as people have
if (Test-Path $copy) { Remove-Item -Recurse -Force $copy }
[IO.Compression.ZipFile]::ExtractToDirectory($zip, $copy)
$problems = @(Test-Private "$copy\$folder") + @(Test-Unwanted "$copy\$folder") + @(Test-Connection "$copy\$folder") + @(Test-Apps "$copy\$folder")
"Commit:  $commit"
"Package: $zip, $([math]::Round((Get-Item $zip).Length / 1MB)) MB"
"SHA-256: $((Get-FileHash $zip).Hash)"
if ($problems) { $problems | ForEach-Object { "PROBLEM: $_" }; exit 1 }
'No problem found'
