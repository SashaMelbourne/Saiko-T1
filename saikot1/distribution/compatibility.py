"""Report release targets without importing desktop or build dependencies."""
import os
import platform

if __package__:
    from .language import ui
else:
    from language import ui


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
        return ui(f"Detected {name}.", f"Обнаружена система {name}.") if check else ""
    if distro == "ubuntu" and version == "26.04":
        desktops = os.environ.get("XDG_CURRENT_DESKTOP", "").lower().split(":")
        if "kde" in desktops:
            return ui(f"Detected {name} with KDE Plasma (Kubuntu 26.04).", f"Обнаружена система {name} с KDE Plasma (Kubuntu 26.04).") if check else ""
        return ui(f"Detected {name}. Only Kubuntu 26.04 with KDE Plasma 6 is supported.", f"Обнаружена система {name}. Поддерживается только Kubuntu 26.04 с KDE Plasma 6.")
    if distro == "bazzite" and version == "45" and info.get("VARIANT") == "KDE":
        if os.getenv("SAIKOT1_BAZZITE_BUILD") == "1":
            return ui("Bazzite KDE 45. Temporary toolchain active.", "Bazzite KDE 45. Используется временная среда сборки.") if check else ""
        return ui("Bazzite KDE 45. Use --bazzite --check to verify the temporary Fedora toolchain.", "Bazzite KDE 45. Запустите установщик с --bazzite --check для проверки временной среды сборки Fedora.")
    reason = ui(f"{name} is unsupported.", f"Система {name} не поддерживается.") if name else ui("Could not identify this Linux distribution.", "Не удалось определить дистрибутив Linux.")
    return ui(f"{reason} See the installation guide for tested KDE Plasma 6 systems.", f"{reason} Список проверенных систем с KDE Plasma 6 есть в руководстве по установке.")


if __name__ == "__main__":
    print(distribution_notice())
