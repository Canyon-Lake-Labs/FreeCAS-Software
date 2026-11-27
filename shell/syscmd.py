"""System, network and utility commands."""
import os, sys, time, socket, shutil, readline, difflib, fnmatch, platform
import freecas as F
import core, fcr

ALIASES = {}
DIRSTACK = []


def _up():
    s = int(time.time() - core.BOOT); return "%dd %02d:%02d:%02d" % (s // 86400, s % 86400 // 3600, s % 3600 // 60, s % 60)


def cmd_pushd(a):
    if not a: return F.err("Directory required")
    old = F.cwd; F.cmd_cd(a)
    if F.cwd != old: DIRSTACK.append(old)


def cmd_popd(a):
    if not DIRSTACK: return F.err("Directory stack empty")
    F.cwd = DIRSTACK.pop()


def cmd_fc(a):
    a = [x for x in a if not x.startswith("/")]
    if len(a) != 2: return F.err("Usage: FC file1 file2")
    p = [F.resolve(x) for x in a]
    if not all(p) or not all(os.path.isfile(x) for x in p): return F.err("FC: cannot find file")
    d = list(difflib.unified_diff(open(p[0], errors="replace").read().splitlines(), open(p[1], errors="replace").read().splitlines(),
                                  a[0].upper(), a[1].upper(), lineterm=""))
    print("\n".join(d) if d else "FC: no differences encountered")
    if d: F.OK = False


def cmd_systeminfo(a):
    du = shutil.disk_usage(F.ROOT)
    for k, v in (("Host Name", socket.gethostname().upper()), ("OS Name", "FreeCAS 1.0 (virtualized, Python %s)" % platform.python_version()),
                 ("Host kernel", platform.release()), ("System Up Time", _up()), ("Current User", core.USERS.current),
                 ("Processes", len(core.PROCS.t)), ("Services running", len(core.SVC.run)),
                 ("Drive C: free", "%d MB of %d MB" % (du.free >> 20, du.total >> 20)), ("Registry", F.dos_path(fcr._file()))):
        print("%-18s %s" % (k + ":", v))


def _meminfo():
    m = {}
    try:
        for l in open("/proc/meminfo"):
            k, v = l.split(":"); m[k] = int(v.split()[0])
    except OSError: pass
    return m


def cmd_mem(a):
    m = _meminfo()
    if not m: return F.err("Memory information unavailable")
    print("Host memory (container-visible):\n  Total %8d KB\n  Free  %8d KB\n  Avail %8d KB" % (m["MemTotal"], m["MemFree"], m.get("MemAvailable", 0)))


def cmd_free(a):
    m = _meminfo()
    if not m: return F.err("Memory information unavailable")
    t, f = m["MemTotal"], m.get("MemAvailable", m["MemFree"])
    print("total %d MB  used %d MB  available %d MB" % (t >> 10, (t - f) >> 10, f >> 10))


def cmd_tasklist(a):
    print("%-6s %-14s %-8s %-14s %s" % ("PID", "Image", "Kind", "User", "Uptime(s)"))
    for p in core.PROCS.list(): print("%-6d %-14s %-8s %-14s %d" % (p["pid"], p["name"], p["kind"], p["owner"], time.time() - p["started"]))


def cmd_taskkill(a):
    if not a: return F.err("Usage: TASKKILL pid|name")
    n = core.PROCS.kill(a[-1])
    print("Terminated %d process(es)" % n if n else "No killable process matches (system processes need ADMINISTRATOR and are protected)")
    if not n: F.OK = False


def cmd_process(a):
    v = (a[0].upper() if a else "LIST")
    if v == "LIST": return cmd_tasklist([])
    if v == "START" and len(a) > 1: return print("Started PID %d" % core.PROCS.start(a[1].upper(), "user"))
    if v == "KILL" and len(a) > 1: return cmd_taskkill(a[1:])
    F.err("Usage: PROCESS LIST | START name | KILL pid")


def cmd_services(a):
    v = a[0].upper() if a else "LIST"
    if v == "LIST":
        for n, d in core.SERVICE_DEFS.items(): print("%-12s %-9s %s" % (n, "RUNNING" if n in core.SVC.run else "stopped", d))
    elif v in ("START", "STOP") and len(a) > 1:
        if not core.USERS.is_admin(): return F.err("Access denied: administrator required")
        e = (core.SVC.start if v == "START" else core.SVC.stop)(a[1])
        print(e or "OK")
        if e: F.OK = False
    else: F.err("Usage: SERVICES [LIST | START name | STOP name]")


def cmd_drivers(a):
    d = F.resolve("C:\\FREECAS\\DRIVERS")
    print("Built-in drivers: console, null, vdisk (C: D: E:), display (Xvfb), net (container)")
    for f in sorted(os.listdir(d)): print("  file: " + f.upper())


def cmd_device(a):
    print("%-8s %-26s %-6s %s" % ("Name", "Description", "Type", "State"))
    for r in core.DEVICES:
        st = r[3]
        if r[0] in ("C:", "D:", "E:") and r[0][0] not in F.DRIVES: st = "dismounted"
        print("%-8s %-26s %-6s %s" % (r[0], r[1], r[2], st))


def cmd_hostname(a): print(fcr.get("Network\\Hostname", "FREECAS"))


def cmd_whoami(a): print("%s (%s)" % (core.USERS.current, core.USERS.role()))


def cmd_login(a):
    if not a: return F.err("Usage: LOGIN ADMINISTRATOR|USER")
    if core.USERS.login(a[0]): F.ENV["USER"] = core.USERS.current; print("Now %s" % core.USERS.current)
    else: F.err("Unknown account. Accounts: " + ", ".join(core.Users.ACCOUNTS))


def cmd_reboot(a):
    print("Rebooting FreeCAS..."); time.sleep(0.5)
    os.execv(sys.executable, [sys.executable] + sys.argv)


def cmd_shutdown(a):
    print("It is now safe to leave this session."); core.log("shutdown"); raise SystemExit


def cmd_history(a):
    for i in range(1, readline.get_current_history_length() + 1): print("%4d  %s" % (i, readline.get_history_item(i)))


def cmd_alias(a):
    if not a:
        for k, v in sorted(ALIASES.items()): print("%s=%s" % (k, v))
    elif "=" in " ".join(a):
        k, v = " ".join(a).split("=", 1); ALIASES[k.strip().upper()] = v.strip()
    else: F.err("Usage: ALIAS name=command")


def cmd_color(a):
    if not a: return print("\x1b[0m", end="")
    try: bg, fg = int(a[0][0], 16), int(a[0][1], 16)
    except (ValueError, IndexError): return F.err("Usage: COLOR bf  (two hex digits)")
    pal = [0, 4, 2, 6, 1, 5, 3, 7, 0, 4, 2, 6, 1, 5, 3, 7]
    print("\x1b[%d;%dm" % (40 + pal[bg], (90 if fg > 7 else 30) + pal[fg]), end="")


def cmd_title(a): print("\x1b]0;%s\x07" % " ".join(a), end="")


def cmd_mode(a): print("Status for device CON:\n  Columns: %d\n  Lines:   %d" % shutil.get_terminal_size())


def cmd_clear(a): F.cmd_cls([])


MAN = {"DIR": "List files. DIR [path] [/W]", "CD": "Change directory; also switches drive for D:\\ paths.",
       "FCL": "FCL [file]  Run an FCL program, or start the interactive REPL.", "FCLRUN": "FCLRUN file[.fcl|.fcb]",
       "FCLBUILD": "FCLBUILD file.fcl  Compile to .fcb bytecode.", "FCLDEBUG": "FCLDEBUG file [line...]  Step/break; V shows variables.",
       "FCPACK": "FCPACK BUILD dir out.fca | INSTALL f | REMOVE n | LIST | RUN n", "FCPROJECT": "FCPROJECT NEW|BUILD|RUN name",
       "SERVICES": "SERVICES [LIST|START n|STOP n]  (start/stop need ADMINISTRATOR)", "ALIAS": "ALIAS name=command"}


def cmd_man(a):
    if not a: return print("Topics: " + " ".join(sorted(MAN)))
    t = MAN.get(a[0].upper())
    print(t if t else "No manual entry for " + a[0].upper() + ". Try HELP.")
    if not t: F.OK = False


def cmd_search(a):
    if not a: return F.err("Usage: SEARCH pattern [path]")
    base = F.resolve(a[1]) if len(a) > 1 else F.cwd; n = 0
    for r, ds, fs in os.walk(base):
        for f in fs:
            if fnmatch.fnmatch(f.lower(), a[0].lower()): print(F.dos_path(os.path.join(r, f))); n += 1
    print("%d match(es)" % n)


def cmd_mount(a):
    if not a:
        for L, r in F.DRIVES.items(): print("%s: -> %s" % (L, "(host directory, hidden)" if True else r))
        return
    L = a[0][0].upper()
    if L not in "CDE": return F.err("Only C:, D:, E: exist in this build")
    F.DRIVES[L] = MOUNTS[L]; os.makedirs(F.DRIVES[L], exist_ok=True); print("Mounted %s:" % L)


def cmd_dismount(a):
    if not a: return F.err("Usage: DISMOUNT D:")
    L = a[0][0].upper()
    if L == "C": return F.err("Cannot dismount the system drive")
    if L not in F.DRIVES: return F.err("Drive not mounted")
    if F.drive_of(F.cwd)[0] == L: F.cwd = F.ROOT
    F.DRIVES.pop(L); print("Dismounted %s:" % L)


def cmd_taskview(a):
    cmd_tasklist([]); print(); cmd_free([])
    print("Events (last 5):")
    for t, n, d in core.EV.log[-5:]: print("  %s %s %s" % (time.strftime("%H:%M:%S", time.localtime(t)), n, d))


# ---- networking (real sockets; no raw ICMP in an unprivileged container)
def hosts():
    h = dict(fcr.get("Network\\Hosts", {}))
    return h


def _resolve(n):
    h = {k.lower(): v for k, v in hosts().items()}
    return h.get(n.lower()) or socket.gethostbyname(n)


def cmd_hosts(a):
    v = a[0].upper() if a else "LIST"
    if v == "LIST":
        for k, ip in hosts().items(): print("%-16s %s" % (ip, k))
    elif v == "ADD" and len(a) == 3:
        try: socket.inet_aton(a[2])
        except OSError: return F.err("Invalid IPv4 address")
        h = hosts(); h[a[1]] = a[2]; fcr.set("Network\\Hosts", h)
    elif v == "REMOVE" and len(a) == 2:
        h = hosts(); h.pop(a[1], None); fcr.set("Network\\Hosts", h)
    else: F.err("Usage: HOSTS [LIST | ADD name ip | REMOVE name]")


def cmd_nslookup(a):
    if not a: return F.err("Usage: NSLOOKUP name")
    try: print("Name: %s\nAddress: %s" % (a[0], _resolve(a[0])))
    except OSError as e: F.err("Can't resolve %s: %s" % (a[0], e))


def cmd_ping(a):
    """TCP-connect ping (port 443 then 80): measures connect latency. Not ICMP."""
    if not a: return F.err("Usage: PING host [port]")
    port = int(a[1]) if len(a) > 1 and a[1].isdigit() else None
    try: ip = _resolve(a[0])
    except OSError as e: return F.err("Ping request could not find host %s (%s)" % (a[0], e))
    print("Pinging %s [%s] using TCP connect (not ICMP):" % (a[0], ip)); ok = 0
    for _ in range(4):
        for p in ([port] if port else [443, 80]):
            t = time.time()
            try: socket.create_connection((ip, p), 2).close(); print("Reply from %s: port=%d time=%dms" % (ip, p, (time.time() - t) * 1000)); ok += 1; break
            except OSError: continue
        else: print("Request timed out.")
        time.sleep(0.3)
    print("%d of 4 replies" % ok)
    if not ok: F.OK = False


def cmd_ipconfig(a):
    try:
        s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); s.connect(("10.255.255.255", 1)); ip = s.getsockname()[0]; s.close()
    except OSError: ip = "127.0.0.1"
    print("FreeCAS IP Configuration\n  Hostname . . . : %s\n  IPv4 Address . : %s\n  Loopback . . . : 127.0.0.1" % (socket.gethostname(), ip))


def cmd_netstat(a):
    print("Proto  Local Address          State")
    n = 0
    try:
        for l in list(open("/proc/net/tcp"))[1:]:
            f = l.split(); ip, port = f[1].split(":"); st = {"0A": "LISTENING", "01": "ESTABLISHED"}.get(f[3])
            if st:
                addr = ".".join(str(int(ip[i:i + 2], 16)) for i in (6, 4, 2, 0)); print("TCP    %-21s %s" % ("%s:%d" % (addr, int(port, 16)), st)); n += 1
    except OSError: return F.err("netstat unavailable")
    print("%d connection(s)" % n)


def cmd_tracert(a):
    F.err("TRACERT needs raw ICMP/UDP TTL sockets, which the unprivileged container does not allow. Use PING or NSLOOKUP.")


def cmd_net(a):
    v = a[0].upper() if a else ""
    if v == "USER": [print(u, "-", r) for u, r in core.Users.ACCOUNTS.items()]
    elif v == "START": cmd_services(["START"] + a[1:])
    elif v == "STOP": cmd_services(["STOP"] + a[1:])
    elif v == "STATISTICS": cmd_netstat([])
    else: F.err("Usage: NET USER | START svc | STOP svc | STATISTICS")


def cmd_fcdiag(a):
    """Real self-checks; each line reflects an actual probe."""
    res = []
    def chk(n, f):
        try: r = f(); res.append((n, r is not False, "" if r in (True, None) else str(r)))
        except Exception as e: res.append((n, False, "%s: %s" % (type(e).__name__, e)))
    chk("Drive C: present", lambda: os.path.isdir(F.ROOT))
    chk("Default tree", lambda: [d for d in __import__("layout").TREE if not os.path.isdir(F.resolve("C:\\" + d))] == [] or "missing dirs")
    chk("Registry readable", lambda: isinstance(fcr.load(), dict))
    chk("Registry writable", lambda: (fcr.set("System\\LastDiag", time.strftime("%Y-%m-%d %H:%M:%S")), True)[1])
    chk("Services running", lambda: len(core.SVC.run) > 0 or "none")
    def fcl_t():
        import fcl, io
        o = io.StringIO(); fcl.run_source("LET x = 2 + 3\nPRINT x", "diag", o.write); return o.getvalue().strip() == "5" or "bad output"
    chk("FCL compile+run", fcl_t)
    chk("Sandbox escape blocked", lambda: F.resolve("..\\..\\..\\etc\\passwd") in (None,) or F.inside(F.resolve("..\\..\\..\\etc\\passwd")))
    chk("DNS (localhost)", lambda: _resolve("localhost") == "127.0.0.1")
    for n, ok, m in res: print("%-26s %s %s" % (n, "PASS" if ok else "FAIL", m))
    print("%d/%d checks passed" % (sum(o for _, o, _ in res), len(res)))
    if not all(o for _, o, _ in res): F.OK = False


MOUNTS = dict(F.DRIVES)
SYS = {"PUSHD": cmd_pushd, "POPD": cmd_popd, "FC": cmd_fc, "SYSTEMINFO": cmd_systeminfo, "MEM": cmd_mem, "FREE": cmd_free,
       "TASKLIST": cmd_tasklist, "TASKKILL": cmd_taskkill, "PROCESS": cmd_process, "SERVICES": cmd_services, "DRIVERS": cmd_drivers,
       "DEVICE": cmd_device, "HOSTNAME": cmd_hostname, "WHOAMI": cmd_whoami, "LOGIN": cmd_login, "REBOOT": cmd_reboot,
       "SHUTDOWN": cmd_shutdown, "HISTORY": cmd_history, "ALIAS": cmd_alias, "COLOR": cmd_color, "TITLE": cmd_title, "MODE": cmd_mode,
       "CLEAR": cmd_clear, "MAN": cmd_man, "SEARCH": cmd_search, "MOUNT": cmd_mount, "DISMOUNT": cmd_dismount, "TASKVIEW": cmd_taskview,
       "HOSTS": cmd_hosts, "NSLOOKUP": cmd_nslookup, "PING": cmd_ping, "IPCONFIG": cmd_ipconfig, "NETSTAT": cmd_netstat,
       "TRACERT": cmd_tracert, "NET": cmd_net, "FCDIAG": cmd_fcdiag}
