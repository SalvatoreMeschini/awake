@echo off
rem Awake build wrapper. Usage: build.cmd [msvc^|mingw^|intel^|all] [x64^|arm64] [release^|debug^|asan] [build^|clean^|test^|analyze^|rebuild]
powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%~dp0build.ps1" %*
exit /b %ERRORLEVEL%
