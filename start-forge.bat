@echo off
rem Starts the Retreat Forge window from this source folder. Double-click it. Details: docs\window.md
cd /d "%~dp0"
where cargo >nul 2>nul
if errorlevel 1 (
    echo Rust is not installed: get it from https://rustup.rs and run this again.
    pause
    exit /b 1
)
where node >nul 2>nul
if errorlevel 1 (
    echo Node is not installed: get it from https://nodejs.org and run this again.
    pause
    exit /b 1
)
echo Starting Retreat Forge. The first start builds it, which takes a few minutes.
echo Keep this console open: closing it closes Forge and the games it started.
node scripts\window\start.mjs
if errorlevel 1 pause
