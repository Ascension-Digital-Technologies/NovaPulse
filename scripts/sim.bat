@echo off
setlocal
cd /d %~dp0\..
if not exist build\Release\novasim.exe call scripts\build.bat
if exist build\Release\novasim.exe (
  build\Release\novasim.exe --validators 4 --faults 1 --duration-ms 10000 --pulse-ms 40 --tx 100000
) else (
  build\novasim.exe --validators 4 --faults 1 --duration-ms 10000 --pulse-ms 40 --tx 100000
)
