$ErrorActionPreference = "Stop"

$SdkDir = "C:\Users\Admin\AppData\Local\Android\Sdk"
$BuildTools = "$SdkDir\build-tools\36.0.0"
$AndroidJar = "$SdkDir\platforms\android-37.0\android.jar"
$JbrBin = "C:\Program Files\Android\Android Studio\jbr\bin"

$Javac = "$JbrBin\javac.exe"
$Keytool = "$JbrBin\keytool.exe"
$Aapt2 = "$BuildTools\aapt2.exe"
$D8 = "$BuildTools\d8.bat"
$Zipalign = "$BuildTools\zipalign.exe"
$Apksigner = "$BuildTools\apksigner.bat"

$BaseDir = "D:\Project\Mircomouse\desktop_hub\android_bridge"
$OutDir = "$BaseDir\bin"
$ClassesDir = "$OutDir\classes"

Write-Host "==> [1/6] Cleaning and preparing output directory..."
if (Test-Path $OutDir) { Remove-Item -Recurse -Force $OutDir }
New-Item -ItemType Directory -Path $ClassesDir -Force | Out-Null

Write-Host "==> [2/6] Compiling Java sources..."
& $Javac --release 17 -cp $AndroidJar -d $ClassesDir "$BaseDir\src\com\micromouse\blebridge\BridgeService.java"

Write-Host "==> [3/6] Running D8 to create classes.dex..."
& $D8 --min-api 26 --output $OutDir (Get-ChildItem -Path "$ClassesDir\com\micromouse\blebridge\*.class").FullName

Write-Host "==> [4/6] Packaging APK with AAPT2..."
& $Aapt2 link -I $AndroidJar --manifest "$BaseDir\AndroidManifest.xml" -o "$OutDir\unaligned.apk"

# Inject classes.dex into unaligned.apk via python
python -c @"
import zipfile
with zipfile.ZipFile(r'$OutDir\unaligned.apk', 'a') as z:
    z.write(r'$OutDir\classes.dex', 'classes.dex')
"@

Write-Host "==> [5/6] Aligning and signing APK..."
& $Zipalign -f 4 "$OutDir\unaligned.apk" "$OutDir\aligned.apk"

$Keystore = "$BaseDir\debug.keystore"
if (-not (Test-Path $Keystore)) {
    Write-Host "Generating debug keystore..."
    & $Keytool -genkeypair -v -keystore $Keystore -alias debug -keyalg RSA -keysize 2048 -validity 10000 -storepass android -keypass android -dname "CN=Android Debug,O=Android,C=US"
}

& $Apksigner sign --ks $Keystore --ks-pass pass:android --out "$OutDir\BleBridge.apk" "$OutDir\aligned.apk"

Write-Host "==> [6/6] Installing to Android Galaxy A03s and starting foreground service..."
adb -s 192.168.1.26:5555 install -r -g "$OutDir\BleBridge.apk"
adb -s 192.168.1.26:5555 forward tcp:8889 tcp:8889
adb -s 192.168.1.26:5555 shell am start-foreground-service com.micromouse.blebridge/.BridgeService

Write-Host "==> SUCCESS! BleBridge APK is installed and running in background on Android!"
