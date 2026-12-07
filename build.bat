@echo off
setlocal
call "D:\VS2026Community\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 (
    echo Failed to initialize MSVC x64 environment.
    exit /b 1
)

if not exist build mkdir build
"D:\cmake\bin\cmake.exe" -S . -B build -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release
if errorlevel 1 exit /b 1

"D:\cmake\bin\cmake.exe" --build build --config Release
if errorlevel 1 exit /b 1

echo Build succeeded: build\WinMonitor.exe
