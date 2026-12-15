@echo off
setlocal EnableExtensions DisableDelayedExpansion
cd /d "%~dp0" || exit /b 1
if not exist "Stillframe.exe" (
  echo Extract the entire ZIP into a writable folder before running Setup.
  exit /b 1
)
set "SYS=%SystemRoot%\System32"
set "PATH=%SYS%;%SYS%\WindowsPowerShell\v1.0;%SystemRoot%"
set "WORK=.sf-setup-%RANDOM%-%RANDOM%-%RANDOM%"
mkdir "%WORK%" || exit /b 1
echo Stillframe - download and verify playback and export libraries from GitHub.
set "M=mpv-dev-x86_64-20261210-git-afd386480c.7z"
set "F=ffmpeg-n8.1.4-18-g22b33bc196-win64-gpl-8.1"
set "MPV=0cdea144d82472c0fa7b74e6184d30cbea123d2bcad9f4f8dec9bded4fccb62a"
set "FF=ddb7817a88f13915de413ec160bd8705200e163c34bad229860b0d4a0ecf385b"
set "NOTICE=8ceb4b9ee5adedde47b31e975c1d90c73ad27b6b165a1dcd80c7c545eb65b903"
if exist libmpv-2.dll call :check libmpv-2.dll %MPV% || goto failed
if exist ffmpeg.exe call :check ffmpeg.exe %FF% || goto failed
if exist FFmpeg-LICENSE.txt call :check FFmpeg-LICENSE.txt %NOTICE% || goto failed
if exist libmpv-2.dll goto encoder
echo [1/2] libmpv for Windows x64
"%SYS%\curl.exe" -q -fSL --proto =https --proto-redir =https --max-time 600 --retry 2 -o "%WORK%\mpv.7z" "https://github.com/shinchiro/mpv-winbuild-cmake/releases/download/20261210/%M%" || goto failed
call :check "%WORK%\mpv.7z" 9f7cb0c52e4e1297aa5ab2e33fe59273b81646a8d93b9361042d8d4c875d3af5 || goto failed
"%SYS%\tar.exe" -xf "%WORK%\mpv.7z" -C "%WORK%" libmpv-2.dll || goto failed
call :check "%WORK%\libmpv-2.dll" %MPV% || goto failed
call :publish "%WORK%\libmpv-2.dll" libmpv-2.dll || goto failed
:encoder
if exist ffmpeg.exe if exist FFmpeg-LICENSE.txt goto ready
echo [2/2] FFmpeg for Windows x64
"%SYS%\curl.exe" -q -fSL --proto =https --proto-redir =https --max-time 600 --retry 2 -o "%WORK%\ffmpeg.zip" "https://github.com/FFmpeg-Builds/FFmpeg-Builds/releases/download/autobuild-2026-12-13-12-49/%F%.zip" || goto failed
call :check "%WORK%\ffmpeg.zip" ab2f95ab1fe100c4ae81d638488ac80a433265af9f68fefbe4113f64cdffe4dc || goto failed
"%SYS%\tar.exe" -xf "%WORK%\ffmpeg.zip" -C "%WORK%" "%F%/bin/ffmpeg.exe" "%F%/LICENSE.txt" || goto failed
call :check "%WORK%\%F%\bin\ffmpeg.exe" %FF% || goto failed
call :check "%WORK%\%F%\LICENSE.txt" %NOTICE% || goto failed
if not exist FFmpeg-LICENSE.txt call :publish "%WORK%\%F%\LICENSE.txt" FFmpeg-LICENSE.txt || goto failed
if not exist ffmpeg.exe call :publish "%WORK%\%F%\bin\ffmpeg.exe" ffmpeg.exe || goto failed
:ready
call :check libmpv-2.dll %MPV% || goto failed
call :check ffmpeg.exe %FF% || goto failed
call :check FFmpeg-LICENSE.txt %NOTICE% || goto failed
call :cleanup
echo Ready. Double-click Stillframe.exe to play a file.
exit /b 0
:check
set "CHECK_FILE=%~1"
set "CHECK_HASH=%~2"
"%SYS%\WindowsPowerShell\v1.0\powershell.exe" -NoProfile -NonInteractive -Command "$ErrorActionPreference='Stop'; if ((Get-FileHash -LiteralPath $env:CHECK_FILE -Algorithm SHA256).Hash -ne $env:CHECK_HASH) { throw ('Unexpected SHA-256: ' + $env:CHECK_FILE) }"
exit /b %errorlevel%
:publish
set "SF_FROM=%~1"
set "SF_TO=%~2"
"%SYS%\WindowsPowerShell\v1.0\powershell.exe" -NoProfile -NonInteractive -Command "$ErrorActionPreference='Stop'; [IO.File]::Move($env:SF_FROM, $env:SF_TO)"
exit /b %errorlevel%
:cleanup
for %%i in (mpv.7z ffmpeg.zip libmpv-2.dll %F%\bin\ffmpeg.exe %F%\LICENSE.txt) do if exist "%WORK%\%%i" del /q "%WORK%\%%i"
for %%d in ("%WORK%\%F%\bin" "%WORK%\%F%" "%WORK%") do if exist "%%~d" rmdir "%%~d"
exit /b 0
:failed
call :cleanup
echo Setup did not finish. Check your connection and free space, then retry in a fresh writable folder.
pause
exit /b 1
