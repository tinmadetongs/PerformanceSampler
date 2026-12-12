[CmdletBinding(SupportsShouldProcess)]
param()
$ErrorActionPreference = 'Stop'
$buildRoot = Join-Path $PSScriptRoot 'build'
if (!(Test-Path -LiteralPath $buildRoot)) { return }
$root = Get-Item -LiteralPath $buildRoot -Force
if (!$root.PSIsContainer -or ($root.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
    throw "Unexpected build directory at $buildRoot"
}
foreach ($preset in @('vs2026', 'vs2022')) {
    $path = Join-Path $buildRoot $preset
    if (!(Test-Path -LiteralPath $path)) { continue }
    $entry = Get-Item -LiteralPath $path -Force
    if (!$entry.PSIsContainer -or ($entry.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
        throw "Unexpected build directory at $path"
    }
    $cache = Join-Path $path 'CMakeCache.txt'
    if (!(Test-Path -LiteralPath $cache -PathType Leaf) -or
        !(Select-String -LiteralPath $cache -SimpleMatch 'CMAKE_PROJECT_NAME:STATIC=PerformanceSampler' -Quiet)) {
        throw "Could not identify a PerformanceSampler CMake build at $path."
    }
    # Inspect junctions and symbolic links without descending into them.
    $directories = [System.Collections.Generic.Stack[string]]::new()
    $directories.Push($path)
    while ($directories.Count -gt 0) {
        foreach ($child in Get-ChildItem -LiteralPath ($directories.Pop()) -Force) {
            if ($child.Attributes -band [IO.FileAttributes]::ReparsePoint) {
                throw "Unexpected link inside build directory at $($child.FullName)"
            }
            if ($child.PSIsContainer) { $directories.Push($child.FullName) }
        }
    }
    if ($PSCmdlet.ShouldProcess($path, 'Remove generated build tree')) {
        Remove-Item -LiteralPath $path -Recurse -Force
    }
}
