#!/usr/bin/env python3
"""Test the original firmware state machine against a deterministic HTTP fixture."""
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, urlsplit
import subprocess
import base64
import sys
import threading

payload = b'\x01\x04' + bytes((i * 19) % 256 for i in range(1303))
observed = []

class Handler(BaseHTTPRequestHandler):
    def log_message(self, *_): pass

    def do_PUT(self):
        q = parse_qs(urlsplit(self.path).query)
        raw = base64.b64decode(self.rfile.read(int(self.headers["Content-Length"])), validate=True)
        observed.append((q, raw))
        status = 403 if q.get("f") == ["DENIED.SEQ"] else 200
        self.send_response(status)
        self.send_header("Content-Length","0")
        self.end_headers()

    def do_GET(self):
        q = parse_qs(urlsplit(self.path).query)
        observed.append(q)
        name = q.get("file", [""])[0]
        if "d" in q:
            body = {
                "0": b"HELLO.PRG\n\n",
                "1": b"BIG.PRG\nSPACE NAME.PRG\n\n",
            }.get(q["p"][0], b"\n")
        elif name not in ("BIG.PRG", "SPACE NAME.PRG", "TRUNCATE.PRG"):
            self.send_error(404)
            return
        elif "l" in q:
            body = f"{len(payload)}\r\n".encode()
        else:
            start, end = int(q["s"][0]), int(q["e"][0])
            body = payload[start:end]
            if name == "TRUNCATE.PRG":
                body = body[:-1]
        self.send_response(200)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

with ThreadingHTTPServer(("127.0.0.1", 0), Handler) as server:
    threading.Thread(target=server.serve_forever, daemon=True).start()
    endpoint = f"http://127.0.0.1:{server.server_port}/petdisk.php"
    def run(name):
        result = subprocess.run([sys.argv[1], endpoint, name], capture_output=True, timeout=15)
        assert b"Sanitizer" not in result.stderr and b"runtime error:" not in result.stderr, result.stderr
        return result
    d = run("$")
    assert d.returncode == 0 and d.stdout[:2] == b"\x01\x04", d.stderr
    for label in (b"PETDISK MAX V2.0", b"BUILD 2479b4c", b"HELLO", b"BIG", b"SPACE NAME"):
        assert label in d.stdout, label
    assert [q["p"][0] for q in observed if "d" in q] == ["0", "1", "2"]
    for name in ("BIG", "SPACE NAME"):
        observed.clear()
        r = run(name)
        assert r.returncode == 0 and r.stdout == payload, r.stderr
        assert [(q["s"][0], q["e"][0]) for q in observed if "s" in q] == [
            ("0", "512"), ("512", "1024"), ("1024", "1305")]
    for name in ("MISSING", "TRUNCATE", "../bad", "A"*17):
        r = run(name)
        assert r.returncode == 1 and not r.stdout, (name, r.stderr)
    print("PASS: original firmware directory/paging, exact PRG blocks, escaped filename, missing and truncated responses, bounded names")
    for n in (1, 512, 1305):
        observed.clear()
        data = bytes((i * 19) % 256 for i in range(n))
        r = subprocess.run([sys.argv[1], endpoint, "SCRATCH", "write"],
                           input=data, capture_output=True, timeout=15)
        assert r.returncode == 0, (n, r.stderr, observed)
        assert b"".join(body for q,body in observed) == data, (n, observed)
        assert [q for q,body in observed] == [
            {"f":["SCRATCH.SEQ"], "n":["1"], "b64":["1"]},
            *[{"f":["SCRATCH.SEQ"], "b64":["1"]} for _ in range((n-1)//512)]]
    observed.clear()
    r = subprocess.run([sys.argv[1], endpoint, "DENIED", "write"], input=b"denied", capture_output=True, timeout=15)
    assert r.returncode == 1 and len(observed) == 1, (r.stderr, observed)
    print("PASS: native firmware sequential OPEN/PRINT/CLOSE, exact Base64 PUTs, 512-byte boundaries, failed PUT")
    server.shutdown()
