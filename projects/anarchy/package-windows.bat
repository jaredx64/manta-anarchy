@echo off
setlocal

REM Output Directories
set "BASE_DIR=%~dp0packages"
set "OUTPUT_DIR=%BASE_DIR%\windows"
if not exist "%BASE_DIR%" mkdir "%BASE_DIR%"

if exist "%OUTPUT_DIR%" (
    echo Deleting existing output directory...
    rmdir /S /Q "%OUTPUT_DIR%"
)
mkdir "%OUTPUT_DIR%"
mkdir "%OUTPUT_DIR%\server"


REM Build Client
echo Building Client...

call %~dp0..\..\boot.bat -project=anarchy -package=1 -run=0 -toolchain=llvm -gfx=d3d11 -config=release
if errorlevel 1 (
    echo Client build failed
    exit /b 1
)

set CLIENT_PACKAGE=%~dp0packages\anarchy-release-x64-llvm-d3d11

echo Copying client package to output directory...
xcopy "%CLIENT_PACKAGE%\*" "%OUTPUT_DIR%" /E /I /Y
if errorlevel 1 (
    echo Failed to copy client package
    exit /b 1
)


REM Build Server
echo Building Server...

call %~dp0..\..\boot.bat -project=anarchy -package=1 -run=0 -toolchain=llvm -gfx=d3d11 -config=release-server-headless
if errorlevel 1 (
    echo Server build failed
    exit /b 1
)

set SERVER_EXE=%~dp0packages\anarchy-release-server-headless-x64-llvm-d3d11\anarchy.exe
set SERVER_BIN=%~dp0packages\anarchy-release-server-headless-x64-llvm-d3d11\anarchy.bin

echo Copying and renaming server executable...
copy "%SERVER_EXE%" "%OUTPUT_DIR%\server\server-headless.exe" /Y
if errorlevel 1 (
    echo Failed to copy server executable
    exit /b 1
)

echo Copying and renaming server binary...
copy "%SERVER_BIN%" "%OUTPUT_DIR%\server\server-headless.bin" /Y
if errorlevel 1 (
    echo Failed to copy server binary
    exit /b 1
)


echo.
echo Done!
endlocal