@echo off
rem NVRAM Test Build Script for Windows
rem Builds and runs NVRAM driver tests

setlocal

rem Configuration
set PROJECT_ROOT=%~1
if "%PROJECT_ROOT%"=="" set PROJECT_ROOT=y:\falcon2_ref_sdk
set BUILD_DIR=%~2
if "%BUILD_DIR%"=="" set BUILD_DIR=build\nvram_test
set TEST_APP=%~3
if "%TEST_APP%"=="" set TEST_APP=test_nvram_acts

echo Building NVRAM driver tests...
echo Project root: %PROJECT_ROOT%
echo Build directory: %BUILD_DIR%

rem Create build directory
if not exist "%BUILD_DIR%" mkdir "%BUILD_DIR%"
cd /d "%BUILD_DIR%"

rem Configure with test options
cmake -GNinja "%PROJECT_ROOT%" ^
    -DBOARD=qemu_cortex_m3 ^
    -DCONF_FILE="%PROJECT_ROOT%\hal\actions\drivers\nvram\test_nvram_acts.conf" ^
    -DOVERLAY_CONFIG="%PROJECT_ROOT%\hal\actions\drivers\nvram\test_nvram_acts.conf"

if %errorlevel% neq 0 (
    echo CMake configuration failed!
    exit /b %errorlevel%
)

rem Build the tests
echo Building test application...
ninja %TEST_APP%

if %errorlevel% neq 0 (
    echo Build failed!
    exit /b %errorlevel%
)

rem Check if QEMU is available
where qemu-system-arm >nul 2>&1
if %errorlevel% equ 0 (
    echo Running NVRAM tests on QEMU...
    ninja run
) else (
    echo QEMU not found. Tests built but not executed.
    echo To run tests manually:
    echo   qemu-system-arm -machine cortex-m3 -kernel zephyr\zephyr.elf -nographic
)

echo Test build completed successfully!
endlocal