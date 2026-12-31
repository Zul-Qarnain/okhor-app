@echo off
REM Register the Okhor TSF text input processor (needs an
REM elevated prompt: registration writes HKLM). Places
REM okhor-tip.dll + okhor-bridge.dll in %ProgramFiles%\Okhor
REM if they sit next to this script, then regsvr32's the TIP.
setlocal
cd /d "%~dp0"
if "%ProgramFiles%"=="" set ProgramFiles=C:\Program Files
set DEST=%ProgramFiles%\Okhor
mkdir "%DEST%" 2>nul
copy /Y okhor-tip.dll "%DEST%\" >nul
copy /Y okhor-bridge.dll "%DEST%\" >nul
regsvr32 /s "%DEST%\okhor-tip.dll"
if errorlevel 1 (
  echo Registration FAILED - run this from an elevated prompt.
  exit /b 1
)
echo Registered. Add "Okhor Bangla" via Settings ^> Time ^& language
echo ^> Language ^& region ^> Add a language ^> Bangla, then the
echo language bar / Win+Space switches to Okhor.
echo Type English; Space commits, 1-9 pick, Ctrl+Alt+T cycles layout.
endlocal
