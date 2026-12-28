"""Private, offline fixture for the stock applets that need a real Plasma host."""
from pathlib import Path
import os
import subprocess
import time

if os.environ.get("WAYLAND_DISPLAY") != "saikot1-shell-test" or os.environ.get("XDG_RUNTIME_DIR") != "/test/run":
    raise RuntimeError("Only run inside the shell audit sandbox")


def panels():
    address = ["qdbus6", "org.kde.ActivityManager", "/ActivityManager/Activities"]
    current = subprocess.check_output([*address, "CurrentActivity"], text=True).strip()
    subprocess.run([*address, "SetActivityName", current, "Макеты"], check=True)
    subprocess.run([*address, "AddActivity", "Проекты"], check=True)
    layout = f"""[Containments][1]
activityId={current}
formfactor=0
lastScreen=0
location=0
plugin=org.kde.desktopcontainment
wallpaperplugin=org.kde.color
ItemGeometriesHorizontal=Applet-4:90,54,208,208,0;

[Containments][1][Applets][4]
plugin=org.kde.plasma.analogclock

[Containments][1][Wallpaper][org.kde.color][General]
Color=#527388

"""
    for panel, location, names in (
        (2, 3, "activitybar activitypager taskmanager panelspacer kimpanel keyboardlayout weather clipboard icon"),
        (3, 4, "kickoff pager icontasks marginsseparator systemtray digitalclock showdesktop"),
    ):
        widgets = dict(enumerate(names.split(), start=panel * 10))
        key = f"[Containments][{panel}]"
        layout += f"""{key}
activityId=
formfactor=2
lastScreen=0
location={location}
plugin=org.kde.panel

{key}[General]
AppletOrder={';'.join(map(str, widgets))}

"""
        for number, name in widgets.items():
            item = key + f"[Applets][{number}]"
            layout += f"{item}\nplugin=org.kde.plasma.{name}\n\n"
            if name in ("taskmanager", "icontasks", "icon"):
                layout += item + "[Configuration][General]\n"
                if name == "icon":
                    layout += "url=file:///test/home/Desktop/Проекты\n\n"
                else:
                    pins = ["dolphin", "kate", "konsole"]
                    layout += "launchers=" + ",".join(f"applications:org.kde.{app}.desktop" for app in pins) + "\n\n"
    Path("/test/conf/plasma-org.kde.plasma.desktop-appletsrc").write_text(layout)


def input_method():
    import dbus.service
    from dbus.mainloop.glib import DBusGMainLoop
    DBusGMainLoop(set_as_default=True)
    interface = "org.kde.kimpanel.inputmethod"

    class Input(dbus.service.Object):
        @dbus.service.signal(interface, signature="as")
        def RegisterProperties(self, properties):
            pass

        @dbus.service.signal(interface, signature="b")
        def Enable(self, value):
            pass

    service = dbus.service.BusName(interface, dbus.SessionBus(), do_not_queue=True)
    obj = Input(service, "/kimpanel")
    obj.RegisterProperties(["/IMPanel/IM:Язык:input-keyboard:Язык ввода",
                            "/IMPanel/Mode:Режим:input-mouse:Режим ввода"])
    obj.Enable(True)
    time.sleep(10)  # Keep the mock alive while the shell paints the two icons.


if __name__ == "__main__":
    import sys
    {"panels": panels, "input": input_method}[sys.argv[1]]()
