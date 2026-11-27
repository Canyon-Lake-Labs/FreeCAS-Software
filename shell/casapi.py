"""CAS SDK - the stable API for user-written CAS apps and desktops.

Apps live in C:\\CAS\\APPS\\*.PY and define:   NAME = "My App"   def main(desk): ...
Desktops live in C:\\CAS\\DESKTOPS\\*.PY and define:   NAME = "My Desktop"   def build(desk): ...
See C:\\DOCS\\CASSDK.TXT for the reference.
"""
import os, time, random, tkinter as tk
import freecas as F
from cas import Win, button, sunken, GRAY, WHITE, BLACK, NAVY, TEAL, DARK, FONT, BOLD, MONO

__all__ = ["tk", "Win", "button", "sunken", "GRAY", "WHITE", "BLACK", "NAVY", "TEAL", "DARK", "FONT", "BOLD",
           "MONO", "ROOT", "path", "read", "write", "listdir", "message", "ask", "launch", "apps", "icon"]

ROOT = F.ROOT


def path(p):
    """Resolve a DOS-style path (C:\\DIR\\FILE) to a real file path inside the drive, or raise."""
    r = F.resolve(p)
    if r is None:
        raise ValueError("path outside drive: " + p)
    return r


def read(p):
    return open(path(p), errors="replace").read()


def write(p, text):
    open(path(p), "w").write(text)


def listdir(p="C:\\"):
    return sorted(os.listdir(path(p)), key=str.lower)


def message(desk, text, title="Message"):
    w = Win(desk, title, 240, 160, 300, 110)
    tk.Label(w.body, text=text, bg=GRAY, font=FONT, wraplength=270).pack(pady=10)
    button(w.body, "OK", w.close, width=8).pack()
    return w


def ask(desk, prompt, callback, title="Input"):
    """Show a text box; callback(text) is called when OK is pressed."""
    w = Win(desk, title, 240, 160, 300, 120)
    tk.Label(w.body, text=prompt, bg=GRAY, font=FONT).pack(pady=4)
    e = tk.Entry(w.body, font=MONO); e.pack(padx=8, fill="x"); e.focus_set()
    def ok():
        v = e.get(); w.close(); callback(v)
    button(w.body, "OK", ok, width=8).pack(pady=6)
    e.bind("<Return>", lambda ev: ok())


def apps(desk):
    return desk.apps


def launch(desk, name):
    desk.launch(name)


def icon(parent, text, command, bg=WHITE):
    """Draw a clickable desktop icon (double-click)."""
    c = tk.Frame(parent, bg=bg)
    ic = tk.Label(c, text=text[:1], bg=NAVY, fg=WHITE, width=3, font=("Helvetica", 14, "bold")); ic.pack()
    lb = tk.Label(c, text=text, bg=bg, font=("Helvetica", 8), wraplength=64); lb.pack()
    for wd in (ic, lb):
        wd.bind("<Double-Button-1>", lambda e: command())
    return c
