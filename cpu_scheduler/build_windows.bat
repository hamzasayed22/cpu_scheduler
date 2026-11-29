@echo off
setlocal
cd /d "%~dp0"

where g++ >nul 2>nul
if errorlevel 1 (
  echo [ERROR] g++ was not found.
  echo Install the MinGW-w64 UCRT64 toolchain with MSYS2, then add:
  echo C:\msys64\ucrt64\bin
  echo to your Windows PATH and reopen this terminal.
  echo.
  pause
  exit /b 1
)

echo Building CPU Scheduler C++ core...
g++ -std=c++17 -O2 main.cpp algorithm\PriorityPreemptive.cpp algorithm\PriorityRoundRobin.cpp -o cpu_scheduler.exe
if errorlevel 1 (
  echo.
  echo [ERROR] Build failed. Check the compiler messages above.
  pause
  exit /b 1
)

echo.
echo [SUCCESS] Created cpu_scheduler.exe
pause
