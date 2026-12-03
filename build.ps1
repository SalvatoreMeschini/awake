#requires -Version 5.1
<#
.SYNOPSIS
    Awake build script (Windows PowerShell 5.1 compatible).

.DESCRIPTION
    build.cmd [toolchain] [arch] [config] [target]

      toolchain  msvc (default) | mingw | intel | all
      arch       x64 (default)  | arm64 (MSVC only)
      config     release (default) | debug | asan
      target     build (default) | clean | test | analyze | rebuild

    Arguments may be given in any order. Intermediates go to build\<toolchain>-<arch>-<config>\,
    release output to dist\<toolchain>-<arch>\.

    (C) 2026 Salvatore Meschini. MIT License.
#>
[CmdletBinding()]
param(
    [Parameter(ValueFromRemainingArguments = $true)]
    [string[]]$BuildArgs
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version 2.0

$Root = $PSScriptRoot
$BuildRoot = Join-Path $Root 'build'
$DistRoot = Join-Path $Root 'dist'

# ---------------------------------------------------------------------------
# Arguments
# ---------------------------------------------------------------------------
$Toolchain = 'msvc'
$Arch = $null
$Config = 'release'
$Target = 'build'
foreach ($a in $BuildArgs) {
    $v = $a.ToLowerInvariant().TrimStart('-', '/')
    if ($v -in @('msvc', 'mingw', 'intel', 'all')) { $Toolchain = $v }
    elseif ($v -in @('x64', 'arm64')) { $Arch = $v }
    elseif ($v -in @('release', 'debug', 'asan')) { $Config = $v }
    elseif ($v -in @('build', 'clean', 'test', 'analyze', 'rebuild')) { $Target = $v }
    elseif ($v -in @('h', 'help', '?')) {
        Write-Host 'Usage: build.cmd [msvc|mingw|intel|all] [x64|arm64] [release|debug|asan] [build|clean|test|analyze|rebuild]'
        exit 0
    }
    else {
        Write-Host "error: unknown argument '$a'. Run 'build.cmd help' for usage." -ForegroundColor Red
        exit 2
    }
}

$HostArch = if ($env:PROCESSOR_ARCHITECTURE -eq 'ARM64' -or $env:PROCESSOR_ARCHITEW6432 -eq 'ARM64') { 'arm64' } else { 'x64' }

# ---------------------------------------------------------------------------
# Source lists
# ---------------------------------------------------------------------------
function Get-RelPath([string]$path) {
    $full = [System.IO.Path]::GetFullPath($path)
    if ($full.StartsWith($Root, [System.StringComparison]::OrdinalIgnoreCase)) {
        return $full.Substring($Root.Length).TrimStart('\')
    }
    return $full
}

function Get-Sources([string[]]$patterns) {
    $list = @()
    foreach ($p in $patterns) {
        $list += @(Get-ChildItem -Path (Join-Path $Root $p) -File -ErrorAction SilentlyContinue | Sort-Object Name | ForEach-Object { Get-RelPath $_.FullName })
    }
    return , $list
}

# Modules without UI that the unit tests and tools link against.
# src\core holds the platform-independent logic that the unit tests and tools link against.
$CoreSources = (Get-Sources @('src\core\*.cpp')) + @('src\util\memory.cpp')
$AppSources = Get-Sources @('src\app\*.cpp', 'src\core\*.cpp', 'src\system\*.cpp', 'src\ui\*.cpp', 'src\ui\settings\*.cpp', 'src\util\*.cpp')
$TestSources = (Get-Sources @('tests\*.cpp')) + $CoreSources
$LangcheckSources = @('tools\langcheck.cpp', 'src\core\ini.cpp', 'src\core\i18n.cpp', 'src\util\memory.cpp')

# Direct2D and DirectWrite are loaded at run time (see ui/schedule_wnd.cpp).
$Libs = @('user32', 'gdi32', 'shell32', 'advapi32', 'comctl32', 'ole32', 'uxtheme', 'dwmapi', 'wtsapi32', 'uuid')

# ---------------------------------------------------------------------------
# Helpers
# ---------------------------------------------------------------------------
function Write-Step([string]$msg) { Write-Host "==> $msg" -ForegroundColor Cyan }
function Write-Warn([string]$msg) { Write-Host "warning: $msg" -ForegroundColor Yellow }

function Fail([string]$msg) { throw "BUILD: $msg" }

$script:OriginalEnv = @{}
foreach ($e in [System.Environment]::GetEnvironmentVariables().GetEnumerator()) { $script:OriginalEnv[$e.Key] = $e.Value }

function Restore-Env {
    $current = [System.Environment]::GetEnvironmentVariables()
    foreach ($k in @($current.Keys)) {
        if (-not $script:OriginalEnv.ContainsKey($k)) { [System.Environment]::SetEnvironmentVariable($k, $null) }
    }
    foreach ($k in $script:OriginalEnv.Keys) { [System.Environment]::SetEnvironmentVariable($k, $script:OriginalEnv[$k]) }
}

function Import-EnvFromBatch([string]$batchLine, [string]$cacheFile) {
    $lines = $null
    if ($cacheFile -and (Test-Path $cacheFile)) {
        $lines = Get-Content -LiteralPath $cacheFile -Encoding UTF8
    }
    else {
        $lines = & cmd.exe /d /c "$batchLine >nul 2>&1 && set"
        if ($LASTEXITCODE -ne 0 -or -not $lines) { return $false }
        if ($cacheFile) {
            New-Item -ItemType Directory -Force -Path (Split-Path $cacheFile) | Out-Null
            Set-Content -LiteralPath $cacheFile -Value $lines -Encoding UTF8
        }
    }
    foreach ($l in $lines) {
        $i = $l.IndexOf('=')
        if ($i -gt 0) { [System.Environment]::SetEnvironmentVariable($l.Substring(0, $i), $l.Substring($i + 1)) }
    }
    return $true
}

function Get-FileTime([string]$path) {
    $fi = New-Object System.IO.FileInfo($path)
    if ($fi.Exists) { return $fi.LastWriteTimeUtc.Ticks }
    return [long]0
}

# Runs jobs (hashtables with Exe, Args, Log, Name) with limited parallelism. Returns @(failedCount, warningLines).
function Invoke-Parallel($jobs, [int]$maxParallel) {
    $pending = New-Object System.Collections.Queue
    foreach ($j in $jobs) { $pending.Enqueue($j) }
    $running = @()
    $failed = 0
    $warnings = New-Object System.Collections.ArrayList
    while ($pending.Count -gt 0 -or $running.Count -gt 0) {
        while ($pending.Count -gt 0 -and $running.Count -lt $maxParallel) {
            $j = $pending.Dequeue()
            $cmdLine = "`"`"$($j.Exe)`" $($j.Args) > `"$($j.Log)`" 2>&1`""
            $p = Start-Process -FilePath $env:ComSpec -ArgumentList '/d', '/s', '/c', $cmdLine -NoNewWindow -PassThru -WorkingDirectory $Root
            $null = $p.Handle  # keeps ExitCode available after exit
            $running += , @($p, $j)
        }
        $still = @()
        foreach ($r in $running) {
            $p = $r[0]; $j = $r[1]
            if ($p.HasExited) {
                $p.WaitForExit()
                $out = @()
                if (Test-Path $j.Log) { $out = @(Get-Content -LiteralPath $j.Log) }
                $shown = @($out | Where-Object { $_ -and ($_.Trim() -ne $j.Name) -and ($_ -notmatch '^\s*$') })
                if ($p.ExitCode -ne 0) {
                    $failed++
                    Write-Host "  FAILED  $($j.Name)" -ForegroundColor Red
                    $shown | ForEach-Object { Write-Host "    $_" }
                }
                else {
                    Write-Host "  ok      $($j.Name)"
                    foreach ($line in $shown) {
                        if ($line -match 'warning') {
                            [void]$warnings.Add($line)
                            Write-Host "    $line" -ForegroundColor Yellow
                        }
                    }
                }
            }
            else { $still += , $r }
        }
        $running = $still
        if ($running.Count -gt 0) { Start-Sleep -Milliseconds 40 }
    }
    return @($failed, $warnings)
}

# ---------------------------------------------------------------------------
# Toolchain discovery
# ---------------------------------------------------------------------------
function Find-VsInstall {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (-not (Test-Path $vswhere)) { return $null }
    foreach ($range in @('[18.0,19.0)', '[17.0,18.0)')) {
        $p = & $vswhere -latest -prerelease -products * -version $range -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath 2>$null
        if (-not $p) {
            $p = & $vswhere -latest -prerelease -products * -version $range -property installationPath 2>$null
        }
        if ($p) {
            $p = @($p)[0]
            if (Test-Path (Join-Path $p 'VC\Auxiliary\Build\vcvarsall.bat')) { return $p }
        }
    }
    return $null
}

# Picks a VC tools version that can build for $arch on this host (the default one when it can).
function Find-VcToolsVersion([string]$vs, [string]$arch) {
    $hostDir = if ($HostArch -eq 'arm64') { 'Hostarm64' } else { 'Hostx64' }
    $msvc = Join-Path $vs 'VC\Tools\MSVC'
    $default = $null
    foreach ($f in @('Microsoft.VCToolsVersion.v145.default.txt', 'Microsoft.VCToolsVersion.default.txt')) {
        $file = Join-Path $vs "VC\Auxiliary\Build\$f"
        if (Test-Path $file) { $default = (Get-Content -LiteralPath $file | Select-Object -First 1).Trim(); break }
    }
    if ($default -and (Test-Path (Join-Path $msvc "$default\bin\$hostDir\$arch\cl.exe"))) { return $default }
    $versions = @(Get-ChildItem -Path $msvc -Directory -ErrorAction SilentlyContinue | Sort-Object { [version]$_.Name } -Descending)
    foreach ($v in $versions) {
        if (Test-Path (Join-Path $v.FullName "bin\$hostDir\$arch\cl.exe")) { return $v.Name }
    }
    return $null
}

function Initialize-Msvc([string]$arch, [bool]$withIntel) {
    $vs = Find-VsInstall
    if (-not $vs) { return 'Visual Studio 2026/2022 with the C++ workload was not found (vswhere)' }
    $ver = Find-VcToolsVersion $vs $arch
    if (-not $ver) { return "no MSVC toolset in '$vs' can target $arch from a $HostArch host" }
    $vcvars = Join-Path $vs 'VC\Auxiliary\Build\vcvarsall.bat'
    $vcArg = if ($HostArch -eq $arch) { $arch } elseif ($HostArch -eq 'x64') { 'x64_arm64' } else { 'arm64_amd64' }
    $line = "call `"$vcvars`" $vcArg -vcvars_ver=$ver"
    $cacheName = "env-msvc-$vcArg-$ver"
    if ($withIntel) {
        $intelEnv = Find-IntelEnv
        if (-not $intelEnv) { return 'Intel oneAPI (compiler\latest\env\vars.bat or setvars.bat) was not found' }
        $intelEnvTime = Get-FileTime $intelEnv
        $line = "$line && call `"$intelEnv`" intel64"
        if ($intelEnv -like '*setvars.bat') { $line += ' --force' }
        $cacheName = "env-intel-$vcArg-$ver"
    }
    $cache = Join-Path $BuildRoot "$cacheName.txt"
    $scriptTime = Get-FileTime $vcvars
    if ($withIntel -and $intelEnvTime -gt $scriptTime) { $scriptTime = $intelEnvTime }
    if ((Test-Path $cache) -and (Get-FileTime $cache) -lt $scriptTime) { Remove-Item -LiteralPath $cache -Force }
    if (-not (Import-EnvFromBatch $line $cache)) {
        if (Test-Path $cache) { Remove-Item -LiteralPath $cache -Force }
        return "failed to initialise the environment ($line)"
    }
    $missing = $null
    if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) { $missing = 'cl.exe is not on PATH after vcvarsall' }
    elseif ($withIntel -and -not (Get-Command icx-cl.exe -ErrorAction SilentlyContinue)) { $missing = 'icx-cl.exe is not on PATH after the oneAPI environment script' }
    if ($missing) {
        # The cached environment is out of date (toolchain updated or removed): forget it.
        if (Test-Path $cache) { Remove-Item -LiteralPath $cache -Force }
        return $missing
    }
    $script:ToolInfo = "MSVC $ver ($([System.IO.Path]::GetFileName($vs.TrimEnd('\'))))"
    return $null
}

# Returns the oneAPI script that puts icx-cl on PATH. The compiler's own env\vars.bat is preferred: the full
# setvars.bat also initialises every other oneAPI component and trips over the parentheses of
# "Program Files (x86)" in PATH on some installations.
function Find-IntelEnv {
    $roots = @()
    # An explicit location wins; then the standard installer folders; then a few common developer folders.
    foreach ($v in @($env:AWAKE_ONEAPI_ROOT, $env:ONEAPI_ROOT)) { if ($v) { $roots += $v } }
    $roots += (Join-Path ${env:ProgramFiles(x86)} 'Intel\oneAPI')
    $roots += (Join-Path $env:ProgramFiles 'Intel\oneAPI')
    foreach ($drive in @('C:', 'D:', 'E:')) {
        foreach ($sub in @('Intel\oneAPI', 'Dev\Intel', 'Dev\Cpp\Intel', 'Dev\oneAPI')) { $roots += "$drive\$sub" }
    }
    foreach ($r in $roots) {
        $compilerVars = Join-Path $r 'compiler\latest\env\vars.bat'
        if (Test-Path $compilerVars) { return $compilerVars }
        $setvars = Join-Path $r 'setvars.bat'
        if (Test-Path $setvars) { return $setvars }
    }
    return $null
}

# MinGW-w64 means GCC targeting x64: the compiler flags below are GCC's (Clang rejects -flto-partition).
function Find-MinGW {
    $names = @('g++.exe', 'x86_64-w64-mingw32-g++.exe')
    $dirs = @()
    foreach ($d in ($env:PATH -split ';')) { if ($d) { $dirs += $d } }
    $dirs += @('C:\msys64\ucrt64\bin', 'C:\msys64\mingw64\bin', 'C:\tools\msys64\ucrt64\bin')
    foreach ($d in $dirs) {
        foreach ($n in $names) {
            $exe = Join-Path $d $n
            if (-not (Test-Path -LiteralPath $exe)) { continue }
            $machine = ''
            try { $machine = (& $exe -dumpmachine 2>$null | Select-Object -First 1) } catch { $machine = '' }
            if (-not $machine -or $machine -notmatch 'x86_64-.*mingw') { continue }
            # A clang++ installed as g++ (some LLVM distributions do this) is not supported either.
            $version = (& $exe --version 2>$null | Select-Object -First 1)
            if ($version -match 'clang') { continue }
            $rc = $null
            $triple = $machine.Trim()
            foreach ($r in @("$triple-windres.exe", 'windres.exe')) {
                if (Test-Path (Join-Path $d $r)) { $rc = Join-Path $d $r; break }
            }
            if (-not $rc) { continue }
            return @{ Cxx = $exe; Rc = $rc; Bin = $d; Version = $version }
        }
    }
    return $null
}

# ---------------------------------------------------------------------------
# Compiler flag sets
# ---------------------------------------------------------------------------
function Get-Flags([string]$tc, [string]$arch, [string]$config, [bool]$analyze) {
    $f = @{}
    if ($tc -eq 'msvc' -or $tc -eq 'intel') {
        $common = '/nologo /c /std:c++20 /permissive- /Zc:__cplusplus /Zc:inline /utf-8 /W4 /EHs-c- /GR- /D_HAS_EXCEPTIONS=0 ' +
                  '/DUNICODE /D_UNICODE /D_WIN32_WINNT=0x0A00 /DWINVER=0x0A00 /DNTDDI_VERSION=0x0A000006 /D_USE_STD_VECTOR_ALGORITHMS=0 /Zc:threadSafeInit- /external:anglebrackets /external:W0 /Z7 /GS /Isrc'
        if ($tc -eq 'intel') {
            $common = $common -replace '/Zc:inline ', '' -replace ' /external:anglebrackets /external:W0', ' /clang:-Wno-unknown-pragmas'
        }
        switch ($config) {
            'release' {
                # icx 2026.1: /O1 /Qipo (size-optimised IR + LTO) miscompiles a simple array comparison (see the durations
                # tests); /O2 /Qipo is correct but larger. Intel release builds use /O1 without IPO.
                if ($tc -eq 'msvc') { $opt = '/O1 /GL /Gy /Gw /MT /DNDEBUG' } else { $opt = '/O1 /Gy /MT /DNDEBUG' }
            }
            'debug' { $opt = '/Od /MTd /D_DEBUG /RTC1' }
            'asan' { $opt = '/Od /MT /fsanitize=address /DAWAKE_ASAN /DAWAKE_DEBUG_LOG /DAWAKE_SELFTEST' }
        }
        $f.Compile = "$common $opt"
        if ($analyze) { $f.Compile += ' /analyze /analyze:external- /DAWAKE_ANALYZE' }
        $link = '/nologo /DYNAMICBASE /NXCOMPAT /MANIFEST:NO /DEBUG /PDBALTPATH:%_PDB% /INCREMENTAL:NO'
        if ($arch -eq 'x64') { $link += ' /HIGHENTROPYVA /CETCOMPAT' }
        if ($config -eq 'release') {
            $link += ' /OPT:REF /OPT:ICF'
            if ($tc -eq 'msvc') { $link += ' /LTCG' }
        }
        $f.Link = $link
        $f.Libs = ($Libs | ForEach-Object { "$_.lib" }) -join ' '
    }
    else {
        $common = '-std=c++20 -municode -fno-exceptions -fno-rtti -fno-asynchronous-unwind-tables -fno-threadsafe-statics ' +
                  '-ffunction-sections -fdata-sections -Wall -Wextra -Wpedantic -finput-charset=UTF-8 -fexec-charset=UTF-8 ' +
                  '-DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0A00 -DWINVER=0x0A00 -DNTDDI_VERSION=0x0A000006 -Isrc'
        switch ($config) {
            'release' { $opt = '-Os -flto -flto-partition=one -DNDEBUG' }
            'debug' { $opt = '-O0 -g -D_DEBUG' }
            'asan' { $opt = '' }
        }
        $f.Compile = "$common $opt"
        $f.Link = '-static -municode -Wl,--gc-sections -Wl,--dynamicbase -Wl,--nxcompat'
        if ($arch -eq 'x64') { $f.Link += ' -Wl,--high-entropy-va' }
        if ($config -eq 'release') { $f.Link = "-Os -flto -flto-partition=one -s $($f.Link)" } else { $f.Link = "-g $($f.Link)" }
        $f.Libs = ($Libs | ForEach-Object { "-l$_" }) -join ' '
    }
    return $f
}

# ---------------------------------------------------------------------------
# Dependency tracking
# ---------------------------------------------------------------------------
function Get-Dependencies([string]$depFile, [string]$kind) {
    if (-not (Test-Path -LiteralPath $depFile)) { return $null }
    $deps = @()
    try {
        if ($kind -eq 'json') {
            $j = Get-Content -LiteralPath $depFile -Raw | ConvertFrom-Json
            foreach ($inc in $j.Data.Includes) {
                if ($inc.StartsWith($Root, [System.StringComparison]::OrdinalIgnoreCase)) { $deps += $inc }
            }
        }
        else {
            $text = (Get-Content -LiteralPath $depFile -Raw) -replace '\\\r?\n', ' '
            $idx = $text.IndexOf(': ')
            if ($idx -lt 0) { return $null }
            $body = $text.Substring($idx + 2) -replace '\\ ', [char]1
            foreach ($tok in ($body -split '\s+')) {
                if (-not $tok) { continue }
                $p = $tok.Replace([string][char]1, ' ')
                if (-not [System.IO.Path]::IsPathRooted($p)) { $p = Join-Path $Root $p }
                if ($p.StartsWith($Root, [System.StringComparison]::OrdinalIgnoreCase)) { $deps += $p }
            }
        }
    }
    catch { return $null }
    return , $deps
}

function Test-UpToDate([string]$obj, [string]$src, [string]$depFile, [string]$kind) {
    $objTime = Get-FileTime $obj
    if ($objTime -eq 0) { return $false }
    if ((Get-FileTime (Join-Path $Root $src)) -gt $objTime) { return $false }
    $deps = Get-Dependencies $depFile $kind
    if ($null -eq $deps) { return $false }
    foreach ($d in $deps) {
        $t = Get-FileTime $d
        if ($t -eq 0 -or $t -gt $objTime) { return $false }
    }
    return $true
}

# ---------------------------------------------------------------------------
# One toolchain/arch/config build
# ---------------------------------------------------------------------------
function Invoke-OneBuild([string]$tc, [string]$arch, [string]$config, [string]$target) {
    $sw = [System.Diagnostics.Stopwatch]::StartNew()
    $result = [ordered]@{ Toolchain = $tc; Arch = $arch; Config = $config; Status = 'ok'; Size = ''; Warnings = 0; Time = '' }
    $outDir = Join-Path $BuildRoot "$tc-$arch-$config"
    $distDir = Join-Path $DistRoot "$tc-$arch"

    try {
        if ($target -eq 'clean' -or $target -eq 'rebuild') {
            Write-Step "Cleaning $tc-$arch-$config"
            if (Test-Path $outDir) { Remove-Item -Recurse -Force -LiteralPath $outDir }
            if ($config -eq 'release' -and (Test-Path $distDir)) { Remove-Item -Recurse -Force -LiteralPath $distDir }
            if ($target -eq 'clean') { $result.Status = 'cleaned'; return $result }
        }

        if ($tc -eq 'intel' -and $arch -ne 'x64') { $result.Status = 'skipped (Intel builds x64 only)'; return $result }
        if ($tc -eq 'mingw' -and $arch -ne 'x64') { $result.Status = 'skipped (MinGW builds x64 only)'; return $result }
        if ($config -eq 'asan' -and $tc -ne 'msvc') { $result.Status = 'skipped (asan is MSVC only)'; return $result }
        if ($target -eq 'analyze' -and $tc -ne 'msvc') { $result.Status = 'skipped (analyze is MSVC only)'; return $result }

        # --- Toolchain environment -------------------------------------------------------------------------
        Restore-Env
        $script:ToolInfo = ''
        $mingw = $null
        if ($tc -eq 'msvc' -or $tc -eq 'intel') {
            $err = Initialize-Msvc $arch ($tc -eq 'intel')
            if ($err) {
                if ($Toolchain -eq 'all') { Write-Warn "$tc ${arch}: $err. Skipping."; $result.Status = 'skipped (not found)'; return $result }
                Fail $err
            }
            $cxx = if ($tc -eq 'intel') { 'icx-cl.exe' } else { 'cl.exe' }
            $linker = if ($tc -eq 'intel') { 'icx-cl.exe' } else { 'link.exe' }
            $rcExe = 'rc.exe'
            $objExt = '.obj'
            if ($tc -eq 'intel') { $script:ToolInfo = ((& $env:ComSpec /d /c 'icx-cl.exe --version 2>&1') | Select-Object -First 1) }
        }
        else {
            $mingw = Find-MinGW
            if (-not $mingw) {
                $why = 'MinGW-w64 g++ was not found'
                if ($Toolchain -eq 'all') { Write-Warn "mingw ${arch}: $why. Skipping."; $result.Status = 'skipped (not found)'; return $result }
                Fail $why
            }
            $env:PATH = "$($mingw.Bin);$env:PATH"
            $cxx = $mingw.Cxx
            $linker = $mingw.Cxx
            $rcExe = $mingw.Rc
            $objExt = '.o'
            $script:ToolInfo = $mingw.Version
        }
        Write-Step "Building $tc $arch $config ($($script:ToolInfo))"

        $analyze = ($target -eq 'analyze')
        $flags = Get-Flags $tc $arch $config $analyze
        $objDir = Join-Path $outDir ($(if ($analyze) { 'analyze' } else { 'obj' }))
        New-Item -ItemType Directory -Force -Path $objDir | Out-Null

        # Rebuild everything when the flags or the compiler change.
        $stamp = Join-Path $objDir 'flags.txt'
        $stampText = "$cxx|$($script:ToolInfo)|$($flags.Compile)"
        if (-not (Test-Path $stamp) -or (Get-Content -LiteralPath $stamp -Raw).Trim() -ne $stampText) {
            Get-ChildItem -Path $objDir -File -ErrorAction SilentlyContinue | Remove-Item -Force
            Set-Content -LiteralPath $stamp -Value $stampText -Encoding UTF8
        }

        # --- Compile -----------------------------------------------------------------------------------------
        $wantTests = ($target -eq 'test')
        # Release builds also ship langcheck, so translators can check their files without a compiler.
        $wantLangcheck = $wantTests -or $config -eq 'release'
        $all = @() + $AppSources
        if ($wantTests) { $all += $TestSources }
        if ($wantLangcheck) { $all += $LangcheckSources }
        $all = @($all | Select-Object -Unique)

        $seen = @{}
        foreach ($s in $all) {
            $b = [System.IO.Path]::GetFileNameWithoutExtension($s).ToLowerInvariant()
            if ($seen.ContainsKey($b) -and $seen[$b] -ne $s) { Fail "two sources share the object name '$b': $($seen[$b]) and $s" }
            $seen[$b] = $s
        }

        $jobs = @()
        foreach ($s in $all) {
            $base = [System.IO.Path]::GetFileNameWithoutExtension($s)
            $obj = Join-Path $objDir "$base$objExt"
            $log = Join-Path $objDir "$base.log"
            if ($tc -eq 'msvc') {
                $dep = Join-Path $objDir "$base.json"; $kind = 'json'
                $cargs = "$($flags.Compile) /sourceDependencies `"$dep`" /Fo`"$obj`" `"$s`""
            }
            elseif ($tc -eq 'intel') {
                $dep = Join-Path $objDir "$base.d"; $kind = 'make'
                $cargs = "$($flags.Compile) /clang:-MMD /clang:-MF`"$dep`" /Fo`"$obj`" `"$s`""
            }
            else {
                $dep = Join-Path $objDir "$base.d"; $kind = 'make'
                $relObj = Get-RelPath $obj
                $cargs = "$($flags.Compile) -MMD -MF `"$(Get-RelPath $dep)`" -c `"$s`" -o `"$relObj`""
            }
            if (-not $analyze -and (Test-UpToDate $obj $s $dep $kind)) { continue }
            $jobs += @{ Exe = $cxx; Args = $cargs; Log = $log; Name = [System.IO.Path]::GetFileName($s) }
        }

        $parallel = [Math]::Max(2, [Environment]::ProcessorCount)
        if ($jobs.Count -gt 0) {
            $r = Invoke-Parallel $jobs $parallel
            $result.Warnings += $r[1].Count
            if ($r[0] -gt 0) { Fail "$($r[0]) source file(s) failed to compile" }
        }
        else { Write-Host '  all objects are up to date' }

        if ($analyze) {
            if ($result.Warnings -gt 0) { Fail "/analyze reported $($result.Warnings) warning(s)" }
            $result.Status = 'analyze clean'
            return $result
        }

        # --- Resources ---------------------------------------------------------------------------------------
        $resOut = Join-Path $outDir ($(if ($tc -eq 'mingw') { 'Awake.res.o' } else { 'Awake.res' }))
        $resInputs = @(Get-ChildItem -Path (Join-Path $Root 'res') -File | ForEach-Object { $_.FullName })
        $resTime = Get-FileTime $resOut
        $resStale = ($resTime -eq 0)
        foreach ($ri in $resInputs) { if ((Get-FileTime $ri) -gt $resTime) { $resStale = $true } }
        if ($resStale) {
            Write-Host '  rc      Awake.rc'
            $defs = if ($config -eq 'release') { '' } else { '-D_DEBUG' }
            $savedPreference = $ErrorActionPreference
            $ErrorActionPreference = 'Continue'  # stderr output from a native tool is not an error by itself
            if ($tc -eq 'mingw') {
                $out = & $rcExe -c 65001 -O coff --include-dir res $defs -i res\Awake.rc -o (Get-RelPath $resOut) 2>&1
            }
            else {
                $rcDefs = if ($config -eq 'release') { '' } else { '/d_DEBUG' }
                $out = & $rcExe /nologo /c65001 /i res $rcDefs /fo $resOut res\Awake.rc 2>&1
            }
            $ErrorActionPreference = $savedPreference
            if ($LASTEXITCODE -ne 0) { $out | ForEach-Object { Write-Host "    $_" }; Fail 'resource compilation failed' }
        }

        # --- Link --------------------------------------------------------------------------------------------
        function Invoke-Link([string]$exeName, [string[]]$sources, [bool]$gui, [bool]$withRes) {
            $exe = Join-Path $outDir $exeName
            $objs = @($sources | ForEach-Object { Join-Path $objDir ([System.IO.Path]::GetFileNameWithoutExtension($_) + $objExt) })
            $objList = ($objs | ForEach-Object { "`"$_`"" }) -join ' '
            if ($withRes) { $objList += " `"$resOut`"" }
            $logFile = Join-Path $outDir "$exeName.link.log"
            if ($tc -eq 'msvc') {
                $sub = if ($gui) { '/SUBSYSTEM:WINDOWS' } else { '/SUBSYSTEM:CONSOLE' }
                $entryArgs = "$($flags.Link) $sub /OUT:`"$exe`" $objList $($flags.Libs)"
            }
            elseif ($tc -eq 'intel') {
                $sub = if ($gui) { '/SUBSYSTEM:WINDOWS' } else { '/SUBSYSTEM:CONSOLE' }
                $ipo = ''
                $entryArgs = "/nologo $ipo -fuse-ld=lld $objList /Fe`"$exe`" /link $($flags.Link) $sub $($flags.Libs)"
            }
            else {
                $sub = if ($gui) { '-mwindows' } else { '-mconsole' }
                $entryArgs = "$($flags.Link) $sub -o `"$(Get-RelPath $exe)`" $objList $($flags.Libs)"
            }
            $linkStamp = "$exe.link.txt"
            $exeTime = Get-FileTime $exe
            $stale = ($exeTime -eq 0)
            foreach ($o in $objs) { if ((Get-FileTime $o) -gt $exeTime) { $stale = $true } }
            if ($withRes -and (Get-FileTime $resOut) -gt $exeTime) { $stale = $true }
            if (-not (Test-Path $linkStamp) -or (Get-Content -LiteralPath $linkStamp -Raw).Trim() -ne $entryArgs.Trim()) { $stale = $true }
            if (-not $stale) { Write-Host "  up to date $exeName"; return $exe }
            Write-Host "  link    $exeName"
            $r = Invoke-Parallel @(@{ Exe = $linker; Args = $entryArgs; Log = $logFile; Name = $exeName }) 1
            $script:LinkWarnings += $r[1].Count
            if ($r[0] -gt 0) {
                if (Test-Path $linkStamp) { Remove-Item -LiteralPath $linkStamp -Force }
                Fail "linking $exeName failed"
            }
            Set-Content -LiteralPath $linkStamp -Value $entryArgs -Encoding UTF8
            return $exe
        }

        $script:LinkWarnings = 0
        $appExe = Invoke-Link 'Awake.exe' $AppSources $true $true
        $result.Size = '{0:N1} KB' -f ((Get-Item -LiteralPath $appExe).Length / 1KB)

        if ($wantLangcheck) { $lcExe = Invoke-Link 'langcheck.exe' $LangcheckSources $false $false }
        if ($wantTests) {
            $testExe = Invoke-Link 'tests.exe' $TestSources $false $false
            if ($arch -ne $HostArch) {
                Write-Warn "cannot run $arch tests on a $HostArch host; built only."
            }
            else {
                Write-Step 'Running unit tests'
                Push-Location $Root
                try { & $testExe | Write-Host; $testCode = $LASTEXITCODE } finally { Pop-Location }
                if ($testCode -ne 0) { Fail 'unit tests failed' }
                Write-Step 'Running langcheck'
                & $lcExe (Join-Path $Root 'languages') (Join-Path $Root 'languages\en.ini') | Write-Host
                if ($LASTEXITCODE -ne 0) { Fail 'langcheck reported problems' }
            }
        }
        $result.Warnings += $script:LinkWarnings

        # --- Dist --------------------------------------------------------------------------------------------
        if ($config -eq 'release') {
            # languages\ holds the translations and the language file checker, so translators find it next to them.
            $distLang = Join-Path $distDir 'languages'
            New-Item -ItemType Directory -Force -Path $distLang | Out-Null
            Copy-Item -LiteralPath $appExe -Destination $distDir -Force
            Get-ChildItem -Path $distLang -File | Remove-Item -Force
            Copy-Item -Path (Join-Path $Root 'languages\*.ini') -Destination $distLang -Force
            Copy-Item -LiteralPath $lcExe -Destination $distLang -Force
            Copy-Item -LiteralPath (Join-Path $Root 'LICENSE') -Destination $distDir -Force
            Copy-Item -LiteralPath (Join-Path $Root 'README.md') -Destination $distDir -Force
            # docs\ holds the README's screenshots (stale screenshots, and langcheck from older builds, are removed).
            $distDocs = Join-Path $distDir 'docs'
            New-Item -ItemType Directory -Force -Path $distDocs | Out-Null
            Remove-Item -LiteralPath (Join-Path $distDocs 'langcheck.exe') -Force -ErrorAction SilentlyContinue
            Get-ChildItem -Path $distDocs -Filter '*.png' -File | Remove-Item -Force
            Copy-Item -Path (Join-Path $Root 'docs\*.png') -Destination $distDocs -Force
        }
        if ($result.Warnings -gt 0) { $result.Status = 'ok (warnings)' }
    }
    catch {
        $m = $_.Exception.Message
        if ($m.StartsWith('BUILD: ')) { $m = $m.Substring(7) } else { $m = "$m ($($_.InvocationInfo.PositionMessage))" }
        Write-Host "error: $m" -ForegroundColor Red
        $result.Status = 'FAILED'
    }
    finally {
        $sw.Stop()
        $result.Time = '{0:N1} s' -f $sw.Elapsed.TotalSeconds
    }
    return $result
}

# ---------------------------------------------------------------------------
# Main
# ---------------------------------------------------------------------------
$combos = @()
if ($Toolchain -eq 'all') {
    $archs = if ($Arch) { @($Arch) } else { @('x64', 'arm64') }
    foreach ($tc in @('msvc', 'mingw', 'intel')) {
        foreach ($a in $archs) {
            if ($tc -ne 'msvc' -and $a -ne 'x64') { continue }  # only MSVC builds ARM64
            $combos += , @($tc, $a)
        }
    }
}
else {
    $combos += , @($Toolchain, $(if ($Arch) { $Arch } else { 'x64' }))
}

Push-Location -LiteralPath $Root
$results = @()
$totalSw = [System.Diagnostics.Stopwatch]::StartNew()
foreach ($c in $combos) {
    $results += New-Object PSObject -Property (Invoke-OneBuild $c[0] $c[1] $Config $Target)
}
Restore-Env
Pop-Location
$totalSw.Stop()

Write-Host ''
Write-Host 'Summary' -ForegroundColor Cyan
$results | Select-Object Toolchain, Arch, Config, Status, Size, Warnings, Time | Format-Table -AutoSize | Out-String -Width 200 | Write-Host
Write-Host ('Total time: {0:N1} s' -f $totalSw.Elapsed.TotalSeconds)

$failed = @($results | Where-Object { $_.Status -eq 'FAILED' })
if ($failed.Count -gt 0) { exit 1 }
exit 0
