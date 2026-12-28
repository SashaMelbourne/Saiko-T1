"""Report release targets without importing desktop or build dependencies."""
import os
import platform


def system():
    try:
        return platform.freedesktop_os_release()
    except (OSError, ValueError, AttributeError):
        return {}


def distribution_notice(*, check=False):
    info = system()
    distro = info.get("ID", "").lower()
    name = info.get("PRETTY_NAME") or info.get("NAME") or distro
    version = info.get("VERSION_ID")
    if (distro in {"cachyos", "arch"}
            or (distro == "fedora" and version == "45" and info.get("VARIANT_ID") == "kde")
            or (distro == "nixos" and version == "26.11")):
        return f"Detected {name}." if check else ""
    if distro == "ubuntu" and version == "26.04":
        desktops = os.environ.get("XDG_CURRENT_DESKTOP", "").lower().split(":")
        if "kde" in desktops:
            return f"Detected {name} with KDE Plasma (Kubuntu 26.04)." if check else ""
        return f"Detected {name}. Only Kubuntu 26.04 with KDE Plasma 6 is supported."
    if distro == "bazzite" and version == "45" and info.get("VARIANT") == "KDE":
        if os.getenv("SAIKOT1_BAZZITE_BUILD") == "1":
            return "Bazzite KDE 45. Temporary toolchain active." if check else ""
        return "Bazzite KDE 45. Use --bazzite --check to verify the temporary Fedora toolchain."
    reason = f"{name} is unsupported." if name else "Could not identify this Linux distribution."
    return f"{reason} See the installation guide for tested KDE Plasma 6 systems."


if __name__ == "__main__":
    print(distribution_notice())
