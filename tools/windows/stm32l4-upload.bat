@echo off
setlocal DisableDelayedExpansion
rem Append one mark per retry so the bar also works in the Arduino console.
set "remaining=.........."
<nul set /p "=Waiting for DFU ["
:wait
"%~dp0dfu-util.exe" -l -d 0483:df11 | findstr /i /l /c:"0483:df11" >nul
if not errorlevel 1 goto upload
if not defined remaining (
    echo ] timed out
    exit /b 1
)
<nul set /p "=#"
set "remaining=%remaining:~1%"
ping -n 2 127.0.0.1 >nul
goto wait

:upload
echo %remaining%] ready
powershell.exe -NoProfile -NonInteractive -ExecutionPolicy Bypass -File "%~dp0dfu-progress.ps1" "%~1:%~2,0x0483:0xdf11" "%~3"
exit /b %errorlevel%
