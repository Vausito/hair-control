@echo off
rem Builds tie_up_hair.asi. Needs Visual Studio 2022 (C++ desktop tools, x64).
where cl >nul 2>nul || call "%ProgramFiles%\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d "%~dp0"
lib /nologo /def:ViceHook.def /machine:x64 /out:ViceHook.lib >nul || exit /b 1
cl /nologo /std:c++17 /W3 /O2 /EHa /LD /MT /utf-8 /D_CRT_SECURE_NO_WARNINGS tie_up_hair.cpp ViceHook.lib user32.lib /Fe:tie_up_hair.asi || exit /b 1
del tie_up_hair.obj tie_up_hair.exp tie_up_hair.lib ViceHook.exp ViceHook.lib 2>nul
