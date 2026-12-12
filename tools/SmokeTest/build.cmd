@echo off
setlocal
rem Builds the smoke-test host, fake ScriptHookRDR2.dll and fake xinput1_4.dll into tools\SmokeTest\run\ and copies the mod there.
rem Usage: build.cmd [Debug or Release]. Default Debug, so ImGui asserts are on. Build EasyAimAssist first.
set CONFIG=%~1
if "%CONFIG%"=="" set CONFIG=Debug

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "VSDIR="
if exist "%VSWHERE%" for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -prerelease -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSDIR=%%i"
if not defined VSDIR set "VSDIR=C:\Program Files\Microsoft Visual Studio\18\Community"
call "%VSDIR%\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
where cl >nul 2>&1 || (echo Could not find the MSVC compiler. Install Visual Studio with C++ tools. & exit /b 1)

set "HERE=%~dp0"
set "ROOT=%HERE%..\.."
set "MH=%ROOT%\include\minhook-src"
cd /d "%HERE%"
if not exist run mkdir run
if not exist obj mkdir obj

cl /nologo /std:c++20 /EHsc /O2 /MT /LD src\FakeScriptHook.cpp /Foobj\ /Ferun\ScriptHookRDR2.dll user32.lib /link /NOIMPLIB /NOEXP || exit /b 1
cl /nologo /std:c++20 /EHsc /O2 /MT /LD src\FakeXInput.cpp /Foobj\ /Ferun\xinput1_4.dll /link /NOIMPLIB /NOEXP || exit /b 1
cl /nologo /std:c++20 /EHsc /O2 /MT src\Host.cpp "%MH%\src\buffer.c" "%MH%\src\hook.c" "%MH%\src\trampoline.c" "%MH%\src\hde\hde64.c" /I "%MH%\include" /Foobj\ /Ferun\SmokeHost.exe d3d12.lib dxgi.lib user32.lib gdi32.lib || exit /b 1

if not exist "%ROOT%\bin\%CONFIG%\EasyAimAssist.asi" (echo Build EasyAimAssist %CONFIG% first: bin\%CONFIG%\EasyAimAssist.asi is missing. & exit /b 1)
copy /y "%ROOT%\bin\%CONFIG%\EasyAimAssist.asi" run\ >nul
if exist "%ROOT%\bin\%CONFIG%\EasyAimAssist.pdb" copy /y "%ROOT%\bin\%CONFIG%\EasyAimAssist.pdb" run\ >nul
echo Smoke test built (%CONFIG%).
