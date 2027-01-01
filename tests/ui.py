"""Windows smoke test. Only send messages to windows of the isolated test process."""
import ctypes as c
from ctypes import wintypes as w
from pathlib import Path
import sqlite3
import subprocess
import sys
import tempfile
import time

user = c.WinDLL("user32")
callback = c.WINFUNCTYPE(w.BOOL, w.HWND, w.LPARAM)
user.GetDlgItem.restype = w.HWND
user.SendMessageW.restype = c.c_ssize_t
user.SendMessageW.argtypes = [w.HWND, w.UINT, w.WPARAM, w.LPARAM]


def window(pid, name, timeout=4):
    found = []

    @callback
    def visit(hwnd, _):
        owner = w.DWORD()
        user.GetWindowThreadProcessId(hwnd, c.byref(owner))
        if owner.value == pid and user.IsWindowVisible(hwnd):
            buf = c.create_unicode_buffer(256)
            user.GetClassNameW(hwnd, buf, len(buf))
            if buf.value == name:
                found.append(hwnd)
        return True

    end = time.monotonic() + timeout
    while time.monotonic() < end:
        user.EnumWindows(visit, 0)
        if found:
            return found[0]
        time.sleep(0.05)
    raise RuntimeError(f"Missing window {name}")


def text(hwnd, control):
    buf = c.create_unicode_buffer(512)
    user.SendMessageW(user.GetDlgItem(hwnd, control), 13, len(buf), c.addressof(buf))
    return buf.value


def run(exe, folder, first):
    app = subprocess.Popen([exe], cwd=folder)
    try:
        if first:
            page = window(app.pid, "设置页面")
            user.SendMessageW(page, 0x111, 1505, 0)
            form = window(app.pid, "listModify")
            for field, value in [(1551, "A"), (1552, "甲")]:
                buf = c.create_unicode_buffer(value)
                user.SendMessageW(user.GetDlgItem(form, field), 12, 0, c.addressof(buf))
            user.SendMessageW(form, 0x111, 1504, 0)
            password = window(app.pid, "password")
            for _ in range(2):
                user.SendMessageW(password, 0x111, 1502, 0)
                assert not user.IsWindowEnabled(user.GetDlgItem(password, 1551))
            user.SendMessageW(password, 0x111, 1503, 0)
            assert user.IsWindowEnabled(user.GetDlgItem(password, 1551))
            user.SendMessageW(password, 0x111, 1501, 0)
            user.SendMessageW(form, 0x111, 1501, 0)
            page = window(app.pid, "设置页面")
        else:
            page = window(app.pid, "抽取页面")
            user.SendMessageW(page, 0x111, 1504, 0)
            time.sleep(0.9)
            assert text(page, 1504) == "甲"
            user.SendMessageW(page, 0x111, 1502, 0)
            settings = window(app.pid, "设置页面")
            combo = user.GetDlgItem(settings, 1551)
            user.SendMessageW(combo, 0x14E, 1, 0)
            user.SendMessageW(settings, 0x111, 1551 | (1 << 16), combo)
            user.SendMessageW(settings, 0x111, 1501, 0)
            edit = window(app.pid, "editList")
            assert text(edit, 1552) == "乙"
            user.SendMessageW(edit, 0x10, 0, 0)
            user.SendMessageW(settings, 0x10, 0, 0)
            page = window(app.pid, "抽取页面")
            icon = window(app.pid, "icon", 12)
            time.sleep(0.5)
            user.SendMessageW(icon, 0x201, 1, 0)
            user.SendMessageW(icon, 0x202, 0, 0)
            page = window(app.pid, "抽取页面")
            time.sleep(1)
            assert text(page, 1504) == "点击抽取", text(page, 1504)
            user.SendMessageW(page, 0x111, 1504, 0)
            time.sleep(0.9)
            assert text(page, 1504) == "乙"
        user.PostMessageW(page, 0x10, 0, 0)
        assert app.wait(4) == 0
    finally:
        if app.poll() is None:
            app.kill()
            app.wait()


if __name__ == "__main__":
    exe = Path(sys.argv[1]).resolve()
    with tempfile.TemporaryDirectory() as folder:
        run(exe, folder, True)
        db = sqlite3.connect(Path(folder) / "database.db")
        with db:
            db.executemany("INSERT OR REPLACE INTO list_table(name,data) VALUES(?,?)",
                           [("lists", "A\nB"), ("defaultList", "A"), ("A", "甲"), ("B", "乙")])
        db.close()
        run(exe, folder, False)
    print("UI smoke tests passed")
