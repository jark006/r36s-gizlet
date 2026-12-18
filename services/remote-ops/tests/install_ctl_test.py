#!/usr/bin/env python3
"""Host test for remote-ops-install against a local fake installer app."""
import http.server
import json
import os
import socket
import subprocess
import sys
import tempfile
import threading
from pathlib import Path


class Handler(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"
    requests = []

    def log_message(self, format, *args):
        pass

    def _record(self):
        length = int(self.headers.get("Content-Length", "0"))
        body = self.rfile.read(length) if length else b""
        Handler.requests.append((self.command, self.path, body))
        if self.command == "PUT" and self.path.startswith("/install/"):
            ok = body != b"fail"
            status = 200 if ok else 500
            payload = {"ok": ok, "action": "install-local", "exit_code": 0 if ok else 1,
                       "message": "installed test.gzl" if ok else "forced failure"}
        elif self.command == "POST" and self.path.startswith("/store-install"):
            status = 200
            payload = {"ok": True, "action": "store-install", "exit_code": 0,
                       "message": "Game is in the Store queue"}
        elif self.command == "GET" and self.path == "/status":
            status = 200
            payload = {"ok": True, "phase": "idle"}
        else:
            status = 404
            payload = {"ok": False, "message": "unknown"}
        data = json.dumps(payload).encode()
        self.send_response(status)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Connection", "close")
        self.end_headers()
        self.wfile.write(data)
        self.close_connection = True

    do_PUT = _record
    do_POST = _record
    do_GET = _record


def run(ctl: Path, args):
    return subprocess.run([str(ctl), *args], text=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE)


def main() -> int:
    ctl = Path(sys.argv[1])
    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Handler)
    port = server.server_address[1]
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    failures = 0

    def check(condition, message):
        nonlocal failures
        if not condition:
            print(f"FAIL: {message}", file=sys.stderr)
            failures += 1

    try:
        with tempfile.TemporaryDirectory() as directory:
            temp = Path(directory)
            package = temp / "game.gzl"
            package.write_bytes(b"fake-package")

            Handler.requests.clear()
            result = run(ctl, ["--port", str(port), str(package)])
            check(result.returncode == 0, f"local install exit {result.returncode}: {result.stderr}")
            payload = json.loads(result.stdout)
            check(payload["ok"] is True and payload["message"] == "installed test.gzl", result.stdout)
            check(len(Handler.requests) == 1, f"requests {Handler.requests}")
            if Handler.requests:
                method, path, body = Handler.requests[0]
                check((method, path, body) == ("PUT", "/install/game.gzl", b"fake-package"),
                      f"unexpected request {(method, path, body)}")

            Handler.requests.clear()
            result = run(ctl, ["--port", str(port), "--store", "gizlet.io/gizlet/rocket", "--dev"])
            check(result.returncode == 0, f"store install exit {result.returncode}: {result.stderr}")
            check(len(Handler.requests) == 1, f"requests {Handler.requests}")
            if Handler.requests:
                method, path, body = Handler.requests[0]
                check((method, path, body) == ("POST", "/store-install?dev=1", b"gizlet.io/gizlet/rocket"),
                      f"unexpected request {(method, path, body)}")

            failed = temp / "fail.gzl"
            failed.write_bytes(b"fail")
            result = run(ctl, ["--port", str(port), str(failed)])
            check(result.returncode == 1, f"failed install should exit 1, got {result.returncode}")
            payload = json.loads(result.stdout)
            check(payload["ok"] is False, result.stdout)

            result = run(ctl, ["--port", str(port), "--status"])
            check(result.returncode == 0, result.stderr)
            payload = json.loads(result.stdout)
            check(payload["phase"] == "idle", result.stdout)

            notes = temp / "notes.txt"
            notes.write_text("x")
            result = run(ctl, ["--port", str(port), str(notes)])
            check(result.returncode == 2, f"non-gzl should exit 2, got {result.returncode}")

        # A port with no listener gives a useful hint.
        probe = socket.socket()
        probe.bind(("127.0.0.1", 0))
        closed_port = probe.getsockname()[1]
        probe.close()
        result = run(ctl, ["--port", str(closed_port), "--status"])
        check(result.returncode != 0, "missing app should fail")
        check("open the RemoteOps Installer app on the handheld first" in result.stderr, result.stderr)
    finally:
        server.shutdown()
        server.server_close()

    if failures:
        print(f"install_ctl_test: {failures} failure(s)", file=sys.stderr)
        return 1
    print("install_ctl_test ok")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
