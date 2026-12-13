@echo off
setlocal
cd /d "%~dp0"
if not exist build mkdir build
if not exist out mkdir out
set "PATH=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer;%PATH%"
if not defined VSCMD_VER (
  "%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath >build\toolchain.txt || exit /b 1
  for /f "usebackq delims=" %%i in ("build\toolchain.txt") do call "%%i\VC\Auxiliary\Build\vcvars64.bat" >nul
)
if /i not "%VSCMD_ARG_TGT_ARCH%"=="x64" exit /b 2
set flags=/nologo /std:c++20 /utf-8 /EHsc /permissive- /W4 /WX /O2 /MT /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN /D_WIN32_WINNT=0x0A00
cl %flags% tests\controls.cpp /Fo:build\controls.obj /Fe:build\controls.exe || exit /b 1
build\controls.exe || exit /b 1
cl %flags% tests\cancel.cpp /Fo:build\cancel.obj /Fe:build\cancel.exe /link user32.lib ole32.lib || exit /b 1
build\cancel.exe || exit /b 1
if /i "%1"=="test" exit /b 0
python tools\mpv.py || exit /b 1
python tools\encoder.py || exit /b 1
rc /nologo /fo build\icon.res src\icon.rc || exit /b 1
cl %flags% /Ibuild\mpv\include src\main.cpp /Fo:build\player.obj /Fe:out\Stillframe.exe build\icon.res /link /SUBSYSTEM:WINDOWS /MANIFEST:EMBED /DYNAMICBASE /NXCOMPAT /HIGHENTROPYVA user32.lib gdi32.lib shell32.lib ole32.lib uuid.lib d2d1.lib dwrite.lib dwmapi.lib || exit /b 1
copy /y build\mpv\libmpv-2.dll out\libmpv-2.dll >nul || exit /b 1
