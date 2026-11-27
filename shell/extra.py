"""More FreeCAS commands: TREE, FIND, MORE, SORT, ATTRIB, XCOPY, CHKDSK, SET..."""
import os, sys, shutil, fnmatch, time, random
import freecas as F

def lines_in(a):
    """Lines from piped stdin, or from the files named in a."""
    if F.STDIN is not None and not a:
        return F.STDIN.splitlines()
    out = []
    for x in a:
        r = F.resolve(x)
        if r and os.path.isfile(r):
            out += open(r, errors="replace").read().splitlines()
        else:
            F.err("File not found - " + x.upper())
    return out

def cmd_tree(a):
    start = F.resolve(a[0]) if a else F.cwd
    if not start or not os.path.isdir(start): return F.err("Invalid path")
    print("Folder PATH listing\nVolume serial number is CA5-0001\n" + F.dos_path(start))
    def walk(d, pre):
        subs = sorted((n for n in os.listdir(d) if os.path.isdir(os.path.join(d, n))), key=str.lower)
        for i, n in enumerate(subs):
            last = i == len(subs) - 1
            print(pre + ("\\---" if last else "+---") + n.upper())
            walk(os.path.join(d, n), pre + ("    " if last else "|   "))
    walk(start, "")

def cmd_find(a):
    ci = "/I" in [x.upper() for x in a]
    neg = "/V" in [x.upper() for x in a]
    cnt = "/C" in [x.upper() for x in a]
    rest = [x for x in a if not x.startswith("/")]
    if not rest: return F.err("FIND: Parameter format not correct")
    pat = rest[0].strip('"')
    hits = 0
    for l in lines_in(rest[1:]):
        m = (pat.lower() in l.lower()) if ci else (pat in l)
        if m != neg:
            hits += 1
            if not cnt: print(l)
    if cnt: print(hits)

def cmd_more(a):
    for i, l in enumerate(lines_in(a), 1):
        print(l)
        if i % 23 == 0 and sys.stdin.isatty():
            try: input("-- More --")
            except EOFError: return

def cmd_sort(a):
    for l in sorted(lines_in([x for x in a if not x.startswith("/")]), reverse="/R" in [x.upper() for x in a]):
        print(l)

def cmd_attrib(a):
    for x in a:
        r = F.resolve(x)
        if not r or not os.path.exists(r): F.err("File not found - " + x.upper()); continue
        ro = "R" if not os.access(r, os.W_OK) else " "
        print(f"{'A' if os.path.isfile(r) else ' '}    {ro}  {F.dos_path(r)}")

def cmd_xcopy(a):
    a = [x for x in a if not x.startswith("/")]
    if len(a) != 2: return F.err("Invalid number of parameters")
    s, d = F.resolve(a[0]), F.resolve(a[1])
    if not s or not d or not os.path.exists(s): return F.err("File not found - " + a[0].upper())
    if os.path.isdir(s): shutil.copytree(s, d, dirs_exist_ok=True)
    else: shutil.copy(s, d)
    print("Copy complete")

def cmd_chkdsk(a):
    du = shutil.disk_usage(F.ROOT)
    nf = nd = used = 0
    for dp, dn, fn in os.walk(F.ROOT):
        nd += len(dn); nf += len(fn); used += sum(os.path.getsize(os.path.join(dp, f)) for f in fn)
    print(f"\n{du.total:>16,} bytes total disk space\n{used:>16,} bytes in {nf} files\n{nd:>16,} bytes in {nd} directories\n{du.free:>16,} bytes available on disk\n")

def cmd_format(a): print("FORMAT is disabled on this system (volume is write-protected).")
def cmd_label(a): print("Volume label is FREECAS")
def cmd_where(a):
    for x in a:
        for d in F.ENV["PATH"].split(";"):
            r = F.resolve(d + "\\" + x)
            if r and os.path.exists(r): print(F.dos_path(r))
def cmd_set(a):
    if not a:
        for k in sorted(F.ENV): print(f"{k}={F.ENV[k]}")
    elif "=" in " ".join(a):
        k, v = " ".join(a).split("=", 1); F.ENV[k.strip().upper()] = v
    else: F.err("Environment variable not defined")
def cmd_path(a):
    if a: F.ENV["PATH"] = " ".join(a).replace("PATH=", "")
    else: print("PATH=" + F.ENV["PATH"])
def cmd_pause(a):
    try: input("Press ENTER to continue . . . ")
    except EOFError: pass
def cmd_sleep(a):
    time.sleep(min(float(a[0]) if a else 1, 10))
def cmd_whoami(a): print(F.ENV["USER"] + "@freecas")
def cmd_uname(a): print("FreeCAS 1.0 cas-x86 (Compute Architectural System)")
def cmd_fortune(a):
    print(random.choice(["Real programmers use COPY CON.", "640K ought to be enough for anybody.",
        "The cake is a CAS.", "Have you tried HELP?", "There is no place like C:\\.",
        "A tidy directory is a tidy mind."]))
def cmd_calc(a):
    expr = " ".join(a)
    if not expr or any(c not in "0123456789+-*/(). %" for c in expr): return F.err("Usage: CALC 2+2")
    try: print(eval(expr, {"__builtins__": {}}))
    except Exception: F.err("Syntax error")
def cmd_cal(a):
    import calendar; print(calendar.month(*(time.localtime()[:2])))
def cmd_uptime(a): print(open("/proc/uptime").read().split()[0] + " seconds")
def cmd_hex(a):
    r = F.resolve(a[0]) if a else None
    if not r or not os.path.isfile(r): return F.err("File not found")
    d = open(r, "rb").read(512)
    for i in range(0, len(d), 16):
        c = d[i:i+16]
        print(f"{i:08X}  {' '.join(f'{b:02X}' for b in c):<47}  {''.join(chr(b) if 32 <= b < 127 else '.' for b in c)}")

EXTRA = {"TREE": cmd_tree, "FIND": cmd_find, "MORE": cmd_more, "SORT": cmd_sort, "ATTRIB": cmd_attrib,
         "XCOPY": cmd_xcopy, "CHKDSK": cmd_chkdsk, "FORMAT": cmd_format, "LABEL": cmd_label,
         "WHERE": cmd_where, "SET": cmd_set, "PATH": cmd_path, "PAUSE": cmd_pause, "SLEEP": cmd_sleep,
         "WHOAMI": cmd_whoami, "UNAME": cmd_uname, "FORTUNE": cmd_fortune, "CALC": cmd_calc,
         "CAL": cmd_cal, "UPTIME": cmd_uptime, "HEX": cmd_hex}


def cmd_cas(a):
    try:
        import cas
        if a and a[0].upper() in ("/L", "/LIST"):
            print("Desktops:  DEFAULT  " + "  ".join(cas.desktop_files())); return
    except ImportError as e:
        F.err("CAS desktop unavailable: " + str(e)); return
    sys.stdout.flush()
    cas.main(a[0] if a else None)
    os.system("clear")

EXTRA["CAS"] = cmd_cas


def cmd_desk98(a):
    try:
        import desk98
    except ImportError as e:
        F.err("DESK98 unavailable: " + str(e)); return
    sys.stdout.flush()
    desk98.main()
    os.system("clear")

EXTRA["DESK98"] = cmd_desk98


def cmd_tui(a):
    try:
        import tui
    except ImportError as e:
        F.err("TUI unavailable: " + str(e)); return
    sys.stdout.flush()
    tui.run()

EXTRA["TUI"] = EXTRA["FCSHELL"] = cmd_tui


def cmd_guess(a):
    n, tries = random.randint(1, 100), 0
    print("I'm thinking of a number from 1 to 100.")
    while True:
        try: g = int(input("Guess? "))
        except ValueError: print("Numbers only."); continue
        except EOFError: return
        tries += 1
        if g == n: print("Got it in %d tries!" % tries); return
        print("Higher." if g < n else "Lower.")

def cmd_cmds(a):
    names = sorted(F.CMDS)
    for i in range(0, len(names), 6): print("  ".join(x.ljust(9) for x in names[i:i+6]))

EXTRA["GUESS"] = cmd_guess
EXTRA["CMDS"] = cmd_cmds


import tools
EXTRA.update(tools.TOOLS)
