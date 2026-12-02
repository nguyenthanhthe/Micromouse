param(
    [string]$Device = "R9PT609NVNT"
)

$ErrorActionPreference = "Stop"

$SdkDir = if ($env:ANDROID_HOME) { $env:ANDROID_HOME } else { "$env:LOCALAPPDATA\Android\Sdk" }
$BuildTools = "$SdkDir\build-tools\36.0.0"
$AndroidJar = "$SdkDir\platforms\android-37.0\android.jar"

# Locate javac/keytool (prefer PATH JAVA_HOME, fallback to Android Studio JBR)
$Javac = (Get-Command javac.exe -ErrorAction SilentlyContinue | Select-Object -ExpandProperty Source -First 1)
$Keytool = (Get-Command keytool.exe -ErrorAction SilentlyContinue | Select-Object -ExpandProperty Source -First 1)
if (-not $Javac) {
    $JbrBin = "C:\Program Files\Android\Android Studio\jbr\bin"
    $Javac = "$JbrBin\javac.exe"
    $Keytool = "$JbrBin\keytool.exe"
}

$Aapt2 = "$BuildTools\aapt2.exe"
$D8 = "$BuildTools\d8.bat"
$Zipalign = "$BuildTools\zipalign.exe"
$Apksigner = "$BuildTools\apksigner.bat"

$BaseDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$SrcDir = "$BaseDir\src\com\micromouse\hub"
$OutDir = "$BaseDir\bin"
$ClassesDir = "$OutDir\classes"

Write-Host "==> [1/6] Cleaning output directory..."
if (Test-Path $OutDir) { Remove-Item -Recurse -Force $OutDir }
New-Item -ItemType Directory -Path $ClassesDir -Force | Out-Null

Write-Host "==> [2/6] Compiling Java 17 sources..."
$JavaFiles = (Get-ChildItem -Path $SrcDir -Filter "*.java").FullName
& $Javac --release 17 -Xlint:deprecation -cp $AndroidJar -d $ClassesDir $JavaFiles
if ($LASTEXITCODE -ne 0) { throw "javac failed with exit code $LASTEXITCODE" }

Write-Host "==> [3/6] Running D8 (min-api 26) -> classes.dex..."
$ClassFiles = (Get-ChildItem -Path "$ClassesDir\com\micromouse\hub" -Filter "*.class").FullName
& $D8 --min-api 26 --lib $AndroidJar --output $OutDir $ClassFiles

Write-Host "==> [4/6] Packaging APK with AAPT2..."
$LinkArgs = @("link", "-I", $AndroidJar, "--manifest", "$BaseDir\AndroidManifest.xml", "-o", "$OutDir\unaligned.apk")
if (Test-Path "$BaseDir\res") {
    & $Aapt2 compile --dir "$BaseDir\res" -o "$OutDir\res.zip"
    $LinkArgs += "$OutDir\res.zip"
}
& $Aapt2 @LinkArgs

python -c @"
import zipfile
with zipfile.ZipFile(r'$OutDir\unaligned.apk', 'a', compression=zipfile.ZIP_DEFLATED) as z:
    z.write(r'$OutDir\classes.dex', 'classes.dex')
"@

Write-Host "==> [5/6] Aligning & signing APK..."
& $Zipalign -f 4 "$OutDir\unaligned.apk" "$OutDir\aligned.apk"

$Keystore = "$BaseDir\debug.keystore"
if (-not (Test-Path $Keystore)) {
    & $Keytool -genkeypair -v -keystore $Keystore -alias debug -keyalg RSA -keysize 2048 -validity 10000 -storepass android -keypass android -dname "CN=MicromouseHub,O=UET-Team16,C=VN"
}

$ApkPath = "$OutDir\MicromouseHub.apk"
& $Apksigner sign --ks $Keystore --ks-pass pass:android --out $ApkPath "$OutDir\aligned.apk"
$SizeKB = [math]::Round((Get-Item $ApkPath).Length / 1KB, 1)
Write-Host "    Built $ApkPath ($SizeKB KB)"

Write-Host "==> [6/6] Installing on Galaxy A03s ($Device)..."
# Stop old BleBridge if running so HM-10 single-central slot is free
adb -s $Device shell am force-stop com.micromouse.blebridge 2>$null
adb -s $Device install -r -g $ApkPath
# Exempt from Samsung Doze for rock-solid Always-Connect
adb -s $Device shell dumpsys deviceidle whitelist +com.micromouse.hub 2>$null
adb -s $Device shell am start -n com.micromouse.hub/.MainActivity
Write-Host "==> SUCCESS! MicromouseHub ($SizeKB KB) installed and launched on $Device."
