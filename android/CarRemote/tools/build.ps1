param(
    [string]$SdkRoot = $env:ANDROID_HOME,
    [string]$JavaHome = $env:JAVA_HOME
)
$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
if (-not $SdkRoot) { $SdkRoot = Join-Path $env:LOCALAPPDATA 'CarRemoteBuild\sdk' }
if (-not $JavaHome -or -not (Test-Path (Join-Path $JavaHome 'bin\javac.exe'))) {
    $JavaHome = Split-Path -Parent (Split-Path -Parent (Get-Command javac.exe -ErrorAction Stop).Source)
}
$javaBin = Join-Path $JavaHome 'bin'
$sdkTools = Join-Path $SdkRoot 'build-tools\35.0.0'
if (-not (Test-Path (Join-Path $sdkTools 'aapt2.exe')) -and (Test-Path (Join-Path $SdkRoot 'android-15\aapt2.exe'))) {
    $sdkTools = Join-Path $SdkRoot 'android-15'
}
$androidJar = Join-Path $SdkRoot 'platforms\android-35\android.jar'
foreach ($required in @($androidJar, (Join-Path $sdkTools 'aapt2.exe'), (Join-Path $sdkTools 'lib\d8.jar'))) {
    if (-not (Test-Path -LiteralPath $required)) { throw "Missing $required. Install Android SDK Platform 35 and Build Tools 35.0.0, or run tools/bootstrap-sdk.py." }
}
function Invoke-Checked([string]$Program, [string[]]$Arguments) {
    & $Program @Arguments
    if ($LASTEXITCODE -ne 0) { throw "Failed ($LASTEXITCODE): $Program" }
}
$build = Join-Path $project ('app\build\native-' + [Guid]::NewGuid().ToString('N'))
$classes = Join-Path $build 'classes'
$generated = Join-Path $build 'generated'
$dex = Join-Path $build 'dex'
$output = Join-Path $project 'app\build\outputs\apk\debug'
New-Item -ItemType Directory -Force $classes,$generated,$dex,$output | Out-Null
$manifest = New-Object System.Xml.XmlDocument
$manifest.Load((Join-Path $project 'app\src\main\AndroidManifest.xml'))
$manifest.DocumentElement.SetAttribute('package', 'com.yuki.carremote')
$manifestPath = Join-Path $build 'AndroidManifest.xml'
$manifest.Save($manifestPath)
$compiledResources = Join-Path $build 'resources.zip'
$unsigned = Join-Path $build 'unsigned.apk'
Invoke-Checked (Join-Path $sdkTools 'aapt2.exe') @('compile','--dir',(Join-Path $project 'app\src\main\res'),'-o',$compiledResources)
Invoke-Checked (Join-Path $sdkTools 'aapt2.exe') @('link','-o',$unsigned,'-I',$androidJar,'--manifest',$manifestPath,'--java',$generated,'--min-sdk-version','26','--target-sdk-version','35','--version-code','1','--version-name','1.0','--debug-mode',$compiledResources)
$sources = @(Get-ChildItem (Join-Path $project 'app\src\main\java'),$generated -Filter '*.java' -Recurse | ForEach-Object FullName)
$bootClasspath = $androidJar + ';' + (Join-Path $sdkTools 'core-lambda-stubs.jar')
Invoke-Checked (Join-Path $javaBin 'javac.exe') (@('-J-Duser.language=en','-encoding','UTF-8','-source','8','-target','8','-Xlint:-options','-bootclasspath',$bootClasspath,'-d',$classes) + $sources)
$classFiles = @(Get-ChildItem $classes -Filter '*.class' -Recurse | ForEach-Object FullName)
Invoke-Checked (Join-Path $javaBin 'java.exe') (@('-cp',(Join-Path $sdkTools 'lib\d8.jar'),'com.android.tools.r8.D8','--lib',$androidJar,'--min-api','26','--output',$dex) + $classFiles)
Invoke-Checked (Join-Path $javaBin 'jar.exe') @('--update','--file',$unsigned,'--no-manifest','-C',$dex,'classes.dex')
$aligned = Join-Path $build 'aligned.apk'
Invoke-Checked (Join-Path $sdkTools 'zipalign.exe') @('-f','4',$unsigned,$aligned)
$keyFolder = Join-Path $env:USERPROFILE '.android'
$key = Join-Path $keyFolder 'debug.keystore'
if (-not (Test-Path -LiteralPath $key)) {
    New-Item -ItemType Directory -Force $keyFolder | Out-Null
    Invoke-Checked (Join-Path $javaBin 'keytool.exe') @('-genkeypair','-keystore',$key,'-storepass','android','-alias','androiddebugkey','-keypass','android','-keyalg','RSA','-keysize','2048','-validity','10000','-dname','CN=Android Debug,O=Android,C=US')
}
$apk = Join-Path $output 'app-debug.apk'
Invoke-Checked (Join-Path $javaBin 'java.exe') @('-jar',(Join-Path $sdkTools 'lib\apksigner.jar'),'sign','--ks',$key,'--ks-key-alias','androiddebugkey','--ks-pass','pass:android','--key-pass','pass:android','--out',$apk,$aligned)
Invoke-Checked (Join-Path $javaBin 'java.exe') @('-jar',(Join-Path $sdkTools 'lib\apksigner.jar'),'verify','--verbose',$apk)
$dist = Join-Path $project 'dist'
New-Item -ItemType Directory -Force $dist | Out-Null
Copy-Item -LiteralPath $apk -Destination (Join-Path $dist 'CarRemote-v1.0.apk') -Force
Write-Host "APK: $(Join-Path $dist 'CarRemote-v1.0.apk')"
Get-FileHash -LiteralPath $apk -Algorithm SHA256 | Format-List
