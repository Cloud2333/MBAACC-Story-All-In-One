@echo off
setlocal
pushd "%~dp0" || exit /b 1
set "PYTHONDONTWRITEBYTECODE=1"
set "PYTHONUTF8=1"
set "DLL_ONLY="
if /i "%~1"=="--dll-only" (
  set "DLL_ONLY=1"
  goto :setup_msvc
)
set "BUILD_PYTHON="
for %%P in (python.exe) do set "BUILD_PYTHON=%%~$PATH:P"
if not defined BUILD_PYTHON (
  echo Error: python.exe was not found on PATH. Install Python 3.10+ and retry.
  goto :failed
)
"%BUILD_PYTHON%" source\patch\build_v2_release.py %* || goto :failed
rem Use the Python parser for the compile decision (--help / --verify-only exit 42) and receipt reset.
"%BUILD_PYTHON%" -c "import sys; sys.path.insert(0,'source/patch'); from build_v2_release import prepare_compile; sys.exit(prepare_compile())" %*
if "%errorlevel%"=="42" goto :done
if not "%errorlevel%"=="0" goto :failed
:setup_msvc
if /i "%VSCMD_ARG_TGT_ARCH%"=="x86" goto :compiler
set "VCVARS="
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto :vcvars_fallback
for /f "usebackq delims=" %%I in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do (
  if exist "%%I\VC\Auxiliary\Build\vcvars32.bat" set "VCVARS=%%I\VC\Auxiliary\Build\vcvars32.bat"
)
:vcvars_fallback
if not defined VCVARS if exist "D:\VS\18\Community\VC\Auxiliary\Build\vcvars32.bat" set "VCVARS=D:\VS\18\Community\VC\Auxiliary\Build\vcvars32.bat"
if not defined VCVARS goto :compiler
set "PATH=%SystemRoot%\System32;%SystemRoot%;%SystemRoot%\System32\Wbem;%ProgramFiles(x86)%\Microsoft Visual Studio\Installer"
call "%VCVARS%" || goto :failed
:compiler
where cl.exe >nul 2>nul || (
  echo Run this script from the x86 MSVC developer prompt.
  goto :failed
)
if /i not "%VSCMD_ARG_TGT_ARCH%"=="x86" (
  echo The MBAACC proxy requires an x86 MSVC toolchain.
  goto :failed
)
if not exist bin mkdir bin
if not exist .build mkdir .build
cl.exe /nologo /LD /O2 /MT /std:c++17 /utf-8 /EHsc /W4 /wd4191 /I.build /Fo.build\hook.obj source\runtime\hook.cpp /link /DELAYLOAD:mfplat.dll /DELAYLOAD:mfreadwrite.dll /MACHINE:X86 /DEF:source\runtime\dinput8.def /OUT:bin\dinput8.dll /IMPLIB:.build\dinput8.lib || goto :failed
if defined DLL_ONLY goto :done
"%BUILD_PYTHON%" -c "import sys; sys.path.insert(0,'source/patch'); from build_v2_release import parse_args, record_link, ROOT; record_link(parse_args().output,ROOT/'bin/dinput8.dll')" %* || goto :failed
:done
popd
exit /b 0

:failed
popd
exit /b 1
