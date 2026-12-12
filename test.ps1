param(
    [ValidateSet('Debug', 'Release')][string]$Configuration = 'Debug',
    [ValidateSet('vs2026', 'vs2022')][string]$Preset,
    [switch]$Log
)

$ErrorActionPreference = 'Stop'
Push-Location -LiteralPath $PSScriptRoot
try {
    $ctest = (Get-Command ctest.exe -CommandType Application).Source
    if (!$Preset) {
        $configured = @('vs2026', 'vs2022') | Where-Object {
            Test-Path -LiteralPath "build\$_\$Configuration\SamplerTests.exe" -PathType Leaf
        }
        if (@($configured).Count -ne 1) {
            throw "Build $Configuration first, or specify -Preset when both generators have builds."
        }
        $Preset = @($configured)[0]
    }
    $buildDir = Join-Path 'build' $Preset
    if (!(Test-Path -LiteralPath "$buildDir\$Configuration\SamplerTests.exe" -PathType Leaf)) {
        throw "Run build.ps1 -Configuration $Configuration for $Preset first."
    }

    $arguments = @('--test-dir', $buildDir, '-C', $Configuration,
                   '--output-on-failure', '--no-tests=error')
    if ($Log) {
        New-Item -ItemType Directory -Path 'logs' -Force | Out-Null
        $arguments += @('--output-log', "logs\test-$Configuration.txt")
    }
    & $ctest @arguments
    exit $LASTEXITCODE
} finally {
    Pop-Location
}
