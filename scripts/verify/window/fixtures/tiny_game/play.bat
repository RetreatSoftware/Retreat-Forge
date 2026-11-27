@echo off
rem Like the template's: a PowerShell script that builds and starts a server and two windows.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0scripts\play.ps1" %*
if errorlevel 1 pause
