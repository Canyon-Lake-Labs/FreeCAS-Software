"""Default directory layout for drives C:, D:, E: (idempotent)."""
import os
import freecas as F

TREE = ["FREECAS\\SYSTEM", "FREECAS\\CONFIG", "FREECAS\\DRIVERS", "FREECAS\\SERVICES", "FREECAS\\BIN", "FREECAS\\LIB", "FREECAS\\LOGS",
        "PROGRAMS\\ACCESSORIES", "PROGRAMS\\SYSTEMTOOLS", "PROGRAMS\\DEVELOPMENT", "PROGRAMS\\INTERNET",
        "USERS\\ADMINISTRATOR\\DESKTOP", "USERS\\ADMINISTRATOR\\DOCUMENTS", "USERS\\ADMINISTRATOR\\DOWNLOADS",
        "USERS\\ADMINISTRATOR\\PICTURES", "USERS\\ADMINISTRATOR\\PROJECTS", "USERS\\USER\\DOCUMENTS", "TEMP", "RECYCLE"]


def ensure():
    for d in TREE:
        os.makedirs(F.resolve("C:\\" + d), exist_ok=True)
    for n in ("D:", "E:"):
        p = F.resolve(n + "\\")
        if p: os.makedirs(p, exist_ok=True)
    a = F.resolve("C:\\AUTOEXEC.BAT")
    if not os.path.exists(a): open(a, "w").write("@ECHO OFF\nECHO FreeCAS ready\n")
    return True
