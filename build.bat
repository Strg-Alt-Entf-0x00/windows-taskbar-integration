@echo off
REM Windows Taskbar Integration - Build Script
REM Builds static library for Windows

echo ========================================
echo Windows Taskbar Integration Build
echo ========================================

REM Clean previous build and create directories
if exist build (
    echo Cleaning previous build...
    rmdir /s /q build
)

REM Create build and logs directories
mkdir build
if not exist .logs mkdir .logs

REM Timestamp for log file
for /f %%i in ('powershell -NoProfile -Command "Get-Date -Format yyyy-MM-dd_HH-mm-ss"') do set TS=%%i
set LOG=.logs\%TS%_build.log

cd build

REM Configure with CMake
echo.
echo [1/3] Configuring CMake...
echo [LOG] ..\%LOG%
cmake .. -G "Visual Studio 17 2022" -A x64 -DBUILD_TESTING=ON -DBUILD_EXAMPLES=ON > "..\%LOG%" 2>&1
if errorlevel 1 (
    echo [ERROR] CMake configuration failed. Check %LOG%
    cd ..
    exit /b 1
)
echo [OK] CMake configured

REM Build Release
echo.
echo [2/3] Building Release...
cmake --build . --config Release >> "..\%LOG%" 2>&1
if errorlevel 1 (
    echo [ERROR] Build failed. Check %LOG%
    cd ..
    exit /b 1
)
echo [OK] Build successful

REM Run tests
echo.
echo [3/3] Running tests...
cd tests\Release
if exist unit_tests.exe (
    unit_tests.exe
    if errorlevel 1 (
        echo [WARNING] Some tests failed
    ) else (
        echo [OK] All tests passed
    )
) else (
    echo [WARNING] Test executable not found
)

cd ..\..\..\

echo.
echo ========================================
echo BUILD COMPLETE
echo ========================================
echo Library: build\Release\windows-taskbar-integration.lib
echo Tests: build\tests\Release\unit_tests.exe
echo Examples: build\examples\Release\*.exe
echo Build Log: %LOG%
echo ========================================
