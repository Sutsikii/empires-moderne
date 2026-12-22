@echo off
title Empires entre potes
if not exist "%~dp0fichiers\installer.ps1" (
  echo.
  echo   Extrais d'abord tout le zip : clic droit dessus, puis "Extraire tout".
  echo.
  pause
  exit /b 1
)
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0fichiers\installer.ps1" -Desinstaller
pause
