"""Локальный источник NoteX. Доступны только три файла тестового выпуска."""
import http.server
import json
from pathlib import Path
import subprocess
import sys
import time
import zipfile

ROOT = Path(__file__).resolve().parent
FIXTURES = ROOT.parent / "update-fixtures"
HOST = ("127.0.0.1", 38473)
NUMBER = "0.1.5"
ARCHIVE = f"NoteX-{NUMBER}-windows-x64.zip"
PREFIX = f"/alex4280/NoteX/releases/download/v{NUMBER}/"
FILES = {name: FIXTURES / NUMBER / "packages" / name
         for name in (ARCHIVE, "update.json", "update.sig")}


def prepare(mode, reset=False):
    version = NUMBER if mode == "preview" else "0.1.4"
    folder = ROOT / mode
    if folder.exists():
        if not reset:
            return folder
        # Сохраняем даже тестовую папку целиком, в ней могут быть документы.
        folder.rename(ROOT / f"{mode}-saved-{time.time_ns()}")
    folder.mkdir()
    with zipfile.ZipFile(FIXTURES / version / "packages" / f"NoteX-{version}-windows-x64.zip") as package:
        package.extractall(folder)
    (folder / "data").mkdir()
    check = "false" if mode == "preview" else "true"
    install = "false" if mode == "manual" else "true"
    (folder / "data/updates.ini").write_text(
        f"[General]\nautomatic={check}\ninstall={install}\n", encoding="utf-8")
    return folder


class Source(http.server.BaseHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def do_GET(self):
        if self.path == "/repos/alex4280/NoteX/releases/latest":
            body = json.dumps(dict(
                tag_name="v"+NUMBER, draft=False, prerelease=False, body="Локальная проверка",
                published_at="2026-01-01", assets=[
                    dict(name=name, state="uploaded", size=path.stat().st_size,
                         browser_download_url="http://127.0.0.1:38473"+PREFIX+name)
                    for name, path in FILES.items()])).encode()
            self.send_response(200)
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
            return
        path = FILES.get(self.path.removeprefix(PREFIX)) if self.path.startswith(PREFIX) else None
        if not path:
            self.send_error(404)
            return
        self.send_response(200)
        self.send_header("Content-Length", str(path.stat().st_size))
        self.end_headers()
        try:
            with path.open("rb") as src:
                while data := src.read(65536):
                    self.wfile.write(data)
                    if path.suffix == ".zip":
                        time.sleep(0.055)
        except ConnectionError:
            pass


if __name__ == "__main__":
    mode = sys.argv[1]
    if mode in ("init", "reset"):
        for scenario in ("auto", "manual", "preview"):
            prepare(scenario, mode == "reset")
    else:
        try:
            server = http.server.ThreadingHTTPServer(HOST, Source)
        except OSError:
            server = None
        if mode in ("auto", "manual"):
            folder = prepare(mode)
            subprocess.Popen([folder / "NoteX.exe"], cwd=folder)
        if server:
            server.timeout = 900
            server.handle_timeout = lambda: sys.exit(0)
            with server:
                while True:
                    server.handle_request()
