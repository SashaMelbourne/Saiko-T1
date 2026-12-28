#!/bin/sh
# Runs only in the unprivileged graphical session. Never source user data.
if /usr/bin/python3 -I -B /usr/lib/saiko-t1-login/select_scene.py; then
    /usr/lib/saiko-t1-login/saikot1-greeter && exit 0
fi
exec /usr/lib/plasma-login-greeter
