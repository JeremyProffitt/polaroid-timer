@echo off
REM Particle Argon Flash Script
REM Compiles and flashes firmware to Particle Argon device
REM Device name matches repository name: polaroid-timer

echo ========================================
echo Particle Argon Firmware Flash Tool
echo ========================================
echo.

REM Set the device name (same as repository name)
set DEVICE_NAME=polaroid-timer

REM Get the directory where this batch file is located
set SCRIPT_DIR=%~dp0
set SRC_DIR=%SCRIPT_DIR%src

echo Device Name: %DEVICE_NAME%
echo Source Directory: %SRC_DIR%
echo.

REM Check if Particle CLI is installed
echo [1/4] Checking Particle CLI installation...
particle --version >nul 2>&1
if errorlevel 1 (
    echo ERROR: Particle CLI not found!
    echo Please install it with: npm install -g particle-cli
    echo.
    pause
    exit /b 1
)
echo Particle CLI found!
echo.

REM Check if logged in
echo [2/4] Checking Particle Cloud login status...
particle whoami >nul 2>&1
if errorlevel 1 (
    echo ERROR: Not logged in to Particle Cloud!
    echo Please run: particle login
    echo.
    pause
    exit /b 1
)
echo Logged in successfully!
echo.

REM Compile and flash firmware
echo [3/4] Compiling and flashing firmware to %DEVICE_NAME%...
echo This may take a minute...
echo.
particle flash %DEVICE_NAME% %SRC_DIR%
if errorlevel 1 (
    echo.
    echo ERROR: Flash failed!
    echo Please check:
    echo   - Device is online and connected to WiFi
    echo   - Device name is correct: %DEVICE_NAME%
    echo   - Code compiles without errors
    echo.
    echo You can check device status with: particle list
    echo.
    pause
    exit /b 1
)

echo.
echo [4/4] Flash completed successfully!
echo.
echo ========================================
echo Your Particle Argon is now running the
echo updated firmware!
echo ========================================
echo.

REM Optional: Monitor serial output
echo Would you like to monitor the serial output? (Y/N)
set /p MONITOR="Press Y to monitor, or N to exit: "
if /i "%MONITOR%"=="Y" (
    echo.
    echo Starting serial monitor...
    echo Press Ctrl+C to exit monitoring
    echo.
    particle serial monitor
)

echo.
echo Done!
pause
