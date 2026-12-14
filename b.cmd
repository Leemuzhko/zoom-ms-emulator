@echo off
rem MSVC build of all tools into build\ (Windows, no zig). Usage: b.cmd
rem Set VCVARS to another vcvars64.bat if Visual Studio lives elsewhere.
setlocal
if "%VCVARS%"=="" set VCVARS=C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat
call "%VCVARS%" >nul || exit /b 1
cd /d "%~dp0"
if not exist build mkdir build
set CF=/nologo /O2 /GL /GS- /std:c11 /experimental:c11atomics /Iopcode /FI"%~dp0msvc_shim.h" /Fobuild\
set CORE=cpu.c exec.c decode.c mem.c ais.c cache.c
set SYS=sys.c usb.c
set ERR=0
call :one c6xboot tools\boot.c zdl.c %CORE% %SYS%
call :one c6xzdl tools\zdlstand.c zdl.c elf.c %CORE% %SYS%
call :one c6xtest tools\ctest.c elf.c %CORE% %SYS%
call :one c6xrun tools\c6xrun.c elf.c %CORE% %SYS%
call :one c6xdoom tools\doomrun.c elf.c %CORE% %SYS%
call :one c6xdis tools\dis.c %CORE% %SYS%
call :one aisinfo tools\aisinfo.c %CORE% %SYS%
exit /b %ERR%
:one
set N=%1
shift
set S=
:args
if "%~1"=="" goto go
set S=%S% %1
shift
goto args
:go
cl %CF% /Febuild\%N%.exe %S% /link /LTCG > build\%N%.log 2>&1
if errorlevel 1 (echo FAIL %N% & type build\%N%.log | findstr /i "error" & set ERR=1) else echo ok %N%
exit /b 0
