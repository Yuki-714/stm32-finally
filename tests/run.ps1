param([string]$Compiler = 'gcc')
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path -Parent $PSScriptRoot
Push-Location $projectRoot
try {
    New-Item -ItemType Directory -Path Objects -Force | Out-Null
    foreach ($name in @('control', 'hcsr04')) {
        $source = if ($name -eq 'control') { 'Hardware/Control.c' } else { 'Hardware/HCSR04.c' }
        $extraSources = @()
        if ($name -eq 'control') { $extraSources += 'Hardware/Track.c' }
        & $Compiler -std=c99 -Wall -Wextra -Werror -Itests/stubs -IHardware `
            "tests/${name}_test.c" $source @extraSources -o "Objects/${name}_test.exe"
        if ($LASTEXITCODE -ne 0) { throw "Compile failed: $name" }
        & "./Objects/${name}_test.exe"
        if ($LASTEXITCODE -ne 0) { throw "Test failed: $name" }
    }
} finally {
    Pop-Location
}
