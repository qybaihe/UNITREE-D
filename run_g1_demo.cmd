@echo off
setlocal EnableDelayedExpansion
chcp 65001 >nul

set "DEMO=%~1"
set "DURATION=%~2"

if not defined DEMO (
  echo.
  echo Unitree G1 29-DoF MuJoCo demos
  echo   1. Walk
  echo   2. High-speed walk
  echo   3. Stairs
  echo   4. Official dance
  echo   5. Full showcase
  echo   6. Installation check
  echo.
  set /p "CHOICE=Choose 1-6: "
  if "!CHOICE!"=="1" set "DEMO=walk"
  if "!CHOICE!"=="2" set "DEMO=fast"
  if "!CHOICE!"=="3" set "DEMO=stairs"
  if "!CHOICE!"=="4" set "DEMO=dance"
  if "!CHOICE!"=="5" set "DEMO=showcase"
  if "!CHOICE!"=="6" set "DEMO=check"
)

if not defined DEMO (
  echo Invalid selection.
  pause
  exit /b 2
)

if defined DURATION (
  powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0run_g1_demo.ps1" -Demo "%DEMO%" -Duration "%DURATION%"
) else (
  powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0run_g1_demo.ps1" -Demo "%DEMO%"
)

set "RESULT=%ERRORLEVEL%"
if "%~1"=="" pause
exit /b %RESULT%
