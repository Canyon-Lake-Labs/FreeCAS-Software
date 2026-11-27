#!/usr/bin/env python3
"""FreeCAS - Compute Architectural System. A DOS-style command shell (proprietary)."""
import os, sys, shutil, time, readline, fnmatch, datetime, io
sys.modules.setdefault("freecas", sys.modules[__name__])
ENV = {"PATH": "C:\\;C:\\GAMES", "COMSPEC": "C:\\FREECAS.COM", "OS": "FreeCAS", "USER": "GUEST"}
STDIN = None  # text piped into the next command, if any

VERSION = "FreeCAS [Version 1.0]"
ROOT = os.environ.get("FREECAS_ROOT", os.path.expanduser("~/freecas/drive"))
ROOT = os.path.realpath(ROOT)
DRIVES = {"C": ROOT,
          "D": os.path.realpath(os.environ.get("FREECAS_ROOT_D", os.path.join(os.path.dirname(ROOT), "drive_d"))),
          "E": os.path.realpath(os.environ.get("FREECAS_ROOT_E", os.path.join(os.path.dirname(ROOT), "drive_e")))}
LASTCWD = {}
cwd = ROOT  # real path, always inside one of DRIVES
prompt_fmt = "$P$G"
echo_on = True

def drive_of(real):
    for L, r in DRIVES.items():
        if real == r or real.startswith(r + os.sep): return L, r
    return "C", ROOT

def dos_path(real):
    L, r = drive_of(real)
    rel = os.path.relpath(real, r)
    return L + ":\\" + ("" if rel == "." else rel.replace("/", "\\").upper())

def resolve(p):
    """DOS path -> real path confined to ROOT (case-insensitive), or None."""
    p = p.replace("\\", "/")
    root = drive_of(cwd)[1]
    base = cwd
    if len(p) >= 2 and p[1] == ":":
        root = DRIVES.get(p[0].upper())
        if root is None or not os.path.isdir(root):
            return None
        if not (cwd == root or cwd.startswith(root + os.sep)):
            base = root
        p = p[2:]
    cur = root if p.startswith("/") else base
    for seg in p.split("/"):
        if seg in ("", "."):
            continue
        if seg == "..":
            if cur != root:
                cur = os.path.dirname(cur)
            continue
        if os.path.isdir(cur):
            seg = next((n for n in os.listdir(cur) if n.lower() == seg.lower()), seg)
        cur = os.path.join(cur, seg)
    cur = os.path.realpath(cur)
    return cur if inside(cur) else None

def inside(real):
    return any(real == r or real.startswith(r + os.sep) for r in DRIVES.values())

OK = True  # success flag of the last command (drives && and ||)

def err(msg):
    global OK
    OK = False
    print(msg)

def banner():
    print(VERSION)
    print("(C) Copyright Canyon Lake Labs 2026. All rights reserved.")
    print()

def fmt_dir_entry(name, real):
    st = os.stat(real)
    t = datetime.datetime.fromtimestamp(st.st_mtime).strftime("%m-%d-%y  %I:%M%p").lower()
    base, ext = os.path.splitext(name)
    if os.path.isdir(real):
        return f"{base.upper():<8} {'':<3}  {'<DIR>':>10}  {t}"
    return f"{base.upper()[:8]:<8} {ext[1:].upper()[:3]:<3}  {st.st_size:>10,}  {t}"

def cmd_dir(a):
    pat = next((x for x in a if not x.startswith("/")), ".")
    real = resolve(pat)
    if real is None:
        return err("Invalid drive specification")
    if os.path.isdir(real):
        d, names = real, sorted(os.listdir(real), key=str.lower)
    else:
        d = os.path.dirname(real)
        names = sorted(n for n in os.listdir(d) if fnmatch.fnmatch(n.lower(), os.path.basename(real).lower()))
        if not names:
            return err("File not found")
    print(f"\n Volume in drive {drive_of(d)[0]} is FREECAS\n Directory of {dos_path(d)}\n")
    nf = nd = tot = 0
    for n in names:
        r = os.path.join(d, n)
        print(fmt_dir_entry(n, r))
        if os.path.isdir(r): nd += 1
        else: nf += 1; tot += os.path.getsize(r)
    free = shutil.disk_usage(ROOT).free
    print(f"{nf:>10} file(s) {tot:>14,} bytes\n{nd:>10} dir(s)  {free:>14,} bytes free\n")

def cmd_cd(a):
    global cwd
    if not a: return print(dos_path(cwd))
    real = resolve(" ".join(a))
    if real is None or not os.path.isdir(real):
        return err("Invalid directory")
    LASTCWD[drive_of(cwd)[0]] = cwd
    cwd = real

def cmd_md(a):
    for x in a:
        r = resolve(x)
        if r is None or os.path.exists(r): err("Unable to create directory"); continue
        try: os.makedirs(r)
        except OSError: err("Unable to create directory")

def cmd_rd(a):
    for x in a:
        r = resolve(x)
        if r is None or r in DRIVES.values() or not os.path.isdir(r): err("Invalid path, not directory,"); continue
        try: os.rmdir(r)
        except OSError: err("or directory not empty")

def cmd_type(a):
    for x in a:
        r = resolve(x)
        if r is None or not os.path.isfile(r): err("File not found - " + x.upper()); continue
        with open(r, errors="replace") as f: sys.stdout.write(f.read())
        print()

def cmd_del(a):
    for x in a:
        r = resolve(x)
        if r is None: err("Invalid path"); continue
        d = os.path.dirname(r); hits = [n for n in os.listdir(d) if fnmatch.fnmatch(n.lower(), os.path.basename(r).lower())] if not os.path.isdir(r) else []
        if not hits: err("File not found"); continue
        for n in hits:
            if os.path.isfile(os.path.join(d, n)): os.remove(os.path.join(d, n))

def cmd_copy(a):
    if len(a) != 2: return err("Required parameter missing")
    s, d = resolve(a[0]), resolve(a[1])
    if s is None or d is None or not os.path.isfile(s): return err("File not found - " + a[0].upper())
    if os.path.isdir(d): d = os.path.join(d, os.path.basename(s))
    shutil.copyfile(s, d); print("        1 file(s) copied")

def cmd_ren(a):
    if len(a) != 2: return err("Required parameter missing")
    s = resolve(a[0]); d = os.path.join(os.path.dirname(s), a[1]) if s else None
    if not s or not os.path.exists(s) or not inside(os.path.realpath(d)): return err("Duplicate file name or file not found")
    os.rename(s, d)

def cmd_move(a):
    if len(a) != 2: return err("Required parameter missing")
    s, d = resolve(a[0]), resolve(a[1])
    if s is None or d is None or not os.path.exists(s): return err("File not found")
    if os.path.isdir(d): d = os.path.join(d, os.path.basename(s))
    shutil.move(s, d)

def cmd_ver(a): print("\n" + VERSION + "\n")
def cmd_date(a): print("Current date is", datetime.date.today().strftime("%a %m-%d-%Y"))
def cmd_time(a): print("Current time is", datetime.datetime.now().strftime("%H:%M:%S.%f")[:-4])
def cmd_vol(a): print(" Volume in drive C is FREECAS\n Volume Serial Number is CA5-0001")
def cmd_echo(a):
    global echo_on
    if not a: print("ECHO is", "on" if echo_on else "off")
    elif a[0].lower() == "off": echo_on = False
    elif a[0].lower() == "on": echo_on = True
    else: print(" ".join(a))
def cmd_cls(a): sys.stdout.write("\033[2J\033[H"); sys.stdout.flush()
def cmd_mem(a):
    m = {l.split(":")[0]: int(l.split()[1]) for l in open("/proc/meminfo")}
    print(f"\n{m['MemTotal']*1024:>12,} bytes total memory\n{m['MemAvailable']*1024:>12,} bytes free\n")
def cmd_prompt(a):
    global prompt_fmt
    prompt_fmt = " ".join(a) or "$P$G"
def cmd_exit(a): sys.exit(0)
def cmd_help(a):
    print("\nFreeCAS commands:")
    names = sorted(k for k in CMDS if k not in ("CHDIR", "MKDIR", "RMDIR", "DEL", "RENAME", "QUIT"))
    for i in range(0, len(names), 6): print("  " + "  ".join(f"{n:<8}" for n in names[i:i+6]))
    print()

CMDS = {"DIR": cmd_dir, "CD": cmd_cd, "CHDIR": cmd_cd, "MD": cmd_md, "MKDIR": cmd_md, "RD": cmd_rd,
        "RMDIR": cmd_rd, "TYPE": cmd_type, "DEL": cmd_del, "ERASE": cmd_del, "COPY": cmd_copy,
        "REN": cmd_ren, "RENAME": cmd_ren, "MOVE": cmd_move, "VER": cmd_ver, "DATE": cmd_date,
        "TIME": cmd_time, "VOL": cmd_vol, "ECHO": cmd_echo, "CLS": cmd_cls, "MEM": cmd_mem,
        "PROMPT": cmd_prompt, "EXIT": cmd_exit, "QUIT": cmd_exit, "HELP": cmd_help}

def prompt_text():
    s = prompt_fmt
    for k, v in (("$P", dos_path(cwd)), ("$G", ">"), ("$L", "<"), ("$D", str(datetime.date.today())),
                 ("$T", datetime.datetime.now().strftime("%H:%M:%S")), ("$_", "\n"), ("$$", "$")):
        s = s.replace(k, v).replace(k.lower(), v)
    return s

def expand(line, params=()):
    for i, p in enumerate(params, 1):
        line = line.replace("%" + str(i), p)
    parts = line.split("%")
    if len(parts) >= 3:
        out = parts[0]
        for i in range(1, len(parts)):
            if i % 2 == 1 and parts[i].upper() in ENV: out += ENV[parts[i].upper()]
            elif i % 2 == 1 and i < len(parts) - 1: out += "%" + parts[i]
            else: out += parts[i] if i % 2 == 0 else "%" + parts[i]
        line = out
    return line

def split_chain(line):
    """Split on & && || outside double quotes -> [(segment, operator-before-it)]."""
    out, cur, op, q, i = [], "", "&", False, 0
    while i < len(line):
        c = line[i]
        if c == '"': q = not q
        if not q and line[i:i+2] in ("&&", "||"):
            out.append((cur, op)); op = line[i:i+2]; cur = ""; i += 2; continue
        if not q and c == "&":
            out.append((cur, op)); op = "&"; cur = ""; i += 1; continue
        cur += c; i += 1
    out.append((cur, op)); return out

def run_line(line, depth=0, params=()):
    """Run one line with command chaining: a & b, a && b (only if a ok), a || b (only if a failed)."""
    global OK
    line = expand(line.strip(), params)
    if not line or line.upper().startswith("REM ") or line.startswith("::") or line.startswith(":"):
        return
    OK = True
    for seg, op in split_chain(line):
        if (op == "&&" and not OK) or (op == "||" and OK): continue
        OK = True
        run_pipeline(seg, depth, params)

def run_pipeline(line, depth=0, params=()):
    """Pipes, > / >> output redirection and < input redirection around run_simple."""
    line = line.strip()
    if not line: return
    global STDIN
    stages = [s for s in line.split("|")]
    saved_in = STDIN
    try:
        for i, st in enumerate(stages):
            last = i == len(stages) - 1
            target = None; mode = "w"
            if "<" in st:
                st, src = st.split("<", 1); src = src.strip(); rp = resolve(src)
                if rp is None or not os.path.isfile(rp): err("File not found - " + src.upper()); continue
                STDIN = open(rp, errors="replace").read()
            for op in (">>", ">"):
                if op in st:
                    st, target = st.split(op, 1); target = target.strip(); mode = "a" if op == ">>" else "w"
                    break
            if last and target is None:
                run_simple(st, depth, params)
                continue
            old = sys.stdout; buf = io.StringIO(); sys.stdout = buf
            try: run_simple(st, depth, params)
            finally: sys.stdout = old
            if last:
                r = resolve(target)
                if r is None: err("Invalid path")
                else:
                    with open(r, mode) as f: f.write(buf.getvalue())
            else:
                STDIN = buf.getvalue()
    finally:
        STDIN = saved_in

def run_batch(path, args, depth):
    lines = open(path, errors="replace").read().splitlines()
    labels = {l.strip()[1:].split()[0].lower(): i for i, l in enumerate(lines) if l.strip().startswith(":") and not l.strip().startswith("::")}
    i = 0
    while i < len(lines):
        l = lines[i].strip(); i += 1
        u = l.lstrip("@").strip(); up = u.upper()
        if up.startswith("GOTO "):
            t = u.split()[1].lstrip(":").lower()
            if t == "eof": return
            if t in labels: i = labels[t] + 1
            else: err("Label not found - " + t.upper()); return
        elif up.startswith("IF "):
            m = u[3:]
            neg = m.upper().startswith("NOT "); m = m[4:] if neg else m
            ok = False
            if m.upper().startswith("EXIST "):
                f, _, rest = m[6:].partition(" "); r = resolve(f); ok = bool(r and os.path.exists(r))
            elif "==" in m:
                lhs, _, rest = m.partition("=="); rhs, _, rest = rest.strip().partition(" ")
                ok = lhs.strip().strip('"') == rhs.strip('"')
            else: continue
            if ok != neg: run_line(rest.strip(), depth + 1, args)
            # a GOTO inside IF
            if ok != neg and rest.strip().upper().startswith("GOTO "):
                t = rest.split()[1].lstrip(":").lower()
                if t == "eof": return
                if t in labels: i = labels[t] + 1
        elif up.startswith("FOR %%") or up.startswith("FOR %"):
            try:
                var = u.split()[1].lstrip("%"); items = u[u.index("(") + 1:u.index(")")].split()
                body = u[u.index(" DO ") + 4:] if " DO " in u else u[u.upper().index(" DO ") + 4:]
                for it in items: run_line(body.replace("%%" + var, it).replace("%" + var, it), depth + 1, args)
            except ValueError: err("Syntax error")
        elif up.startswith("CALL "):
            run_line(u[5:], depth + 1, args)
        else:
            run_line(l, depth + 1, args)

def ALIASES_REF():
    m = sys.modules.get('syscmd')
    return m.ALIASES if m else {}

WRITERS = {'MD','MKDIR','RD','RMDIR','DEL','ERASE','COPY','XCOPY','MOVE','REN','RENAME','ATTRIB','FORMAT','LABEL','FCPACK','TOUCH'}

def run_simple(line, depth=0, params=()):
    line = line.strip()
    if not line: return
    if line.startswith("@"): line = line[1:].strip()
    parts = line.split()
    name, args = parts[0], parts[1:]
    if name.upper() in ALIASES_REF():
        return run_line(ALIASES_REF()[name.upper()] + " " + " ".join(args), depth + 1, params) if depth < 8 else err("Alias loop")
    if len(name) == 2 and name[1] == ":" and not args:
        global cwd
        r = DRIVES.get(name[0].upper())
        if r is None or not os.path.isdir(r): err("Invalid drive specification")
        elif not (cwd == r or cwd.startswith(r + os.sep)):
            LASTCWD[drive_of(cwd)[0]] = cwd; cwd = LASTCWD.get(name[0].upper(), r)
        return
    cmd = CMDS.get(name.upper())
    if cmd:
        if name.upper() in WRITERS:
            import core
            for x in args:
                p = None if x.startswith("/") else resolve(x)
                if p and not core.USERS.can_write(p):
                    return err("Access denied: " + x.upper() + " (standard users cannot modify C:\\FREECAS)")
        try: cmd(args)
        except SystemExit: raise
        except Exception as e: err(f"Error: {e}")
        return
    if depth < 8:
        dirs = [""] + [d for d in ENV["PATH"].split(";") if d]
        for d in dirs:
            for ext in ("", ".bat"):
                cand = resolve((d + "\\" if d else "") + name + ext)
                if cand and os.path.isfile(cand) and cand.lower().endswith(".bat"):
                    return run_batch(cand, args, depth)
    err("Bad command or file name")

def main():
    import extra
    CMDS.update(extra.EXTRA)
    import core
    boot_lines = core.boot()
    global cwd
    if os.path.isdir(os.path.join(ROOT, 'FREECAS')): cwd = os.path.join(ROOT, 'FREECAS')
    cmd_cls([])
    banner()
    for l in boot_lines: print(l)
    print()
    auto = resolve("AUTOEXEC.BAT")
    if auto and os.path.isfile(auto): run_line("AUTOEXEC.BAT")
    while True:
        try:
            line = input(prompt_text() if echo_on else "")
        except EOFError:
            return
        except KeyboardInterrupt:
            print("^C"); continue
        try: run_line(line)
        except SystemExit: return

if __name__ == "__main__":
    main()
