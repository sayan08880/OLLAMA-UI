@echo off
setlocal EnableExtensions
cd /d "%~dp0"

title OLLAMA Desktop - Uninstall
echo.
echo  ========================================
echo   OLLAMA Desktop - Uninstall
echo  ========================================
echo.

set "APP=%LOCALAPPDATA%\ollama-desktop"
set "CONFIG=%LOCALAPPDATA%\ollama-desktop"
set "DESKTOP=%USERPROFILE%\Desktop"
set "STARTMENU=%APPDATA%\Microsoft\Windows\Start Menu\Programs"

:: close app
taskkill /F /IM OLLAMA.exe >nul 2>&1
taskkill /F /IM ollama-desktop.exe >nul 2>&1
taskkill /F /IM ollama-engine.exe >nul 2>&1

:: remove shortcuts
if exist "%DESKTOP%\OLLAMA.lnk" del /F /Q "%DESKTOP%\OLLAMA.lnk"
if exist "%STARTMENU%\OLLAMA.lnk" del /F /Q "%STARTMENU%\OLLAMA.lnk"

:: ask about settings
set "PURGE=N"
if exist "%CONFIG%\.env" (
    set /p PURGE="Also delete settings, Gmail sign-in and .env? [y/N] "
)

:: remove app files (but keep config if not purge - config is inside APP folder on Windows)
:: On this layout APP and CONFIG share the same base; we remove code folders always,
:: and only wipe .env / credentials when purge.
echo Removing application files...
if exist "%APP%\ollama_desktop" rmdir /S /Q "%APP%\ollama_desktop"
if exist "%APP%\hulk" rmdir /S /Q "%APP%\hulk"
if exist "%APP%\bin" rmdir /S /Q "%APP%\bin"
if exist "%APP%\.venv" rmdir /S /Q "%APP%\.venv"
if exist "%APP%\dist" rmdir /S /Q "%APP%\dist"
if exist "%APP%\build" rmdir /S /Q "%APP%\build"
if exist "%APP%\assets" rmdir /S /Q "%APP%\assets"
if exist "%APP%\requirements.txt" del /F /Q "%APP%\requirements.txt"
if exist "%APP%\.env.example" del /F /Q "%APP%\.env.example"
if exist "%APP%\build_exe.spec" del /F /Q "%APP%\build_exe.spec"
if exist "%APP%\uninstall.bat" del /F /Q "%APP%\uninstall.bat" 2>nul

if /I "%PURGE%"=="Y" (
    if exist "%CONFIG%\credentials.json" del /F /Q "%CONFIG%\credentials.json"
    if exist "%CONFIG%\token.json" del /F /Q "%CONFIG%\token.json"
    if exist "%CONFIG%\.env" del /F /Q "%CONFIG%\.env"
    if exist "%CONFIG%\app.log" del /F /Q "%CONFIG%\app.log"
    if exist "%CONFIG%\window.ini" del /F /Q "%CONFIG%\window.ini"
    echo Settings removed.
) else (
    echo Settings kept in %CONFIG%
)

:: try remove empty app dir
rd "%APP%" 2>nul

echo.
echo OLLAMA desktop app removed.
echo Ollama itself and your models were not touched.
echo.
pause
endlocal
