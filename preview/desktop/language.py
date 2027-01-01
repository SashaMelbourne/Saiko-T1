"""Use the message locale for all Saiko T1 installer and update messages."""
import os
import re


def russian():
    locale = os.getenv("LC_ALL") or os.getenv("LC_MESSAGES") or os.getenv("LANG") or "C"
    return bool(re.match(r"^ru(?:[_.@-]|$)", locale, re.IGNORECASE))


def ui(english, russian_text):
    return russian_text if russian() else english
