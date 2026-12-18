@echo off
rem TMC Suite: the whole kit is computed by run_all.ps1 (keys are described there)
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0run_all.ps1" %*
exit /b %ERRORLEVEL%
