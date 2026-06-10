@echo off
setlocal
cd /d %~dp0\..
cmake --build build --config Release --parallel
if errorlevel 1 exit /b 1
ctest --test-dir build --output-on-failure -C Release
if errorlevel 1 exit /b 1
