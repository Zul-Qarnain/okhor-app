@echo off
REM Unregister the Okhor TSF text input processor (elevated).
setlocal
if "%ProgramFiles%"=="" set ProgramFiles=C:\Program Files
set DEST=%ProgramFiles%\Okhor
regsvr32 /u /s "%DEST%\okhor-tip.dll"
del "%DEST%\okhor-tip.dll" "%DEST%\okhor-bridge.dll" 2>nul
echo Okhor TIP unregistered.
endlocal
