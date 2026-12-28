#!/usr/bin/python3 -I
# SPDX-License-Identifier: GPL-2.0-or-later
"""Optional CachyOS Plymouth deployment. Never invoked by the desktop installer."""
import argparse
from contextlib import contextmanager
import fcntl
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import signal
import stat
import struct
import subprocess
import sys
import tempfile
import zlib


STOCK = "cachyos-bootanimation"
THEME = "saikot1"
THEMES = "usr/share/plymouth/themes"
CONFIG = "etc/plymouth/plymouthd.conf"
STATE = "var/lib/saiko-t1-plymouth"
GENERATOR = "/usr/bin/limine-mkinitcpio"
LIST = "/usr/bin/lsinitcpio"
SELECTOR = "/usr/bin/plymouth-set-default-theme"
INPUTS = {"bullet.png", "capslock.png", "entry.png", "keyboard.png", "keymap-render.png", "lock.png"}
FRAMES = {f"throbber-{i:02d}.png" for i in range(60)}
FILES = INPUTS | FRAMES | {THEME + ".plymouth"}
DIR_FLAGS = os.O_DIRECTORY | os.O_NOFOLLOW | os.O_CLOEXEC | os.O_RDONLY
LIMIT = 512 * 1024
MIB = 1024 * 1024


class Refuse(Exception):
    pass


def require(ok, message):
    if not ok:
        raise Refuse(message)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def sync_dir(folder):
    fd = os.open(folder, DIR_FLAGS)
    try:
        os.fsync(fd)
    finally:
        os.close(fd)


def atomic(path, data, mode=0o600):
    """Only for files in already validated system-owned directories."""
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as f:
        temp = Path(f.name)
        try:
            f.write(data)
            f.flush()
            os.fchmod(f.fileno(), mode)
            os.fsync(f.fileno())
            temp.replace(path)
        finally:
            temp.unlink(missing_ok=True)
    sync_dir(path.parent)


def validate_frame(blob):
    """Accept the exporter format only, with bounded decompression and no metadata."""
    require(blob.startswith(b"\x89PNG\r\n\x1a\n"), "Ожидается PNG")
    pos, chunks, payload = 8, [], bytearray()
    while pos < len(blob):
        require(pos + 12 <= len(blob), "Неполный PNG")
        n, kind = struct.unpack_from(">I4s", blob, pos)
        end = pos + 8 + n
        require(end + 4 <= len(blob), "Неверная длина блока PNG")
        data = blob[pos+8:end]
        require(zlib.crc32(blob[pos+4:end]) == struct.unpack_from(">I", blob, end)[0], "Повреждён PNG")
        if kind == b"IHDR":
            require(data == struct.pack(">IIBBBBB", 300, 300, 8, 6, 0, 0, 0), "Нужны кадры RGBA 300 × 300")
        elif kind == b"pHYs":
            require(len(data) == 9 and data[-1] in (0, 1), "Некорректный pHYs")
        elif kind == b"IDAT":
            payload.extend(data)
        elif kind == b"IEND":
            require(not data, "Некорректный IEND")
        else:
            raise Refuse("Посторонние блоки PNG")
        pos = end + 4
        chunks.append(kind)
    require(re.fullmatch(rb"IHDR(?:pHYs)?(?:IDAT)+IEND", b"".join(chunks)), "Порядок блоков PNG")
    stride = 1 + 4*300
    decoder = zlib.decompressobj()
    raw = decoder.decompress(payload, 300*stride + 1)
    require(decoder.eof and not decoder.unused_data and len(raw) == 300*stride
            and max(raw[::stride]) <= 4, "Неправильные строки PNG")


def read_export(path):
    """Pin each directory by fd. Never traverse a link, FIFO, device or hard link."""
    path = Path(path)
    require(path.is_absolute() and ".." not in path.parts, "Нужен абсолютный путь к экспорту")
    fd = os.open("/", DIR_FLAGS)
    try:
        for part in path.parts[1:]:
            child = os.open(part, DIR_FLAGS, dir_fd=fd)
            os.close(fd)
            fd = child
        owner = os.fstat(fd).st_uid
        require(set(os.listdir(fd)) == FILES, "Ожидается ровно 67 файлов из export.sh")
        result = {}
        for name in sorted(FILES):
            info = os.stat(name, dir_fd=fd, follow_symlinks=False)
            require(stat.S_ISREG(info.st_mode) and info.st_nlink == 1 and info.st_uid == owner
                    and 0 < info.st_size <= LIMIT, f"Недопустимый файл {name}")
            flags = os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK | os.O_CLOEXEC
            with os.fdopen(os.open(name, flags, dir_fd=fd), "rb") as f:
                require(info == os.fstat(f.fileno()), f"Файл изменился при открытии {name}")
                data = f.read(LIMIT+1)
            require(len(data) == info.st_size, f"Изменён размер файла {name}")
            if name in FRAMES:
                validate_frame(data)
            result[name] = data
        require(len({digest(result[n]) for n in FRAMES}) == len(FRAMES), "В экспорте повторяются кадры")
        return result
    finally:
        os.close(fd)


def selected(data):
    """Resolve the single explicit Theme line in the stock Daemon group."""
    groups = list(re.finditer(rb"(?m)^[ \t]*\[([^\]\r\n]+)\][ \t]*\r?$", data))
    names = list(re.finditer(rb"(?m)^[ \t]*Theme[ \t]*=[ \t]*([A-Za-z0-9._-]+)[ \t]*\r?$", data))
    require(len(names) == 1 and len(re.findall(rb"(?m)^[ \t]*Theme[ \t]*=", data)) == 1,
            "Нужна одна явная запись Theme в plymouthd.conf")
    before = [m for m in groups if m.start() < names[0].start()]
    require(before and before[-1][1] == b"Daemon", "Theme должна быть в разделе Daemon")
    return names[0]


def choose(data, theme):
    match = selected(data)
    return data[:match.start(1)] + theme.encode() + data[match.end(1):]


class Deployment:
    def __init__(self, root):
        self.root = Path(root)
        require(self.root.is_absolute() and self.root == self.root.resolve(strict=True),
                "Нужен канонический корень")
        self.live = self.root == Path("/")
        self.uid = 0 if self.live else os.geteuid()
        self.config = self.root / CONFIG
        self.state = self.root / STATE
        self.active = self.state / "active.json"
        self.theme = self.root / THEMES / THEME

    def trusted(self, path, *, directory=False):
        """Refuse foreign ownership, writable ancestors, aliases and links."""
        here = self.root
        for part in path.relative_to(self.root).parts:
            here = here / part
            info = here.lstat()
            folder = directory or here != path
            kind = stat.S_ISDIR(info.st_mode) if folder else stat.S_ISREG(info.st_mode) and info.st_nlink == 1
            require(kind and info.st_uid == self.uid and not info.st_mode & 0o022,
                    f"Небезопасный путь или владелец {here}")
        return path

    def read(self, rel):
        return self.trusted(self.root / rel).read_bytes()

    def package(self, path):
        # Reconstruct the descriptor and prompt from trusted system files. No
        # executable, shell fragment or module path is imported from the user.
        data = read_export(path)
        folder = Path(THEMES) / STOCK
        template = self.read(folder / (STOCK + ".plymouth"))
        require(b"ModuleName=two-step" in template.splitlines(), "Нужна исходная тема CachyOS two-step")
        fields = {"Name":"Saiko T1", "Description":"Saiko T1 for CachyOS",
                  "ImageDir":"/" + THEMES + "/" + THEME,
                  "BackgroundStartColor":"0x202020", "BackgroundEndColor":"0x101010"}
        for key, value in fields.items():
            template, n = re.subn(rb"(?m)^" + key.encode() + rb"=.*$", f"{key}={value}".encode(), template)
            require(n == 1, "Изменился формат штатной темы")
        require(data["saikot1.plymouth"] == template, "Настройки отличаются от шаблона CachyOS")
        data["saikot1.plymouth"] = template
        for name in INPUTS:
            original = self.read(folder / name)
            require(data[name] == original, f"Не совпадает системный ресурс {name}")
            data[name] = original
        return data

    def inspect(self, *, restoring=False):
        require(b"ID=cachyos" in self.read("etc/os-release").splitlines(), "Поддерживается CachyOS")
        for file in (GENERATOR, LIST, SELECTOR, "/usr/bin/mkinitcpio", "/usr/bin/limine-entry-tool",
                     "/usr/bin/pacman", "/usr/lib/limine/limine-entry-tool", "/usr/lib/plymouth/two-step.so",
                     "/usr/lib/initcpio/install/plymouth", "/usr/share/libalpm/scripts/limine-mkinitcpio-install"):
            self.trusted(self.root / file.lstrip("/"))
        self.trusted(self.theme.parent, directory=True)
        if not restoring:
            require(b"splash" in (self.root/"proc/cmdline").read_bytes().split(), "Отсутствует параметр splash")
        hooks = self.read("etc/mkinitcpio.conf")
        require(re.search(rb"(?m)^HOOKS=\([^)]*\bplymouth\b", hooks), "В mkinitcpio нужен хук plymouth")
        config = self.read("etc/limine-entry-tool.conf") + b"\n" + self.read("etc/default/limine")
        for option, expected in ((b"ESP_PATH", b"/boot"), (b"ENABLE_UKI", b"no"), (b"BOOT_PATH", b"/boot")):
            matches = re.findall(rb"(?m)^" + option + rb"=([^#\r\n]+)", config)
            if option != b"BOOT_PATH" or matches:
                require(matches and matches[-1].strip().strip(b"\"'") == expected, "Нужен Limine с /boot без UKI")
        flags = re.findall(rb"(?m)^MKINITCPIO_FALLBACK=([^#\r\n]+)", config)
        self.fallback = flags[-1].strip().strip(b"\"'").decode() if flags else "no"
        machine = self.read("etc/machine-id").decode().strip()
        require(re.fullmatch("[0-9a-f]{32}", machine), "Не удалось определить machine-id")
        kernels = []
        modules = self.trusted(self.root/"usr/lib/modules", directory=True)
        for folder in sorted(modules.iterdir()):
            if (folder/"modules.builtin").is_file():
                self.trusted(folder/"modules.builtin")
                self.trusted(folder/"vmlinuz")
                name = self.trusted(folder/"pkgbase").read_text().strip()
                require(re.fullmatch("linux-cachyos(?:-[a-zA-Z0-9_-]+)?", name), "Неподдерживаемое ядро")
                kernels.append(name)
        require(kernels and len(set(kernels)) == len(kernels), "Не удалось однозначно определить ядра")
        current = selected(self.read(CONFIG))[1].decode()
        print(f"Plymouth • {current}   Limine • {', '.join(kernels)}")
        return machine, kernels

    def guard_boot(self, machine, kernels):
        # A previous interrupted rebuild can leave a missing or partial image.
        # Check existing paths before *any* recovery attempt, including retry.
        boot = self.trusted(self.root/"boot", directory=True)
        if self.live:
            mounts = Path("/proc/self/mounts").read_text().splitlines()
            require(any(line.split()[1:3] == ["/boot","vfat"] and "rw" in line.split()[3].split(",")
                        for line in mounts), "Нужен смонтированный для записи ESP /boot")
        self.trusted(boot/"limine.conf")
        self.trusted(boot/machine, directory=True)
        for name in kernels:
            directory = boot/machine/name
            if not os.path.lexists(directory):
                continue
            self.trusted(directory, directory=True)
            require(not os.path.lexists(directory/("initramfs-" + name)), "Старая структура Limine")
            for filename in ("vmlinuz", "initramfs", "initramfs-fallback"):
                image = directory / filename
                if os.path.lexists(image):
                    self.trusted(image)
        return boot

    def images(self, machine, kernels):
        boot = self.guard_boot(machine, kernels)
        config = (boot/"limine.conf").read_text()
        result = []
        for name in kernels:
            directory = self.trusted(boot/machine/name, directory=True)
            for filename in ("initramfs", "initramfs-fallback"):
                image = directory / filename
                if filename.endswith("fallback"):
                    enabled = self.fallback in ("yes", name)
                    require(os.path.lexists(image) == enabled,
                            f"Резервный образ {name} не соответствует MKINITCPIO_FALLBACK")
                    if not enabled:
                        continue
                require(self.trusted(image).stat().st_size > 0, "Пустой образ " + name)
                path = re.escape(f"/{machine}/{name}/{filename}")
                require(re.search(path + r"(?=[#\s]|$)", config), "Нет записи Limine для " + name)
                result.append(image)
        return result

    @contextmanager
    def locked(self, *, create=False):
        self.trusted(self.state.parent, directory=True)
        if create:
            self.state.mkdir(mode=0o700, exist_ok=True)
        require(os.path.lexists(self.state), "Нет установки Saiko T1 для Plymouth")
        self.trusted(self.state,directory=True)
        require(self.state.stat().st_mode & 0o077 == 0, "Каталог резервных копий должен иметь режим 0700")
        fd = os.open(self.state, DIR_FLAGS)
        try:
            fcntl.flock(fd, fcntl.LOCK_EX | fcntl.LOCK_NB)
            require(not os.path.lexists(self.root/"var/lib/pacman/db.lck"), "Сначала завершите обновление пакетов")
            yield
        finally:
            os.close(fd)

    def call(self, *args):
        require(self.live and os.geteuid() == 0, "Системные команды отключены в тестовом корне")
        # No inherited shell functions, utility overrides, plugin or library paths.
        return subprocess.run(args, cwd="/", check=True, umask=0o022,
                              stdout=None if args[0]==GENERATOR else subprocess.PIPE,
                              env={"PATH":"/usr/bin", "HOME":"/root", "LC_ALL":"C", "LANG":"C"}).stdout

    def check_images(self, system, theme):
        require(self.call(SELECTOR).strip() == theme.encode(), "Plymouth выбрал другую тему")
        required = {"etc/plymouth/plymouthd.conf","usr/lib/plymouth/two-step.so"}
        names = FILES if theme == THEME else INPUTS | {STOCK+".plymouth","throbber-00.png"}
        required.update(f"{THEMES}/{theme}/{name}" for name in names)
        for image in self.images(*system):
            listed = self.call(LIST, "--list", str(image)).decode(errors="replace").splitlines()
            contents = {entry.removeprefix("./").lstrip("/") for entry in listed}
            missing = required - contents
            require(not missing, f"{image.parent.name}/{image.name} не содержит {min(missing) if missing else ''}")
            print(f"Проверен {image.parent.name}/{image.name} • {theme}")

    def snapshot(self, images):
        files = [self.config, self.root/"boot/limine.conf", *images]
        needed = sum(f.stat().st_size for f in files) + 32*MIB
        require(shutil.disk_usage(self.state).free > needed, "Мало места для резервной копии в /var/lib")
        require(shutil.disk_usage(self.root/"boot").free > max(f.stat().st_size for f in images) + 16*MIB,
                "Недостаточно места в /boot для штатной пересборки")
        folder = Path(tempfile.mkdtemp(prefix="backup-", dir=self.state))
        for file in files:
            dest = folder/file.relative_to(self.root)
            dest.parent.mkdir(parents=True, mode=0o700, exist_ok=True)
            with file.open("rb") as src, dest.open("xb") as out:
                shutil.copyfileobj(src, out, length=MIB)
                out.flush()
                os.fsync(out.fileno())
                require(out.tell() == file.stat().st_size, f"Неполная резервная копия {file.name}")
            sync_dir(dest.parent)
        sync_dir(folder)
        print(f"Резервная копия {folder}", flush=True)
        return folder.name

    def save(self, record, phase):
        record["phase"] = phase
        atomic(self.active, json.dumps(record, sort_keys=True).encode()+b"\n")

    def record(self):
        record = json.loads(self.trusted(self.active).read_bytes())
        require(re.fullmatch(r"backup-[A-Za-z0-9_-]+",record["backup"]) and set(record["hashes"])==FILES,
                "Повреждена запись установки")
        original = self.trusted(self.state / record["backup"] / CONFIG).read_bytes()
        require(digest(original) == record["config"] and selected(original)[1] == STOCK.encode(),
                "Повреждена резервная копия plymouthd.conf")
        return record, original

    def check_theme(self, record):
        folder = self.trusted(self.theme, directory=True)
        require({f.name for f in folder.iterdir()} == FILES, "Изменён состав установленной темы")
        for name in FILES:
            require(digest(self.trusted(folder/name).read_bytes()) == record["hashes"][name],
                    f"Файл {name} изменён после установки")

    def set_config(self, expected, updated):
        require(self.read(CONFIG) == expected, "Настройки Plymouth изменены параллельно")
        atomic(self.config, updated, stat.S_IMODE(self.config.stat().st_mode))

    def restore(self, system):
        self.guard_boot(*system)
        record, original = self.record()
        current = self.read(CONFIG)
        require(selected(current)[1] in {THEME.encode(), STOCK.encode()}, "Выбрана другая тема Plymouth")
        self.trusted(self.theme.parent/STOCK/(STOCK+".plymouth"))
        if os.path.lexists(self.theme):
            self.check_theme(record)
        rebuild = record["phase"] != "installing" or selected(current)[1] == THEME.encode()
        self.save(record,"restoring")
        if selected(current)[1] == THEME.encode():
            # Preserve later changes to other [Daemon] keys on rollback.
            target = original if current == choose(original, THEME) else choose(current, STOCK)
            self.set_config(current, target)
        if rebuild:
            self.call(GENERATOR)
        self.check_images(system, STOCK)
        if os.path.lexists(self.theme):
            self.check_theme(record)
            retired = self.theme.with_name(".saikot1-retired-" + record["backup"])
            require(not os.path.lexists(retired), "Занято имя каталога отката")
            self.theme.rename(retired)
            for name in FILES:
                (retired/name).unlink()
            retired.rmdir()
            sync_dir(self.theme.parent)
        self.active.unlink()
        sync_dir(self.state)
        print("Восстановлена штатная тема CachyOS. Резервная копия сохранена.")

    def install(self, system, images, data):
        hashes = {name:digest(blob) for name, blob in data.items()}
        if os.path.lexists(self.active):
            record, _ = self.record()
            require(record["phase"] == "ready" and record["hashes"] == hashes,
                    "Перед заменой версии выполните restore")
            self.check_theme(record)
            self.check_images(system, THEME)
            return
        require(not os.path.lexists(self.theme), "Каталог темы уже занят, перезапись запрещена")
        original = self.read(CONFIG)
        require(selected(original)[1] == STOCK.encode(), "Для первой установки требуется cachyos-bootanimation")
        self.check_images(system, STOCK)
        backup = self.snapshot(images)
        record = dict(backup=backup, hashes=hashes, config=digest(original))
        self.save(record,"installing")
        try:
            with tempfile.TemporaryDirectory(dir=self.theme.parent, prefix=".saikot1-") as work:
                stage = Path(work)
                for name, content in data.items():
                    atomic(stage/name, content, 0o644)
                stage.chmod(0o755)
                require(not os.path.lexists(self.theme), "Конфликт имён при установке")
                stage.rename(self.theme)
                sync_dir(self.theme.parent)
            self.set_config(original, choose(original, THEME))
            self.save(record,"rebuilding")
            self.call(GENERATOR)
            self.check_theme(record)
            self.check_images(system, THEME)
            self.save(record,"ready")
        except (Exception, KeyboardInterrupt) as failure:
            print("Применение не завершилось. Возвращаю штатную тему.", file=sys.stderr)
            try:
                self.restore(system)
            except (Exception, KeyboardInterrupt) as error:
                raise Refuse(f"Откат не завершён ({error}). Не перезагружайтесь. Исправьте причину и повторите restore.") from failure
            raise Refuse(f"Установка отменена, возврат проверен. Причина — {failure}") from failure
        print("Тема ранней загрузки Saiko T1 установлена и проверена.")

    def run(self, action, package=None):
        if action != "plan" and self.live:
            require(os.geteuid() == 0 and sys.flags.isolated, "Для этой команды нужен явный запуск администратора с python3 -I")
        system = self.inspect(restoring=action == "restore")
        data = self.package(package) if package else None
        if action == "plan":
            print("Предварительная проверка завершена. ESP и образы проверяются при установке.")
            return
        self.guard_boot(*system)
        with self.locked(create=action == "install"):
            if action == "restore":
                # A failed generator may have left partial output. Let the
                # native Limine tools rebuild it before checking its contents.
                self.restore(system)
            elif action == "verify":
                record, _ = self.record()
                require(record["phase"] == "ready", "Установка не завершена. Выполните restore.")
                self.check_theme(record)
                self.check_images(system, THEME)
            elif action == "install":
                self.install(system, self.images(*system), data)


def main():
    parser = argparse.ArgumentParser(description="Ранняя загрузка Saiko T1 для CachyOS с Limine")
    sub = parser.add_subparsers(dest="action", required=True)
    sub.add_parser("plan").add_argument("package", nargs="?", type=Path)
    sub.add_parser("install").add_argument("package", type=Path)
    sub.add_parser("verify")
    sub.add_parser("restore")
    args = parser.parse_args()
    if args.action != "plan":
        os.umask(0o077)
        os.chdir("/")
        for sig in (signal.SIGHUP, signal.SIGTERM):
            signal.signal(sig, signal.default_int_handler)
    try:
        Deployment("/").run(args.action, getattr(args, "package", None))
    except (OSError, KeyError, TypeError, ValueError, zlib.error, subprocess.CalledProcessError, Refuse, KeyboardInterrupt) as error:
        print(f"Saiko T1 • {error}", file=sys.stderr)
        if args.action == "restore":
            print("Не перезагружайтесь до успешной проверки восстановления.", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
