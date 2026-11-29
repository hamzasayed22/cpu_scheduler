#!/usr/bin/env python3
"""
CPU Scheduler - web server.

Bridge between the Web UI (HTML/CSS/JS) and the C++ core:

    Browser  --JSON-->  server.py  --stdin-->  cpu_scheduler --json
    Browser  <--JSON--  server.py  <--stdout-- cpu_scheduler

Only the Python standard library is used (nothing to pip install).

Run:
    python server.py                 # http://127.0.0.1:8000
    python server.py --port 5000

The Web UI files are served from the ./web folder (index.html, ...).

API
---
GET  /api/health
POST /api/schedule
     {
       "algorithm": "priority_preemptive" | "priority_rr",   (or 1 / 2)
       "quantum": 2,        (optional, only used by priority_rr, default 2)
       "processes": [ {"arrival": 0, "burst": 5, "priority": 2}, ... ]
     }
     -> {
          "algorithm": "...",
          "quantum":   2,      (only for priority_rr)
          "gantt":     [ {"processId": 1, "label": "P1", "start": 0, "end": 3}, ... ],
                         (processId -1 / label "IDLE" = CPU idle)
          "processes": [ {"id", "arrival", "burst", "priority",
                          "completion", "turnaround", "waiting"}, ... ],
          "averageWaitingTime": 4.2
        }
     Errors: {"error": "message"} with HTTP 400 (bad input) or 500.

Process ids are assigned automatically in order: P1, P2, ...
A lower priority number means a higher priority.
"""

import argparse
import json
import mimetypes
import os
import shutil
import subprocess
import sys
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import urlparse

ROOT = Path(__file__).resolve().parent
WEB_DIR = ROOT / "web"
EXE_NAME = "cpu_scheduler.exe" if os.name == "nt" else "cpu_scheduler"

# ---- input limits (protect the server; raise them if you need to) --------
MAX_PROCESSES = 1000
MAX_VALUE = 100_000          # arrival / burst / |priority|
MAX_TOTAL_BURST = 200_000    # keeps the Gantt chart a sensible size
DEFAULT_QUANTUM = 2
MAX_BODY_BYTES = 1_000_000
RUN_TIMEOUT_SECONDS = 10

ALGORITHMS = {
    "1": 1, "priority_preemptive": 1, "preemptive": 1, "priority": 1,
    "2": 2, "priority_rr": 2, "priority_round_robin": 2, "round_robin": 2,
    "rr": 2,
}


class InputError(ValueError):
    """The client sent something invalid (HTTP 400)."""


# --------------------------------------------------------------------------
# Locating / building the C++ executable
# --------------------------------------------------------------------------
def _sources():
    files = [ROOT / "main.cpp"]
    for folder in ("algorithm", "core"):
        files += sorted((ROOT / folder).glob("*.cpp"))
        files += sorted((ROOT / folder).glob("*.h"))
    return [f for f in files if f.exists()]


def _find_binary():
    env = os.environ.get("CPU_SCHEDULER_BIN")
    candidates = [Path(env)] if env else []
    candidates += [ROOT / EXE_NAME, ROOT / "build" / EXE_NAME]
    for c in candidates:
        if c.is_file():
            return c
    return None


def ensure_binary():
    """Return the path of an up-to-date executable, compiling it if needed."""
    if os.environ.get("CPU_SCHEDULER_BIN"):
        found = _find_binary()
        if found:
            return found
        raise RuntimeError("CPU_SCHEDULER_BIN points to a missing file.")

    found = _find_binary()
    newest_source = max((f.stat().st_mtime for f in _sources()), default=0)
    if found and found.stat().st_mtime >= newest_source:
        return found

    compiler = os.environ.get("CXX") or shutil.which("g++") or shutil.which("clang++")
    if compiler:
        output = ROOT / EXE_NAME
        cpp_files = [str(ROOT / "main.cpp")] + [
            str(f) for f in sorted((ROOT / "algorithm").glob("*.cpp"))
        ]
        command = [compiler, "-std=c++17", "-O2", *cpp_files, "-o", str(output)]
        print("Building C++ core:", " ".join(command))
        build = subprocess.run(command, capture_output=True, text=True)
        if build.returncode == 0:
            return output
        print(build.stderr, file=sys.stderr)
        if found:
            print("Build failed - using the existing executable.", file=sys.stderr)
            return found
        raise RuntimeError("Failed to compile the C++ core (see the errors above).")

    if found:
        return found
    raise RuntimeError(
        "cpu_scheduler executable not found and no C++ compiler is available. "
        "Build it with:\n  g++ -std=c++17 -O2 main.cpp algorithm/*.cpp -o " + EXE_NAME
    )


# --------------------------------------------------------------------------
# Validation + running the core
# --------------------------------------------------------------------------
def _to_int(value, name, where):
    if isinstance(value, bool):
        raise InputError(f"{where}: '{name}' must be an integer.")
    if isinstance(value, int):
        return value
    if isinstance(value, float) and value.is_integer():
        return int(value)
    if isinstance(value, str):
        try:
            return int(value.strip())
        except ValueError:
            pass
    raise InputError(f"{where}: '{name}' must be an integer.")


def _field(proc, names):
    for n in names:
        if n in proc:
            return proc[n]
    raise KeyError(names[0])


def parse_request(data):
    """Validate the request body.

    Returns (part, quantum, [(arrival, burst, priority)]).
    """
    if not isinstance(data, dict):
        raise InputError("Request body must be a JSON object.")

    key = str(data.get("algorithm", "")).strip().lower()
    if key not in ALGORITHMS:
        raise InputError("'algorithm' must be 'priority_preemptive' or 'priority_rr'.")
    part = ALGORITHMS[key]

    quantum = DEFAULT_QUANTUM
    if data.get("quantum") not in (None, ""):
        quantum = _to_int(data["quantum"], "quantum", "Request")
        if quantum < 1 or quantum > MAX_VALUE:
            raise InputError(f"'quantum' must be between 1 and {MAX_VALUE}.")

    processes = data.get("processes")
    if not isinstance(processes, list) or not processes:
        raise InputError("'processes' must be a non-empty list.")
    if len(processes) > MAX_PROCESSES:
        raise InputError(f"At most {MAX_PROCESSES} processes are allowed.")

    rows, total = [], 0
    for i, proc in enumerate(processes, start=1):
        where = f"P{i}"
        if not isinstance(proc, dict):
            raise InputError(f"{where}: must be an object.")
        try:
            arrival = _to_int(_field(proc, ("arrival", "arrivalTime")), "arrival", where)
            burst = _to_int(_field(proc, ("burst", "burstTime")), "burst", where)
            priority = _to_int(_field(proc, ("priority",)), "priority", where)
        except KeyError as missing:
            raise InputError(f"{where}: missing field {missing}.")

        if arrival < 0 or arrival > MAX_VALUE:
            raise InputError(f"{where}: arrival must be between 0 and {MAX_VALUE}.")
        if burst <= 0 or burst > MAX_VALUE:
            raise InputError(f"{where}: burst must be between 1 and {MAX_VALUE}.")
        if abs(priority) > MAX_VALUE:
            raise InputError(f"{where}: priority must be between -{MAX_VALUE} and {MAX_VALUE}.")

        total += burst
        rows.append((arrival, burst, priority))

    if total > MAX_TOTAL_BURST:
        raise InputError(f"Total burst time is too large (maximum {MAX_TOTAL_BURST}).")

    return part, quantum, rows


def run_scheduler(binary, part, quantum, rows):
    """Send the problem to the C++ core and return its JSON answer."""
    stdin_text = f"{part} {len(rows)} {quantum}\n" + "\n".join(
        f"{a} {b} {p}" for a, b, p in rows
    ) + "\n"

    try:
        proc = subprocess.run(
            [str(binary), "--json"],
            input=stdin_text,
            capture_output=True,
            text=True,
            timeout=RUN_TIMEOUT_SECONDS,
        )
    except subprocess.TimeoutExpired:
        raise RuntimeError("The scheduler took too long to answer.")

    try:
        answer = json.loads(proc.stdout)
    except json.JSONDecodeError:
        raise RuntimeError(
            "The scheduler returned an invalid answer." + (f" {proc.stderr.strip()}" if proc.stderr else "")
        )

    if proc.returncode != 0 or "error" in answer:
        # The core rejected the input (e.g. a rule the server did not check).
        raise InputError(answer.get("error", "The scheduler failed."))

    return answer


# --------------------------------------------------------------------------
# HTTP layer
# --------------------------------------------------------------------------
class Handler(BaseHTTPRequestHandler):
    server_version = "CPUSchedulerServer/1.0"
    binary = None  # set in main()

    # -- helpers --
    def _send(self, status, body, content_type="application/json; charset=utf-8"):
        if isinstance(body, (dict, list)):
            body = json.dumps(body).encode("utf-8")
        elif isinstance(body, str):
            body = body.encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        # CORS: lets the UI work even if it is opened from another origin.
        self.send_header("Access-Control-Allow-Origin", "*")
        self.send_header("Access-Control-Allow-Methods", "GET, POST, OPTIONS")
        self.send_header("Access-Control-Allow-Headers", "Content-Type")
        self.end_headers()
        self.wfile.write(body)

    def _error(self, status, message):
        self._send(status, {"error": message})

    def log_message(self, fmt, *args):
        sys.stderr.write("[%s] %s\n" % (self.log_date_time_string(), fmt % args))

    # -- routes --
    def do_OPTIONS(self):
        self._send(204, b"")

    def do_GET(self):
        path = urlparse(self.path).path
        if path == "/api/health":
            return self._send(200, {"ok": True})
        if path.startswith("/api/"):
            return self._error(404, "Unknown API route.")
        self._serve_static(path)

    def do_POST(self):
        if urlparse(self.path).path != "/api/schedule":
            return self._error(404, "Unknown API route.")

        try:
            length = int(self.headers.get("Content-Length", "0"))
        except ValueError:
            return self._error(400, "Invalid Content-Length.")
        if length <= 0:
            return self._error(400, "Empty request body.")
        if length > MAX_BODY_BYTES:
            return self._error(413, "Request body is too large.")

        try:
            data = json.loads(self.rfile.read(length).decode("utf-8"))
        except (UnicodeDecodeError, json.JSONDecodeError):
            return self._error(400, "Request body is not valid JSON.")

        try:
            part, quantum, rows = parse_request(data)
            answer = run_scheduler(self.binary, part, quantum, rows)
        except InputError as e:
            return self._error(400, str(e))
        except Exception as e:  # noqa: BLE001 - report anything else as 500
            return self._error(500, str(e))

        self._send(200, answer)

    def _serve_static(self, url_path):
        if url_path in ("", "/"):
            url_path = "/index.html"

        target = (WEB_DIR / url_path.lstrip("/")).resolve()
        # Block path traversal (../) outside the web folder.
        if WEB_DIR.resolve() not in target.parents and target != WEB_DIR.resolve():
            return self._error(403, "Forbidden.")

        if not target.is_file():
            if url_path == "/index.html":
                return self._send(
                    200,
                    "<h3>CPU Scheduler API is running.</h3>"
                    "<p>Put the web UI in the <code>web/</code> folder "
                    "(web/index.html). API: <code>POST /api/schedule</code></p>",
                    "text/html; charset=utf-8",
                )
            return self._error(404, "Not found.")

        content_type = mimetypes.guess_type(str(target))[0] or "application/octet-stream"
        if content_type.startswith("text/") or content_type in (
            "application/javascript", "application/json"
        ):
            content_type += "; charset=utf-8"
        self._send(200, target.read_bytes(), content_type)


def main():
    parser = argparse.ArgumentParser(description="CPU Scheduler web server")
    parser.add_argument("--host", default="127.0.0.1")
    parser.add_argument("--port", type=int, default=8000)
    args = parser.parse_args()

    try:
        Handler.binary = ensure_binary()
    except RuntimeError as e:
        sys.exit(f"Error: {e}")

    server = ThreadingHTTPServer((args.host, args.port), Handler)
    print(f"C++ core : {Handler.binary}")
    print(f"Web UI   : http://{args.host}:{args.port}/   (files from {WEB_DIR})")
    print("Press Ctrl+C to stop.")
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("\nStopped.")
    finally:
        server.server_close()


if __name__ == "__main__":
    main()
