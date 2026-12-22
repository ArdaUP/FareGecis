@echo off
rem Kullanim: derle.cmd [test ^| olcum ^| program ^| hepsi]
setlocal
cd /d "%~dp0"
set "HEDEF=%~1"
if "%HEDEF%"=="" set "HEDEF=hepsi"

set "PATH=%PATH%;%ProgramFiles(x86)%\Microsoft Visual Studio\Installer"
if not defined VCToolsInstallDir (
  for /f "usebackq delims=" %%i in (`vswhere.exe -latest -prerelease -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%i"
)
if not defined VCToolsInstallDir (
  if not defined VS echo C++ derleyicisi bulunamadi.& exit /b 1
  call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
)
if not exist obj mkdir obj
if not exist bin mkdir bin
set "ORTAK=/nologo /utf-8 /std:c++17 /O2 /W4 /WX /MT /EHs-c- /DUNICODE /D_UNICODE /Foobj\ /Fdobj\"

if "%HEDEF%"=="program" goto program
if "%HEDEF%"=="olcum" goto olcum

cl %ORTAK% tests\test_esleme.cpp /Fe:bin\test_esleme.exe || exit /b 1
bin\test_esleme.exe || exit /b 1
if "%HEDEF%"=="test" exit /b 0

:olcum
cl %ORTAK% tools\olcum.cpp /Fe:bin\olcum.exe || exit /b 1
if "%HEDEF%"=="olcum" exit /b 0

:program
rc /nologo /fo obj\FareGecis.res src\FareGecis.rc || exit /b 1
cl %ORTAK% src\main.cpp obj\FareGecis.res /Fe:bin\FareGecis.exe /link /SUBSYSTEM:WINDOWS /MANIFEST:NO || exit /b 1
cl %ORTAK% tests\test_otomatik.cpp /Fe:bin\test_otomatik.exe || exit /b 1
echo Tamam: bin\FareGecis.exe
