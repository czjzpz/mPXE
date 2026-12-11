#!/usr/bin/env python3
"""Serve an operator-selected mPXE menu and its accompanying files."""
import functools
import os
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path, PurePosixPath
import subprocess
from urllib.parse import quote, urlsplit


ROOT = Path('/srv/scripts')
script = os.environ.get('BOOT_SCRIPT', 'boot.mpxe')
parts = PurePosixPath(script)
if not script or parts.is_absolute() or '..' in parts.parts or '\\' in script or '\n' in script or '\r' in script:
    raise SystemExit('BOOT_SCRIPT must be a relative path within /srv/scripts')
target = ROOT.joinpath(*parts.parts)
if not target.is_file() or not target.resolve().is_relative_to(ROOT.resolve()):
    raise SystemExit(f'BOOT_SCRIPT does not exist in /srv/scripts: {script}')


class Handler(SimpleHTTPRequestHandler):
    def do_GET(self):
        if urlsplit(self.path).path == '/bootstrap.ipxe':
            data = f'#!ipxe\nchain --autofree /{quote(script, safe="/")}\n'.encode()
            self.send_response(200)
            self.send_header('Content-Type', 'text/plain')
            self.send_header('Content-Length', str(len(data)))
            self.end_headers()
            self.wfile.write(data)
        else:
            super().do_GET()


handler = functools.partial(Handler, directory=str(ROOT))
with ThreadingHTTPServer(('0.0.0.0', 8080), handler) as server:
    tftp = subprocess.Popen(['dnsmasq', '--keep-in-foreground', '--port=0',
                             '--enable-tftp', '--tftp-root=/srv/tftp',
                             '--user=root'])
    try:
        server.timeout = 1
        while tftp.poll() is None:
            server.handle_request()
        raise SystemExit(f'TFTP server exited: {tftp.returncode}')
    finally:
        tftp.terminate()
        tftp.wait()
