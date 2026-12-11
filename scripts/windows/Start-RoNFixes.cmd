@echo off
setlocal DisableDelayedExpansion
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0Start-RoNFixesRelease.ps1" %*
set "START_RESULT=%errorlevel%"
if not "%START_RESULT%"=="0" if "%~1"=="" pause
exit /b %START_RESULT%
