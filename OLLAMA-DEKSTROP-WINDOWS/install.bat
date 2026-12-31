@echo off
setlocal EnableExtensions EnableDelayedExpansion
cd /d "%~dp0"

title OLLAMA Desktop - Install
echo.
echo  ========================================
echo   OLLAMA Desktop for Windows - Installer
echo  ========================================
echo.

:: ---- paths ----
set "SRC=%~dp0"
if "%SRC:~-1%"=="\" set "SRC=%SRC:~0,-1%"
set "APP=%LOCALAPPDATA%\ollama-desktop"
set "CONFIG=%LOCALAPPDATA%\ollama-desktop"
set "BIN=%LOCALAPPDATA%\ollama-desktop\bin"
set "STARTMENU=%APPDATA%\Microsoft\Windows\Start Menu\Programs"
set "DESKTOP=%USERPROFILE%\Desktop"

:: ---- prerequisites ----
where python >nul 2>&1
if errorlevel 1 (
    echo [x] Python is not on PATH.
    echo     Install Python 3.11+ from https://www.python.org/downloads/
    echo     and tick "Add python.exe to PATH".
    pause
    exit /b 1
)

where cargo >nul 2>&1
if errorlevel 1 (
    echo [!] Rust / cargo not found.
    echo     Install from https://rustup.rs  then re-run install.bat
    echo     ^(needed only to build the chat engine once^)
    pause
    exit /b 1
)

:: ---- close running instance ----
taskkill /F /IM ollama-desktop.exe >nul 2>&1
taskkill /F /FI "WINDOWTITLE eq OLLAMA*" >nul 2>&1

:: ---- build Rust engine ----
echo.
echo [1/5] Building Rust engine (first time can take a few minutes)...
if not exist "%SRC%\engine\Cargo.toml" (
    echo [x] engine\Cargo.toml missing
    pause
    exit /b 1
)
cargo build --release --locked --manifest-path "%SRC%\engine\Cargo.toml" --target-dir "%SRC%\engine\target"
if errorlevel 1 (
    echo [x] cargo build failed
    pause
    exit /b 1
)

:: ---- copy app files ----
echo.
echo [2/5] Installing files to %APP% ...
if not exist "%APP%" mkdir "%APP%"
if not exist "%BIN%" mkdir "%BIN%"
if not exist "%APP%\assets" mkdir "%APP%\assets"

:: remove old python packages so updates are clean
if exist "%APP%\ollama_desktop" rmdir /S /Q "%APP%\ollama_desktop"
if exist "%APP%\hulk" rmdir /S /Q "%APP%\hulk"

xcopy /E /I /Y /Q "%SRC%\ollama_desktop" "%APP%\ollama_desktop" >nul
xcopy /E /I /Y /Q "%SRC%\hulk" "%APP%\hulk" >nul
copy /Y "%SRC%\assets\*" "%APP%\assets\" >nul
copy /Y "%SRC%\requirements.txt" "%APP%\" >nul
if exist "%SRC%\.env.example" copy /Y "%SRC%\.env.example" "%APP%\" >nul
copy /Y "%SRC%\uninstall.bat" "%APP%\" >nul

:: engine binary (Windows name)
if exist "%SRC%\engine\target\release\ollama-engine.exe" (
    copy /Y "%SRC%\engine\target\release\ollama-engine.exe" "%BIN%\ollama-engine.exe" >nul
) else if exist "%SRC%\engine\target\release\ollama-engine" (
    copy /Y "%SRC%\engine\target\release\ollama-engine" "%BIN%\ollama-engine.exe" >nul
) else (
    echo [x] Built engine binary not found
    pause
    exit /b 1
)

:: ---- Python venv ----
echo.
echo [3/5] Python packages (Qt ~100 MB)...
if not exist "%APP%\.venv\Scripts\python.exe" (
    python -m venv "%APP%\.venv"
)
"%APP%\.venv\Scripts\python.exe" -m pip install -q --disable-pip-version-check -r "%APP%\requirements.txt"
if errorlevel 1 (
    echo [x] pip install failed
    pause
    exit /b 1
)

:: optional: pyinstaller for standalone EXE later
"%APP%\.venv\Scripts\python.exe" -m pip install -q --disable-pip-version-check pyinstaller >nul 2>&1

:: ---- config ----
echo.
echo [4/5] Config folder...
if not exist "%CONFIG%" mkdir "%CONFIG%"
if not exist "%CONFIG%\.env" (
    if exist "%APP%\.env.example" (
        copy /Y "%APP%\.env.example" "%CONFIG%\.env" >nul
    ) else (
        echo OLLAMA_HOST=http://127.0.0.1:11434> "%CONFIG%\.env"
        echo OLLAMA_MODEL=qwen2.5:1.5b>> "%CONFIG%\.env"
    )
)

:: ---- launcher + shortcuts + desktop icon ----
echo.
echo [5/5] Launcher, Start Menu and Desktop icon...

:: launcher .bat (always works)
(
echo @echo off
echo set "APP=%APP%"
echo set "CONFIG=%CONFIG%"
echo cd /d "%%APP%%"
echo if /I "%%~1"=="--cli" (
echo   "%%APP%%\.venv\Scripts\python.exe" -m hulk.cli %%*
echo   exit /b
echo ^)
echo if not exist "%%CONFIG%%" mkdir "%%CONFIG%%"
echo "%%APP%%\.venv\Scripts\python.exe" -m ollama_desktop
) > "%BIN%\ollama-desktop.bat"

:: also a small .vbs silent launcher (no console flash when started from icon)
(
echo Set sh = CreateObject^("WScript.Shell"^)
echo sh.CurrentDirectory = "%APP%"
echo sh.Run """%APP%\.venv\Scripts\pythonw.exe"" -m ollama_desktop", 0, False
) > "%BIN%\ollama-desktop.vbs"

:: build frozen EXE with PyInstaller (optional but requested)
echo.
echo Building standalone EXE (PyInstaller)...
set "SPEC=%APP%\build_exe.spec"
(
echo # -*- mode: python ; coding: utf-8 -*-
echo block_cipher = None
echo a = Analysis(
echo     ['%APP:\=\\%\\ollama_desktop\\__main__.py'],
echo     pathex=['%APP:\=\\%'],
echo     binaries=[('%BIN:\=\\%\\ollama-engine.exe', 'bin')],
echo     datas=[
echo         ('%APP:\=\\%\\assets', 'assets'),
echo         ('%APP:\=\\%\\hulk', 'hulk'),
echo         ('%APP:\=\\%\\ollama_desktop', 'ollama_desktop'),
echo     ],
echo     hiddenimports=['PySide6.QtSvg', 'google.auth', 'google_auth_oauthlib', 'googleapiclient'],
echo     hookspath=[],
echo     hooksconfig={},
echo     runtime_hooks=[],
echo     excludes=[],
echo     win_no_prefer_redirects=False,
echo     win_private_assemblies=False,
echo     cipher=block_cipher,
echo     noarchive=False,
echo ^)
echo pyz = PYZ^(a.pure, a.zipped_data, cipher=block_cipher^)
echo exe = EXE^(
echo     pyz, a.scripts, [],
echo     exclude_binaries=True,
echo     name='OLLAMA',
echo     debug=False,
echo     bootloader_ignore_signals=False,
echo     strip=False,
echo     upx=True,
echo     console=False,
echo     disable_windowed_traceback=False,
echo     argv_emulation=False,
echo     target_arch=None,
echo     codesign_identity=None,
echo     entitlements_file=None,
echo     icon='%APP:\=\\%\\assets\\ollama-desktop.ico',
echo ^)
echo coll = COLLECT^(
echo     exe, a.binaries, a.zipfiles, a.datas,
echo     strip=False, upx=True, upx_exclude=[], name='OLLAMA',
echo ^)
) > "%SPEC%"

"%APP%\.venv\Scripts\pyinstaller.exe" --noconfirm --clean --distpath "%APP%\dist" --workpath "%APP%\build" "%SPEC%" >nul 2>&1
if exist "%APP%\dist\OLLAMA\OLLAMA.exe" (
    echo   EXE ready: %APP%\dist\OLLAMA\OLLAMA.exe
    set "EXE_TARGET=%APP%\dist\OLLAMA\OLLAMA.exe"
    set "EXE_WORKDIR=%APP%\dist\OLLAMA"
) else (
    echo   [!] PyInstaller skipped or failed - using Python launcher instead.
    set "EXE_TARGET=%BIN%\ollama-desktop.vbs"
    set "EXE_WORKDIR=%APP%"
)

:: Create desktop + Start Menu shortcuts via PowerShell
powershell -NoProfile -ExecutionPolicy Bypass -Command ^
  "$ws = New-Object -ComObject WScript.Shell; ^
   $ico = '%APP%\assets\ollama-desktop.ico'; ^
   $target = '%EXE_TARGET%'; ^
   $work = '%EXE_WORKDIR%'; ^
   $desk = [Environment]::GetFolderPath('Desktop'); ^
   $s = $ws.CreateShortcut(\"$desk\OLLAMA.lnk\"); ^
   $s.TargetPath = $target; $s.WorkingDirectory = $work; ^
   if (Test-Path $ico) { $s.IconLocation = $ico }; ^
   $s.Description = 'OLLAMA Desktop - Local AI chat'; $s.Save(); ^
   $sm = [Environment]::GetFolderPath('Programs'); ^
   $s2 = $ws.CreateShortcut(\"$sm\OLLAMA.lnk\"); ^
   $s2.TargetPath = $target; $s2.WorkingDirectory = $work; ^
   if (Test-Path $ico) { $s2.IconLocation = $ico }; ^
   $s2.Description = 'OLLAMA Desktop - Local AI chat'; $s2.Save(); ^
   Write-Host 'Shortcuts created.'"

:: PATH helper note
echo.
echo ========================================
echo  Install finished.
echo.
echo  Open from Desktop icon or Start Menu: OLLAMA
echo  Or run:  "%BIN%\ollama-desktop.bat"
if exist "%APP%\dist\OLLAMA\OLLAMA.exe" (
  echo  Standalone EXE: "%APP%\dist\OLLAMA\OLLAMA.exe"
)
echo.
echo  Config / Gmail / .env live in:
echo    %CONFIG%
echo.
echo  Ollama itself is separate - install from https://ollama.com if needed.
echo  Uninstall with:  uninstall.bat
echo ========================================
pause
endlocal
