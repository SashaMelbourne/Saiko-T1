#!/usr/bin/python3 -I
"""Fixed, temporary graphics offset with a separate rollback watchdog."""
import ctypes as C
import fcntl
import os
from pathlib import Path
import re
import select
import signal
import socket
import sys
import time

PROFILES = {"+30MHz": 30, "+90MHz": 90}
START_LIMIT = 75
STOP_LIMIT = 80
MODEL = "NVIDIA GeForce RTX 4070 Ti"
UUID = re.compile(r"GPU-[0-9a-fA-F]{8}(?:-[0-9a-fA-F]{4}){3}-[0-9a-fA-F]{12}")


def ui(english, russian):
    locale = os.environ.get("LC_ALL") or os.environ.get("LC_MESSAGES") or os.environ.get("LANG", "")
    language = locale.split(".", 1)[0].split("@", 1)[0].replace("-", "_").split("_", 1)[0]
    return russian if language.lower() == "ru" else english


class Clock(C.Structure):
    # nvmlClockOffset_v1_t, graphics domain and performance state 0.
    _fields_ = [("version", C.c_uint), ("type", C.c_uint), ("pstate", C.c_uint),
                ("offset", C.c_int), ("low", C.c_int), ("high", C.c_int)]


class Board:
    def __init__(self, uuid=None):
        self.lib = C.CDLL("libnvidia-ml.so.1")
        self.lib.nvmlErrorString.restype = C.c_char_p
        self.call("nvmlInit_v2")
        self.device = C.c_void_p()
        if uuid is None:
            count = C.c_uint()
            self.call("nvmlDeviceGetCount_v2", C.byref(count))
            if count.value != 1:
                raise RuntimeError(ui("Expected one NVIDIA GPU", "Требуется одна видеокарта NVIDIA"))
            self.call("nvmlDeviceGetHandleByIndex_v2", 0, C.byref(self.device))
        else:
            self.call("nvmlDeviceGetHandleByUUID", uuid.encode(), C.byref(self.device))
        self.uuid = self.text("nvmlDeviceGetUUID")
        if (not UUID.fullmatch(self.uuid) or (uuid and uuid != self.uuid)
                or self.text("nvmlDeviceGetName") != MODEL):
            raise RuntimeError(ui("Unexpected NVIDIA device", "Неизвестное устройство NVIDIA"))

    def call(self, name, *args):
        result = getattr(self.lib, name)(*args)
        if result:
            raise RuntimeError(name + " " + self.lib.nvmlErrorString(result).decode())

    def text(self, name):
        buf = C.create_string_buffer(128)
        self.call(name, self.device, buf, len(buf))
        return buf.value.decode()

    def clock(self):
        value = Clock((1 << 24) | C.sizeof(Clock), 0, 0)
        self.call("nvmlDeviceGetClockOffsets", self.device, C.byref(value))
        return value

    def write(self, mhz):
        value = Clock((1 << 24) | C.sizeof(Clock), 0, 0, mhz)
        self.call("nvmlDeviceSetClockOffsets", self.device, C.byref(value))
        if self.clock().offset != mhz:
            raise RuntimeError(ui("Driver did not confirm the offset", "Драйвер не подтвердил смещение частоты"))

    def temperature(self):
        value = C.c_uint()
        self.call("nvmlDeviceGetTemperature", self.device, 0, C.byref(value))
        if not 0 < value.value < 130:
            raise RuntimeError(ui("Temperature unavailable", "Температура недоступна"))
        return value.value


def restore(board, marker):
    if not marker.exists():
        return
    record = marker.read_text().split()
    if not record or record[0] != board.uuid:
        raise RuntimeError(ui("Pending change for a different GPU", "Есть незавершённое изменение для другой видеокарты"))
    # Older helpers journalled only the UUID and always applied +30.
    if len(record) == 1:
        offset = 30
    elif len(record) == 2 and record[1] in PROFILES:
        offset = PROFILES[record[1]]
    else:
        raise RuntimeError(ui("Unknown offset in rollback record", "Неизвестное смещение в записи отката"))
    # We never start from a nonzero offset. Preserve changes from other tools.
    if board.clock().offset == offset:
        board.write(0)
        print(ui("GPU offset restored", "Смещение частоты GPU восстановлено"), flush=True)
    marker.unlink()


def heartbeat(client):
    return bool(select.select([client], [], [], 4)[0]) and client.recv(1) == b"+"


def guard(board, marker, client, profile):
    offset = PROFILES[profile]
    initial = board.clock()
    if initial.offset != 0:
        client.sendall(b"E")
        return
    if not initial.low <= 0 < offset <= initial.high:
        client.sendall(b"U")
        return
    if board.temperature() >= START_LIMIT:
        client.sendall(b"T")
        return
    if not heartbeat(client) or board.clock().offset != 0:
        return
    tmp = marker.with_suffix(".tmp")
    tmp.write_text(f"{board.uuid} {profile}")
    tmp.replace(marker)
    try:
        board.write(offset)
        client.sendall(b"1")
        while heartbeat(client):
            if board.temperature() >= STOP_LIMIT:
                client.sendall(b"T")
                break
            if board.clock().offset != offset:
                client.sendall(b"E")
                break
    finally:
        restore(board, marker)


def terminate(*_):
    raise SystemExit(0)


def supervise(client, folder, profile, factory=Board):
    # The parent survives a crash in the driver call. Never fork an initialized NVML.
    marker = folder / "pending"
    with (folder / "lock").open("a") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        client.settimeout(4)
        # Request a fresh response after authentication. Cancelling game mode while
        # the password dialog is open must never apply an offset afterwards.
        client.sendall(b"?")
        uuid = client.recv(40, socket.MSG_WAITALL).decode("ascii")
        if not UUID.fullmatch(uuid):
            return
        if marker.exists():
            restore(factory(uuid), marker)
            return
        signal.signal(signal.SIGTERM, signal.SIG_IGN)
        child = os.fork()
        if child == 0:
            try:
                signal.signal(signal.SIGTERM, terminate)
                guard(factory(uuid), marker, client, profile)
            except SystemExit:
                os._exit(0)
            except Exception as error:
                print(f"GPU: {error}", file=sys.stderr, flush=True)
                os._exit(1)
            os._exit(0)
        _, status = os.waitpid(child, 0)
        if marker.exists():
            for attempt in range(5):
                try:
                    restore(factory(uuid), marker)
                    break
                except (OSError, RuntimeError):
                    if attempt == 4:
                        raise
                    time.sleep(1)
        if status:
            raise RuntimeError(ui("GPU helper interrupted", "Работа службы GPU прервана"))


def main():
    if sys.argv[1:] == ["check"]:
        board = Board()
        clock = board.clock()
        unit = ui("MHz", "МГц")
        print(MODEL, f"P0 {clock.offset:+} {unit} ({clock.low}…{clock.high}), {board.temperature()} °C")
    elif len(sys.argv) == 2 and sys.argv[1] in PROFILES and os.geteuid() == 0 and "PKEXEC_UID" in os.environ:
        os.umask(0o077)
        folder = Path("/run/saiko-t1-gpu")
        folder.mkdir(mode=0o700, exist_ok=True)
        if folder.is_symlink() or folder.stat().st_uid or folder.stat().st_mode & 0o077:
            raise RuntimeError(ui("Unsafe state directory", "Небезопасный каталог состояния"))
        with socket.socket(fileno=0) as client:
            supervise(client, folder, sys.argv[1])
    else:
        raise SystemExit(ui("Use the Saiko T1 game button or run with check", "Используйте кнопку игрового режима Saiko T1 или запустите с параметром check"))


if __name__ == "__main__":
    main()
