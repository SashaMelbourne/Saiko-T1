"""Report the installer target without importing any desktop dependencies."""
import platform


def distribution_notice(*, check=False):
    try:
        info = platform.freedesktop_os_release()
    except (OSError, ValueError, AttributeError):
        info = {}
    distro = info.get("ID", "").lower()
    name = info.get("PRETTY_NAME") or info.get("NAME") or distro
    if distro in {"cachyos", "arch"}:
        return f"Detected {name}." if check else ""
    reason = f"{name} is unsupported." if name else "Could not identify this Linux distribution."
    return f"{reason} Saiko T1 targets CachyOS and Arch Linux. Installation may fail even if all dependencies are present."


if __name__ == "__main__":
    print(distribution_notice())
