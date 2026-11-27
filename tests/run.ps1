param([string]$Compiler = 'gcc')
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path -Parent $PSScriptRoot
Push-Location $projectRoot
try {
    New-Item -ItemType Directory -Path Objects -Force | Out-Null
    foreach ($name in @('control', 'hcsr04', 'wifi', 'wifi_uart', 'remote', 'car')) {
        $source = switch ($name) {
            'control' { 'Hardware/Control.c' }
            'hcsr04' { 'Hardware/HCSR04.c' }
            'wifi' { 'Hardware/ESP8266.c' }
            'wifi_uart' { 'Hardware/WifiUart.c' }
            'remote' { 'Hardware/RemoteControl.c' }
            'car' { 'Hardware/Car.c' }
        }
        $extraSources = @()
        if ($name -eq 'control') { $extraSources += @('Hardware/Track.c', 'Hardware/RemoteControl.c') }
        if ($name -eq 'wifi') { $extraSources += 'Hardware/RemoteControl.c' }
        & $Compiler -std=c99 -Wall -Wextra -Werror -Itests/stubs -IHardware `
            "tests/${name}_test.c" $source @extraSources -o "Objects/${name}_test.exe"
        if ($LASTEXITCODE -ne 0) { throw "Compile failed: $name" }
        & "./Objects/${name}_test.exe"
        if ($LASTEXITCODE -ne 0) { throw "Test failed: $name" }
    }
} finally {
    Pop-Location
}
