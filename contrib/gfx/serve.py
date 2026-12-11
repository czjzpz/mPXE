#!/usr/bin/env python3
"""Serve a deterministic boot menu, image fixtures, and slow HTTP transfers."""

import argparse
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import struct
import time
from urllib.parse import urlsplit
import zlib


def menu(origin, path):
    items = ["item --key f fixed Download with a known length",
             "item --key c chunked Download with an unknown length",
             "item --key e fail Check HTTP failure"]
    if path == "/single.ipxe":
        items = items[:1]
    if path == "/long.ipxe":
        items.extend(f"item target{idx} Réseau {idx}: {'Long label ' * 30}"
                     for idx in range(97))
    return f"""#!ipxe
menu Network boot
{chr(10).join(items)}
choose --default fixed --timeout 8000 target || goto cancelled
echo SELECTED ${{target}}
iseq ${{target}} fixed && goto transfer ||
iseq ${{target}} chunked && goto transfer ||
iseq ${{target}} fail && goto transfer ||
goto done
:transfer
imgfetch {origin}/${{target}} || goto failed
goto done
:cancelled
echo MENU_CANCELLED
goto done
:failed
echo DOWNLOAD_FAILED
:done
echo FIXTURE_DONE
shell
""".encode()


def png(width, height):
    def chunk(kind, data):
        return (struct.pack("!I", len(data)) + kind + data +
                struct.pack("!I", zlib.crc32(kind + data)))

    header = struct.pack("!IIBBBBB", width, height, 8, 2, 0, 0, 0)
    scan = b"\0" + b"\xb4\xdb\xf2" * width
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) +
            chunk(b"IDAT", zlib.compress(scan * height)) + chunk(b"IEND", b""))


class Fixture(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def send(self, data, media):
        self.send_response(200)
        self.send_header("Content-Type", media)
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def transfer(self, chunked):
        block = b"PXE!" * 16384
        count = 100
        self.send_response(200)
        self.send_header("Content-Type", "application/octet-stream")
        if chunked:
            self.send_header("Transfer-Encoding", "chunked")
        else:
            self.send_header("Content-Length", str(count * len(block)))
        self.end_headers()
        for _ in range(count):
            if chunked:
                self.wfile.write(f"{len(block):x}\r\n".encode())
            self.wfile.write(block)
            if chunked:
                self.wfile.write(b"\r\n")
            time.sleep(0.04)
        if chunked:
            self.wfile.write(b"0\r\n\r\n")

    def do_GET(self):
        path = urlsplit(self.path).path
        try:
            if path in ("/menu.ipxe", "/long.ipxe", "/single.ipxe"):
                self.send(menu(self.server.origin, path), "text/plain")
            elif path in ("/structured.mpxe", "/willow.mpxe"):
                script = Path(__file__).with_name(path[1:])
                self.send(script.read_bytes(), "text/plain")
            elif path in ("/willow-background.png", "/willow-ubuntu.png"):
                asset = Path(__file__).with_name(path[1:])
                self.send(asset.read_bytes(), "image/png")
            elif path == "/icons/linux.png":
                self.send(png(32, 32), "image/png")
            elif path in ("/linux.ipxe", "/installer.ipxe", "/recovery.ipxe"):
                name = path.removeprefix("/").removesuffix(".ipxe")
                self.send(f"#!ipxe\necho SELECTED {name}\n".encode(), "text/plain")
            elif path in ("/fixed", "/chunked"):
                self.transfer(path == "/chunked")
            elif path == "/logo.png":
                self.send(png(32, 32), "image/png")
            elif path == "/bad.png":
                self.send(b"\x89PNG\r\n\x1a\n", "image/png")
            elif path == "/large.png":
                self.send(png(1024, 1024), "image/png")
            elif path == "/oversized.png":
                self.send(bytes(512 * 1024 + 1), "image/png")
            elif path == "/fail":
                self.send_error(503)
            else:
                self.send_error(404)
        except (BrokenPipeError, ConnectionResetError):
            self.close_connection = True


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--bind", default="127.0.0.1")
    parser.add_argument("--port", type=int, default=8000)
    parser.add_argument("--origin", default="http://10.0.2.2:8000")
    args = parser.parse_args()
    with ThreadingHTTPServer((args.bind, args.port), Fixture) as server:
        server.origin = args.origin
        server.serve_forever()


if __name__ == "__main__":
    main()
