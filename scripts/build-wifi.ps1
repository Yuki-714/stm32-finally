param([string]$KeilRoot = 'D:/keil')
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path -Parent $PSScriptRoot
$compilerBin = Join-Path $KeilRoot 'ARM/ARMCC/bin'
$armcc = Join-Path $compilerBin 'armcc.exe'
$armasm = Join-Path $compilerBin 'armasm.exe'
$armlink = Join-Path $compilerBin 'armlink.exe'
$fromelf = Join-Path $compilerBin 'fromelf.exe'
if (!(Test-Path -LiteralPath $armcc)) { throw "ARM Compiler 5 not found: $armcc" }
Push-Location $projectRoot
try {
    New-Item -ItemType Directory -Path 'Objects/WifiTest' -Force | Out-Null
    [xml]$projectXml = Get-Content -LiteralPath 'Project.uvprojx' -Raw
    $files = $projectXml.Project.Targets.Target.Groups.Group.Files.File
    $sources = $files | Where-Object { $_.FileType -eq '1' -and $_.FilePath -like '*.c' }
    $objects = @()
    foreach ($source in $sources) {
        $baseName = [IO.Path]::GetFileNameWithoutExtension($source.FilePath)
        $object = 'Objects/WifiTest/' + $baseName + '.o'
        & $armcc --cpu Cortex-M3 --c99 --library_type=microlib -O1 --split_sections `
            -DSTM32F10X_MD -DUSE_STDPERIPH_DRIVER -D__MICROLIB `
            -DCONTROL_DEFAULT_MODE=MODE_WIFI_TEST -IStart -IUser -ILibrary -IHardware `
            -c $source.FilePath -o $object
        if ($LASTEXITCODE -ne 0) { throw "Compile failed: $($source.FilePath)" }
        $objects += $object
    }
    & $armasm --cpu Cortex-M3 --pd '__MICROLIB SETA 1' `
        Start/startup_stm32f10x_md.s -o Objects/WifiTest/startup_stm32f10x_md.o
    if ($LASTEXITCODE -ne 0) { throw 'Assembly failed' }
    $objects += 'Objects/WifiTest/startup_stm32f10x_md.o'
    & $armlink --cpu Cortex-M3 --library_type=microlib --strict `
        --scatter scripts/stm32f103c8.sct --summary_stderr --info sizes `
        --map --list Objects/WifiTest/WifiTest.map @objects `
        --output Objects/WifiTest/WifiTest.axf
    if ($LASTEXITCODE -ne 0) { throw 'Link failed' }
    & $fromelf --i32combined --output Objects/WifiTest/WifiTest.hex Objects/WifiTest/WifiTest.axf
    if ($LASTEXITCODE -ne 0) { throw 'HEX export failed' }
    Write-Output 'Build OK: Objects/WifiTest/WifiTest.hex (MODE_WIFI_TEST)'
} finally {
    Pop-Location
}
