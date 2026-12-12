param(
    [ValidateSet('Debug', 'Release')][string]$Configuration = 'Debug',
    [switch]$Log
)

$ErrorActionPreference = 'Stop'
Push-Location -LiteralPath $PSScriptRoot
try {
    $cmake = (Get-Command cmake.exe -CommandType Application).Source
    $git = (Get-Command git.exe -CommandType Application).Source
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (!(Test-Path -LiteralPath $vswhere -PathType Leaf)) {
        throw 'Visual Studio Installer was not found. Install Visual Studio with Desktop development with C++.'
    }
    $generators = & $cmake --help
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

    $preset = $null
    $installations = @(
        @{ Preset = 'vs2026'; Generator = 'Visual Studio 18 2026'; Range = '[18.0,19.0)' },
        @{ Preset = 'vs2022'; Generator = 'Visual Studio 17 2022'; Range = '[17.0,18.0)' }
    )
    foreach ($candidate in $installations) {
        $path = & $vswhere -latest -products '*' -version $candidate.Range -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
        if ($path -and ($generators -match [regex]::Escape($candidate.Generator))) {
            $preset = $candidate.Preset
            break
        }
    }
    if (!$preset) {
        throw 'No compatible Visual Studio x64 generator found. Install Desktop development with C++ and use CMake 4.2 or newer for Visual Studio 2026.'
    }

    $buildDir = Join-Path 'build' $preset
    if ($Log) {
        New-Item -ItemType Directory -Path 'logs' -Force | Out-Null
        $logPath = Join-Path 'logs' "build-$Configuration.txt"
        Set-Content -LiteralPath $logPath -Value "Preset: $preset; configuration: $Configuration"
        & $cmake --version | Add-Content -LiteralPath $logPath
        & $git --version | Add-Content -LiteralPath $logPath
    }

    # Native stderr belongs in the diagnostic log. Judge success by the exit code.
    $ErrorActionPreference = 'Continue'
    $PSNativeCommandUseErrorActionPreference = $false
    if ($Log) {
        & $cmake --preset $preset "-DGIT_EXECUTABLE:FILEPATH=$git" 2>&1 |
            ForEach-Object { $_.ToString() } | Tee-Object -FilePath $logPath -Append
    } else {
        & $cmake --preset $preset "-DGIT_EXECUTABLE:FILEPATH=$git"
    }
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

    if ($Log) {
        & $cmake --build $buildDir --config $Configuration --parallel 2>&1 |
            ForEach-Object { $_.ToString() } | Tee-Object -FilePath $logPath -Append
    } else {
        & $cmake --build $buildDir --config $Configuration --parallel
    }
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    $exe = Join-Path $buildDir "PerformanceSampler_artefacts\$Configuration\PerformanceSampler.exe"
    if (!(Test-Path -LiteralPath $exe -PathType Leaf)) {
        throw "Build finished but the executable was not found at $exe"
    }
    Write-Host "Built $exe"
    exit 0
} finally {
    Pop-Location
}
