# CPU Scheduler — Phantom Black Web UI

## Windows setup

The web interface uses the existing C++ scheduling engine through `server.py`. A C++ compiler is required.

1. Install MSYS2 from https://www.msys2.org/ .
2. Open the **MSYS2 UCRT64** terminal and run:
   ```bash
   pacman -S --needed mingw-w64-ucrt-x86_64-gcc
   ```
3. Add `C:\msys64\ucrt64\bin` to your Windows PATH. Close and reopen Command Prompt / PowerShell.
4. From this project folder, double-click `build_windows.bat` (or run it in the terminal). It builds `cpu_scheduler.exe`.
5. Start the web app:
   ```powershell
   python server.py
   ```
6. Open http://127.0.0.1:8000 .

`server.py` can also automatically compile the C++ engine when it finds `g++` or `clang++` on PATH. The batch file is provided to build it explicitly and show any compiler errors.

## Algorithms and architecture

The existing Priority Preemptive and Priority Round Robin C++ implementations remain the scheduling engine. The HTML/CSS/JavaScript files in `web/` are only the presentation layer and call the existing `POST /api/schedule` endpoint.

## Run

```powershell
python server.py                 # http://127.0.0.1:8000
python server.py --port 5000
```
