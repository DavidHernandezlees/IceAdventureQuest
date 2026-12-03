@echo off
setlocal EnableExtensions DisableDelayedExpansion
set "OLD=com.iceadventurequest.frosttrail.penguin"
set "NEW=com.iceadventurequest.frosttrail.chalet"
if /i "%~1"=="/bonus" (
    set "OLD=com.iceadventurequest.frosttrail.chalet"
    set "NEW=com.iceadventurequest.frosttrail.chalet.bonus"
)
if /i "%~1"=="/stars" (
    set "OLD=com.iceadventurequest.frosttrail.chalet.bonus"
    set "NEW=com.iceadventurequest.frosttrail.chalet.stars"
)
set "ADB=adb"
where adb.exe >nul 2>nul && goto locate
if defined ANDROID_HOME if exist "%ANDROID_HOME%\platform-tools\adb.exe" set "ADB=%ANDROID_HOME%\platform-tools\adb.exe"
if exist "%LOCALAPPDATA%\Android\Sdk\platform-tools\adb.exe" set "ADB=%LOCALAPPDATA%\Android\Sdk\platform-tools\adb.exe"
:locate
"%ADB%" get-state >nul 2>nul || (echo Connect one Android device or emulator with USB debugging enabled. & exit /b 1)
"%ADB%" shell run-as %OLD% id >nul 2>nul || (echo The source preview %OLD% is required on this device. & exit /b 1)
"%ADB%" shell run-as %NEW% id >nul 2>nul || (echo Install the destination preview %NEW% first. & exit /b 1)
"%ADB%" shell am force-stop %OLD% || exit /b 1
"%ADB%" shell am force-stop %NEW% || exit /b 1
for %%F in (shared_prefs/Cocos2dxPrefsFile.xml files/quest-wallet-0.json files/quest-wallet-1.json) do (
    "%ADB%" shell "run-as %NEW% sh -c 'test -e %%F'" && (echo The new preview already has a save. Your files have been kept. & exit /b 1)
)
set "TMPDIR=%TEMP%\IceQuest-%RANDOM%-%RANDOM%"
mkdir "%TMPDIR%" || exit /b 1
"%ADB%" shell run-as %NEW% mkdir -p files shared_prefs || goto failed
set "FOUND="
for %%F in (shared_prefs/Cocos2dxPrefsFile.xml files/quest-wallet-0.json files/quest-wallet-1.json) do (
    call :stage %%F
    if errorlevel 1 goto failed
)
if not defined FOUND (echo The previous preview has no saved game yet. & goto failed)
for %%F in (%FOUND%) do (
    "%ADB%" shell run-as %NEW% mv %%F.incoming %%F || goto failed
)
del /q "%TMPDIR%\save.tmp" 2>nul
rmdir "%TMPDIR%"
echo Saved rooms, level progress and wallet copied. You can now open the new preview.
exit /b 0
:stage
"%ADB%" shell "run-as %OLD% sh -c 'test -f %1'" || exit /b 0
"%ADB%" exec-out run-as %OLD% cat %1 > "%TMPDIR%\save.tmp" || exit /b 1
"%ADB%" shell -T "run-as %NEW% sh -c 'cat > %1.incoming'" < "%TMPDIR%\save.tmp" || exit /b 1
"%ADB%" exec-out run-as %NEW% cat %1.incoming > "%TMPDIR%\verify.tmp" || exit /b 1
fc /b "%TMPDIR%\save.tmp" "%TMPDIR%\verify.tmp" >nul || exit /b 1
del /q "%TMPDIR%\verify.tmp"
set "FOUND=%FOUND% %1"
exit /b 0
:failed
echo Transfer did not finish. Your previous game's save is intact.
if exist "%TMPDIR%\*.tmp" del /q "%TMPDIR%\*.tmp"
rmdir "%TMPDIR%"
exit /b 1
