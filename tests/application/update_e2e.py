"""Windows. Run after building notex_update_lab, with no other test server on the port."""
import ctypes as c
from ctypes import wintypes as w
import importlib.util
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import threading
import time
import zipfile

user = c.windll.user32
kernel = c.windll.kernel32
build = Path(sys.argv[1]).resolve()
source = build / "update-lab/server.py"
spec = importlib.util.spec_from_file_location("update_source", source)
feed = importlib.util.module_from_spec(spec)
sys.dont_write_bytecode = True
spec.loader.exec_module(feed)


def wait(condition, seconds=90):
    deadline = time.monotonic() + seconds
    while time.monotonic() < deadline:
        value = condition()
        if value:
            return value
        time.sleep(.025)
    raise AssertionError(f"Timeout at line {condition.__code__.co_firstlineno}")


def process_path(pid):
    handle = kernel.OpenProcess(0x1000, False, pid)
    try:
        buf = c.create_unicode_buffer(32768)
        size = w.DWORD(len(buf))
        if handle and kernel.QueryFullProcessImageNameW(handle, 0, buf, c.byref(size)):
            return Path(buf.value)
    finally:
        if handle:
            kernel.CloseHandle(handle)


def windows(folder):
    result = []

    @c.WINFUNCTYPE(w.BOOL, w.HWND, w.LPARAM)
    def visitor(hwnd, _):
        if user.IsWindowVisible(hwnd):
            title = c.create_unicode_buffer(1024)
            user.GetWindowTextW(hwnd, title, len(title))
            pid = w.DWORD()
            user.GetWindowThreadProcessId(hwnd, c.byref(pid))
            path = process_path(pid.value)
            if path and path.is_relative_to(folder) and path.name == "NoteX.exe":
                result.append((hwnd, pid.value, path, title.value))
        return True

    user.EnumWindows(visitor, 0)
    return result


def launch(folder, version, *args):
    subprocess.Popen([folder / "NoteX.exe", *args], cwd=folder)
    def opened():
        return next((entry for entry in windows(folder) if " — NoteX" in entry[3]), None)
    hwnd, pid, path, title = wait(opened)
    assert path == folder / ".notex" / version / "NoteX.exe", (title, path)
    user.SetForegroundWindow(hwnd)
    return hwnd, pid


def close(folder, window):
    hwnd, pid = window
    assert process_path(pid).is_relative_to(folder)
    handle = kernel.OpenProcess(0x100000, False, pid)
    try:
        assert user.PostMessageW(hwnd, 16, 0, 0)
        assert kernel.WaitForSingleObject(handle, 30000) == 0
    finally:
        kernel.CloseHandle(handle)


def fresh(folder, automatic=True):
    with zipfile.ZipFile(build/"update-fixtures/0.1.4/packages/NoteX-0.1.4-windows-x64.zip") as package:
        package.extractall(folder)
    (folder/"data").mkdir()
    (folder/"data/updates.ini").write_text(
        "[General]\nautomatic=true\ninstall=" + ("true" if automatic else "false") + "\n")
    (folder/"data/keep").write_text("remain")
    (folder/"чужой.txt").write_text("remain")


def clicked(folder):
    # Всплывающая панель в главном окне без собственного заголовка.
    for hwnd, _, _, title in windows(folder):
        rect = w.RECT()
        user.GetWindowRect(hwnd, c.byref(rect))
        width, height = rect.right-rect.left, rect.bottom-rect.top
        if title in ("", "NoteX") and width > 150 and 25 <= height < 240:
            point = (height//2 << 16) | width//2
            user.PostMessageW(hwnd, 0x201, 1, point)
            user.PostMessageW(hwnd, 0x202, 0, point)
            return True


def test(root):
    old, new = "0.1.4", "0.1.5"
    folder = root/"проверка с пробелами"
    fresh(folder)
    base = folder/".notex"
    window = launch(folder, old)
    archive = base/"staging/package.zip"
    wait(lambda: archive.exists() and archive.stat().st_size > 0)
    close(folder, window)
    assert (base/old/"ok").exists()
    print("Interrupted download, previous version retained")
    window = launch(folder, old)
    wait(lambda: archive.exists() and archive.stat().st_size > 0)
    second = subprocess.Popen([folder/"NoteX.exe"], cwd=folder)
    assert second.wait(30) == 0
    assert process_path(window[1]) == base/old/"NoteX.exe"
    wait(lambda: (base/"staging/prepared").is_dir())
    close(folder, window)
    if not (base/new/"ready").exists():
        window = launch(folder, old)
        wait(lambda: (base/new/"ready").is_file())
        close(folder, window)
    print("Interrupted preparation, reopened and prepared")
    ready = root/"ready"
    folder.rename(ready)
    for reason in ("damaged", "trial", "crash"):
        folder = root/reason
        shutil.copytree(ready, folder)
        base = folder/".notex"
        candidate = base/new
        doc = folder/"чужой.txt"
        if reason == "damaged":
            (candidate/"Qt6Core.dll").write_bytes(b"bad")
        elif reason == "trial":
            (candidate/"ready").rename(candidate/"trial")
        else:
            def stop_candidate():
                # Только дочерний процесс тестовой копии, до открытия документов.
                def stop():
                    for pid in pids():
                        if process_path(pid) != candidate/"NoteX.exe":
                            continue
                        proc = kernel.OpenProcess(0x1001, False, pid)
                        try:
                            if proc and process_path(pid) == candidate/"NoteX.exe":
                                return kernel.TerminateProcess(proc, 1)
                        finally:
                            if proc:
                                kernel.CloseHandle(proc)
                wait(stop, 12)
            killer = threading.Thread(target=stop_candidate)
            killer.start()
        window = launch(folder, old, doc)
        if reason == "crash":
            killer.join()
        assert (candidate/"bad").exists()
        wait(lambda: any(doc.name in title for _, _, _, title in windows(folder)))
        close(folder, window)
        window = launch(folder, old)
        assert not (candidate/"trial").exists()
        close(folder, window)
        print("Rollback and file forwarding:", reason)
    window = launch(ready, new)
    wait(lambda: not (ready/".notex"/old).exists())
    assert (ready/"data/keep").read_text() == (ready/"чужой.txt").read_text() == "remain"
    assert not (ready/".notex/staging").exists()
    close(ready, window)
    print("Activated after move, cleanup OK")
    base = ready/".notex"
    (base/new/"ok").write_text("corrupt")
    (base/new/"confirmed").unlink()
    window = launch(ready, new)
    close(ready, window)
    print("Recovered missing state")
    folder = root/"manual"
    fresh(folder, False)
    window = launch(folder, old)
    wait(lambda: clicked(folder))
    wait(lambda: (folder/".notex"/new/"ready").exists())
    close(folder, window)
    window = launch(folder, new)
    wait(lambda: not (folder/".notex"/old).exists())
    close(folder, window)
    print("Manual installation OK")


def pids():
    buf = (w.DWORD*4096)()
    length = w.DWORD()
    if not c.windll.psapi.EnumProcesses(buf, c.sizeof(buf), c.byref(length)):
        raise OSError("EnumProcesses")
    return buf[:length.value//4]


if __name__ == "__main__":
    assert os.name == "nt"
    output = build/"test-artifacts/Release"
    root = Path(tempfile.mkdtemp(prefix="update-e2e-", dir=output))
    print(root, flush=True)
    with feed.http.server.ThreadingHTTPServer(feed.HOST, feed.Source) as server:
        thread = threading.Thread(target=server.serve_forever, daemon=True)
        thread.start()
        try:
            test(root)
        finally:
            server.shutdown()
    shutil.rmtree(root)
