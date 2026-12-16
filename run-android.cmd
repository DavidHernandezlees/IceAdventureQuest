@echo off
setlocal DisableDelayedExpansion
cd /d "%~dp0"
if not defined ANDROID_HOME if defined ANDROID_SDK_ROOT set "ANDROID_HOME=%ANDROID_SDK_ROOT%"
if not defined ANDROID_HOME set "ANDROID_HOME=%LOCALAPPDATA%\Android\Sdk"
set "ADB=%ANDROID_HOME%\platform-tools\adb.exe"
if not exist "%ADB%" (echo Run setup-android.cmd first. & exit /b 1)
"%ADB%" get-state >nul || goto device_error
set "DEVICE_ABIS="
for /f "delims=" %%A in ('""%ADB%" shell getprop ro.product.cpu.abilist"') do set "DEVICE_ABIS=%%A"
set "GAME_ABI="
for %%A in (%DEVICE_ABIS:,= %) do if not defined GAME_ABI (
    if "%%A"=="arm64-v8a" set "GAME_ABI=arm64-v8a"
    if "%%A"=="armeabi-v7a" set "GAME_ABI=armeabi-v7a"
    if "%%A"=="x86" set "GAME_ABI=x86"
)
if not defined GAME_ABI (echo Unsupported device CPU list: %DEVICE_ABIS%. Use an ARM Android phone or an emulator with 32-bit x86 support. & exit /b 1)
echo Building for %GAME_ABI%...
call gradlew.bat :app:assembleDebug "-PgameAbi=%GAME_ABI%"
if errorlevel 1 exit /b 1
set "OUTPUT=proj.android\app\build\outputs"
set "APP_ID=com.iceadventurequest.frosttrail"
set "VERSION_CODE="
for /f "tokens=2 delims=:, " %%V in ('findstr /c:"versionCode" "%OUTPUT%\apk\debug\output-metadata.json"') do set "VERSION_CODE=%%V"
if not defined VERSION_CODE (echo Cannot read the APK version code. & exit /b 1)
set "OBB=main.%VERSION_CODE%.%APP_ID%.obb"
set "REMOTE=/sdcard/Android/obb/%APP_ID%"
set "APK=%OUTPUT%\apk\debug\app-debug.apk"
set "OBB_FILE=%OUTPUT%\obb\debug\%OBB%"
if not exist "%OBB_FILE%" (echo Cannot find %OBB%. Build without -PembedGameAssets. & exit /b 1)

rem Reject stale or preview game data before changing the installed game.
echo Checking %OBB% against the APK...
powershell.exe -NoProfile -NonInteractive -Command ^
    "$ErrorActionPreference = 'Stop'; Add-Type -AssemblyName System.IO.Compression.FileSystem;" ^
    "$zip = [IO.Compression.ZipFile]::OpenRead($env:APK);" ^
    "try {" ^
    "    $entry = $zip.GetEntry('assets/game-obb.properties');" ^
    "    if (!$entry) { throw 'No OBB manifest in APK. Build without -PembedGameAssets.' }" ^
    "    $reader = [IO.StreamReader]::new($entry.Open());" ^
    "    try { $info = ConvertFrom-StringData $reader.ReadToEnd() } finally { $reader.Dispose() }" ^
    "} finally { $zip.Dispose() }" ^
    "$stream = [IO.File]::OpenRead($env:OBB_FILE); $sha = [Security.Cryptography.SHA256]::Create();" ^
    "try { $hash = [BitConverter]::ToString($sha.ComputeHash($stream)).Replace('-','') }" ^
    "finally { $stream.Dispose(); $sha.Dispose() }" ^
    "if ($info.name -cne $env:OBB -or $info.size -ne (Get-Item -LiteralPath $env:OBB_FILE).Length -or $info.sha256 -ne $hash) {" ^
    "    throw 'The OBB does not match the standard APK. Clean and rebuild the project.' }"
if errorlevel 1 exit /b 1

echo Installing %APP_ID%...
"%ADB%" install -r "%APK%" || exit /b 1
"%ADB%" shell mkdir -p "%REMOTE%" || exit /b 1
echo Installing %OBB%...
"%ADB%" push "%OBB_FILE%" "%REMOTE%/%OBB%.tmp" || exit /b 1
"%ADB%" shell mv -f "%REMOTE%/%OBB%.tmp" "%REMOTE%/%OBB%" || exit /b 1
"%ADB%" shell am start -W -n %APP_ID%/com.iceadventurequest.game.GameActivity
exit /b %errorlevel%
:device_error
"%ADB%" devices -l
echo Connect one unlocked Android phone, enable USB debugging and allow this computer on the phone.
echo For multiple devices, set ANDROID_SERIAL to the device serial in this terminal.
exit /b 1