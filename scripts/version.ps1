# The version of Spark Assembler for the other scripts, see docs/versions.md.

# "2027.1.1", from CMakeLists.txt
function Get-ProgramVersion($root) {
    $found = @(Select-String -Path "$root/CMakeLists.txt" -CaseSensitive -Pattern '^\s*VERSION (\S+)')
    if ($found.Count -ne 1) { throw 'CMakeLists.txt should have exactly one line with the version' }
    $version = $found[0].Matches[0].Groups[1].Value
    if ($version -notmatch '^20\d\d\.([1-9]|1[0-2])\.[1-9]\d*$') { throw "$version in CMakeLists.txt is not Year.Month.Build, such as 2027.1.1" }
    $version
}

# Stops when one of these programs was built with another version.
function Confirm-ProgramVersion($version, [string[]]$programs) {
    foreach ($program in $programs) {
        $built = (Get-Item $program).VersionInfo.ProductVersion
        if ($built -ne $version) { throw "$program has the version '$built' and not $version. Build and test again." }
    }
}
