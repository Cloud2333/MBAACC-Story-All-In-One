@echo off
setlocal
pushd "%~dp0.."
where cl.exe >nul 2>nul || (
    echo Run from the x86 MSVC developer prompt.
    popd
    exit /b 1
)
if not exist ".build\vn_ingame" mkdir ".build\vn_ingame"
cl.exe /nologo /LD /O2 /MT /std:c++17 /EHsc /utf-8 /W4 /wd4191 /I.build /Fo.build\vn_ingame\hook.obj source\runtime\hook.cpp /link /DELAYLOAD:mfplat.dll /DELAYLOAD:mfreadwrite.dll /MACHINE:X86 /DEF:source\runtime\dinput8.def /OUT:.build\vn_ingame\dinput8.dll /IMPLIB:.build\vn_ingame\dinput8.lib
set "VN_BUILD_RESULT=%errorlevel%"
popd
exit /b %VN_BUILD_RESULT%
