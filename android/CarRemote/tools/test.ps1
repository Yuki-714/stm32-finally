$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
$build = Join-Path $project 'app\build\core-tests'
New-Item -ItemType Directory -Force $build | Out-Null
$main = Join-Path $project 'app\src\main\java\com\yuki\carremote'
& javac -encoding UTF-8 -d $build (Join-Path $main 'ControlState.java') (Join-Path $main 'CarServer.java') (Join-Path $PSScriptRoot 'CoreTest.java')
if ($LASTEXITCODE -ne 0) { throw 'Core test compilation failed' }
& java -cp $build com.yuki.carremote.CoreTest
if ($LASTEXITCODE -ne 0) { throw 'Core tests failed' }
