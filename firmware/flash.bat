@echo off
setlocal EnableExtensions EnableDelayedExpansion

rem Skrip bantu compile dan upload firmware Sentra di Windows.
rem Toolchain ESP32 gagal bila direktori data Arduino mengandung spasi
rem (mis. nama profil "Aang Solihin"). Direktori data dan library dipetakan
rem sementara ke drive X:/Y: yang bebas spasi, lalu dilepas setelah selesai.

set "ROOT=%~dp0"
set "ARDUINO_CLI=C:\Program Files\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe"
if not exist "%ARDUINO_CLI%" set "ARDUINO_CLI=arduino-cli"

if "%~1"=="" goto usage
if /i "%~1"=="edit" goto edit

if /i "%~1"=="s3" (
  set "SKETCH=%ROOT%esp32-s3"
  set "FQBN=esp32:esp32:esp32s3"
) else if /i "%~1"=="devkit" (
  set "SKETCH=%ROOT%esp32-devkitv1"
  set "FQBN=esp32:esp32:esp32"
) else (
  goto usage
)

set "PORT=%~2"

if not exist "%SKETCH%\config.h" (
  echo [ERROR] %SKETCH%\config.h belum ada.
  echo Salin dari config.h.example lalu isi WiFi dan kredensial.
  exit /b 1
)

if not exist "%LOCALAPPDATA%\Arduino15\packages\esp32" (
  echo [ERROR] ESP32 core belum terpasang di Arduino IDE.
  echo Pasang lewat Boards Manager terlebih dahulu.
  exit /b 1
)

set "MAPPED_X="
set "MAPPED_Y="
if not exist X:\ (
  subst X: "%LOCALAPPDATA%\Arduino15"
  if errorlevel 1 goto fail
  set "MAPPED_X=1"
)
if not exist Y:\ (
  subst Y: "%USERPROFILE%\Documents\Arduino"
  if errorlevel 1 goto cleanup
  set "MAPPED_Y=1"
)

set "ARDUINO_DIRECTORIES_DATA=X:\"
set "ARDUINO_DIRECTORIES_USER=Y:\"
set "ARDUINO_DIRECTORIES_DOWNLOADS=X:\staging"

echo [1/2] Compile %FQBN% ...
"%ARDUINO_CLI%" compile --fqbn %FQBN% "%SKETCH%"
if errorlevel 1 goto cleanup

if not "%PORT%"=="" (
  echo [2/2] Upload ke %PORT% ...
  "%ARDUINO_CLI%" upload -p %PORT% --fqbn %FQBN% "%SKETCH%"
  if errorlevel 1 goto cleanup
)

echo Selesai.
set "RC=0"
goto cleanup

:fail
set "RC=1"
goto cleanup

:cleanup
if errorlevel 1 set "RC=1"
if defined MAPPED_Y subst Y: /D >nul 2>&1
if defined MAPPED_X subst X: /D >nul 2>&1
exit /b %RC%

:edit
if /i "%~2"=="s3" set "CFG=%ROOT%esp32-s3\config.h"
if /i "%~2"=="devkit" set "CFG=%ROOT%esp32-devkitv1\config.h"
if not defined CFG goto usage
if not exist "%CFG%" (
  echo [ERROR] %CFG% belum ada. Salin dari config.h.example dulu.
  exit /b 1
)
start "" notepad "%CFG%"
exit /b 0

:usage
echo Pemakaian:
echo   flash.bat s3 [COMx]        compile ESP32-S3 (upload bila COMx diisi)
echo   flash.bat devkit [COMx]    compile ESP32-DevKit V1
echo   flash.bat edit s3          buka config.h S3 di Notepad
echo   flash.bat edit devkit      buka config.h DevKit V1 di Notepad
echo Contoh: flash.bat s3 COM6
exit /b 1
