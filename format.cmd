@echo off
rem Awake source formatter: checks or applies the style in .clang-format with clang-format 16 or newer.
rem Usage: format.cmd [check^|fix] [file^|folder ...]
rem   check  (default) lists the files that differ from the style; exit code 1 if there are any
rem   fix    reformats those files in place
rem Without files or folders it covers every C++ source in src\, tests\, tools\ and res\.
rem clang-format is taken from %%CLANG_FORMAT%%, then PATH, then LLVM's and Visual Studio's install folders.
setlocal EnableExtensions DisableDelayedExpansion
set "ROOT=%~dp0"
set "CFG=%ROOT%.clang-format"
set "MODE=check"
set "COUNT=0"
set "BAD=0"
set "FAILED=0"
set "TARGETS="

if "%~1"=="/?" goto usage
call :parse_args %*
if errorlevel 3 goto usage
if errorlevel 1 exit /b 2

call :find_clang_format || exit /b 2
"%CF%" "--style=file:%CFG%" --dump-config >nul || (
    >&2 echo error: clang-format cannot use .clang-format ^(see above^).
    exit /b 2
)

rem The files and folders given, or else every source folder.
if defined TARGETS goto targets
for %%D in (src tests tools res) do if exist "%ROOT%%%D\" call :scan_dir "%ROOT%%%D"
goto report

:targets
if "%~1"=="" goto report
if /i "%~1"=="check" (shift & goto targets)
if /i "%~1"=="fix" (shift & goto targets)
if exist "%~f1\" (call :scan_dir "%~f1") else call :one "%~f1"
shift
goto targets

:report
if "%COUNT%"=="0" (
    echo No C++ files found.
    exit /b 0
)
if not "%FAILED%"=="0" (
    >&2 echo error: clang-format failed on %FAILED% file^(s^).
    exit /b 2
)
if "%MODE%"=="fix" (
    if "%BAD%"=="0" (echo Checked %COUNT% file^(s^): all already follow .clang-format.) else echo Formatted %BAD% of %COUNT% file^(s^).
    exit /b 0
)
if "%BAD%"=="0" (
    echo Checked %COUNT% file^(s^): all follow .clang-format.
    exit /b 0
)
>&2 echo %BAD% of %COUNT% file^(s^) do not follow .clang-format. Run 'format.cmd fix' to reformat them.
exit /b 1

:usage
echo Usage: format.cmd [check^|fix] [file^|folder ...]
echo   check  ^(default^) lists the files that differ from .clang-format; exit code 1 if there are any
echo   fix    reformats those files in place
echo Without files or folders it covers src\, tests\, tools\ and res\.
echo Set CLANG_FORMAT to the full path of clang-format.exe to pick a specific version ^(16 or newer^).
echo To check every commit as well: git config core.hooksPath .githooks
exit /b 0

rem ---------------------------------------------------------------------------------------------------------------
rem Subroutines
rem ---------------------------------------------------------------------------------------------------------------

rem :parse_args -- sets MODE and TARGETS. Exit code 0 to go on, 2 on a bad argument, 3 for help.
:parse_args
if "%~1"=="" exit /b 0
if /i "%~1"=="check" (set "MODE=check" & shift & goto parse_args)
if /i "%~1"=="fix" (set "MODE=fix" & shift & goto parse_args)
if /i "%~1"=="help" exit /b 3
if /i "%~1"=="-h" exit /b 3
if /i "%~1"=="--help" exit /b 3
if not exist "%~f1" (
    >&2 echo error: '%~1' does not exist. Run 'format.cmd help' for usage.
    exit /b 2
)
set "TARGETS=1"
shift
goto parse_args

:scan_dir
for /r "%~1" %%F in (*.cpp *.h *.hpp *.inl) do call :one "%%F"
exit /b 0

rem :one FULLPATH -- checks one file and, in fix mode, reformats it.
:one
set /a COUNT+=1
set "FILE=%~1"
call set "REL=%%FILE:%ROOT%=%%"
set "WARNINGS=0"
set "LINE="
for /f "tokens=3 delims=:" %%L in ('call "%%CF%%" --dry-run "--style=file:%%CFG%%" "%%FILE%%" 2^>^&1 ^| findstr /c:": warning: "') do (
    set /a WARNINGS+=1
    if not defined LINE set "LINE=%%L"
)
rem Paths are expanded outside parenthesised blocks only, so a ")" in a folder name cannot end a block early.
if not "%WARNINGS%"=="0" goto one_differs
rem No warnings: either the file is formatted, or clang-format itself failed (unreadable file, for instance).
"%CF%" --dry-run --Werror "--style=file:%CFG%" "%FILE%" >nul 2>&1 && exit /b 0
>&2 echo error: clang-format failed on %REL%:
>&2 "%CF%" --dry-run "--style=file:%CFG%" "%FILE%"
set /a FAILED+=1
exit /b 0

:one_differs
set /a BAD+=1
if "%MODE%"=="check" goto one_report
"%CF%" -i "--style=file:%CFG%" "%FILE%" && goto one_fixed
>&2 echo error: clang-format could not rewrite %REL%
set /a FAILED+=1
exit /b 0
:one_fixed
echo   formatted %REL%
exit /b 0
:one_report
echo   %REL%: %WARNINGS% place^(s^), first at line %LINE%
exit /b 0

rem :find_clang_format -- sets CF to a clang-format.exe of version 16 or newer.
:find_clang_format
set "CF="
if defined CLANG_FORMAT set "CF=%CLANG_FORMAT%"
if not defined CF for /f "delims=" %%P in ('where clang-format.exe 2^>nul') do if not defined CF set "CF=%%P"
if not defined CF if exist "%ProgramFiles%\LLVM\bin\clang-format.exe" set "CF=%ProgramFiles%\LLVM\bin\clang-format.exe"
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not defined CF if exist "%VSWHERE%" call :find_in_vs VC\Tools\Llvm\x64\bin\clang-format.exe
if not defined CF if exist "%VSWHERE%" call :find_in_vs VC\Tools\Llvm\bin\clang-format.exe
if not defined CF (
    >&2 echo error: clang-format not found. Install LLVM ^(winget install LLVM.LLVM^), or the "C++ Clang tools for Windows"
    >&2 echo        component of Visual Studio, or set CLANG_FORMAT to the full path of clang-format.exe.
    exit /b 1
)
rem No parenthesised blocks from here on: CF may contain ")" (Program Files (x86)), which would end a block.
if not exist "%CF%" goto cf_missing
set "CFVER="
for /f "delims=" %%V in ('call "%%CF%%" --version 2^>nul') do if not defined CFVER set "CFVER=%%V"
if not defined CFVER set "CFVER=unknown version"
set "MAJOR=%CFVER:*version =%"
for /f "delims=. " %%M in ("%MAJOR%") do set "MAJOR=%%M"
set /a "MAJOR=MAJOR" 2>nul || set "MAJOR=0"
if %MAJOR% LSS 16 goto cf_old
echo Using %CFVER% ^(%CF%^)
exit /b 0

:cf_missing
>&2 echo error: CLANG_FORMAT points to "%CF%", which does not exist.
exit /b 1

:cf_old
>&2 echo error: "%CF%" is "%CFVER%"; .clang-format needs clang-format 16 or newer.
>&2 echo        Set CLANG_FORMAT to the full path of a newer clang-format.exe.
exit /b 1

:find_in_vs
for /f "delims=" %%P in ('call "%%VSWHERE%%" -latest -prerelease -products * -find %1 2^>nul') do if not defined CF set "CF=%%P"
exit /b 0
