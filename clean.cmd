@echo off
rem Awake clean script: deletes every build artifact (build\, dist\ and resource-editor caches).
rem Usage: clean.cmd
setlocal
set "ROOT=%~dp0"
set "RC=0"

for %%D in (build dist) do (
    if exist "%ROOT%%%D\" (
        echo Removing %%D\
        rmdir /s /q "%ROOT%%%D"
        if exist "%ROOT%%%D\" (
            echo error: could not remove %%D\ ^(is a file in use?^) 1>&2
            set "RC=1"
        )
    )
)

rem Visual Studio resource editor cache.
if exist "%ROOT%res\*.aps" (
    echo Removing res\*.aps
    del /f /q "%ROOT%res\*.aps"
)

if "%RC%"=="0" echo Clean.
exit /b %RC%
