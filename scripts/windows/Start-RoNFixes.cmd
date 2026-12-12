@echo off
if not exist "%~dp0Start-RONModBase.cmd" (
    echo Extract RoNFixes into the RONModBase directory before starting it.
    pause
    exit /b 1
)
call "%~dp0Start-RONModBase.cmd" -Profile RoNFixes.ini %*
exit /b %errorlevel%
