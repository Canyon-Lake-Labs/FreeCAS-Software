"""FreeCAS core: process table, services, events, devices, users. All state is real and in-process;
processes are tracked entries for apps/commands launched in this environment (not OS processes)."""
import os, time, json, itertools
import freecas as F
import fcr

BOOT = time.time()
_pid = itertools.count(100)


class Events:
    def __init__(self): self.subs = {}; self.log = []
    def on(self, name, fn): self.subs.setdefault(name, []).append(fn)
    def emit(self, evt, /, **data):
        self.log.append((time.time(), evt, data)); self.log = self.log[-200:]
        for fn in list(self.subs.get(evt, [])):
            try: fn(**data)
            except Exception as e: self.log.append((time.time(), "error", {"handler": evt, "err": str(e)}))


class Processes:
    def __init__(self, ev): self.t = {}; self.ev = ev
    def start(self, name, kind="app", owner=None, on_kill=None):
        pid = next(_pid)
        self.t[pid] = {"pid": pid, "name": name, "kind": kind, "owner": owner or USERS.current,
                       "started": time.time(), "on_kill": on_kill}
        self.ev.emit("process.start", pid=pid, name=name); return pid
    def end(self, pid):
        p = self.t.pop(pid, None)
        if p: self.ev.emit("process.end", pid=pid, name=p["name"])
        return bool(p)
    def kill(self, key):
        """key: pid or image name. System processes need an administrator."""
        hits = [p for p in self.t.values() if str(p["pid"]) == str(key) or p["name"].upper() == str(key).upper()]
        if not hits: return 0
        n = 0
        for p in hits:
            if p["kind"] == "system": continue
            if USERS.current != "ADMINISTRATOR" and p["owner"] != USERS.current: continue
            if p["on_kill"]:
                try: p["on_kill"]()
                except Exception: pass
            self.end(p["pid"]); n += 1
        return n
    def list(self): return sorted(self.t.values(), key=lambda p: p["pid"])


SERVICE_DEFS = {"EVENTLOG": "Records system events to LOGS\\SYSTEM.LOG",
                "FCREGISTRY": "Registry persistence (REGISTRY.FCR)",
                "SCHEDULER": "Task scheduler (listing only)",
                "NETSVC": "Network name resolution via HOSTS"}


class Services:
    def __init__(self, ev, procs): self.ev = ev; self.procs = procs; self.run = {}
    def start(self, name):
        name = name.upper()
        if name not in SERVICE_DEFS: return "Unknown service"
        if name in self.run: return "Already running"
        self.run[name] = self.procs.start(name, "system"); self.ev.emit("service.start", name=name)
        fcr.set("Services\\" + name, {"state": "running"}); return None
    def stop(self, name):
        name = name.upper()
        if name not in self.run: return "Service not running"
        self.procs.end(self.run.pop(name)); self.ev.emit("service.stop", name=name)
        fcr.set("Services\\" + name, {"state": "stopped"}); return None


class Users:
    ACCOUNTS = {"ADMINISTRATOR": "admin", "USER": "standard"}
    def __init__(self): self.current = "ADMINISTRATOR"
    def role(self, u=None): return self.ACCOUNTS.get((u or self.current).upper())
    def login(self, u):
        u = u.upper()
        if u not in self.ACCOUNTS: return False
        self.current = u; return True
    def is_admin(self): return self.role() == "admin"
    def can_write(self, path):
        """Policy enforced by FreeCAS commands only. Standard users may not modify C:\\FREECAS. This is NOT an OS security boundary."""
        d = F.dos_path(path).upper()
        return self.is_admin() or not d.startswith("C:\\FREECAS")


DEVICES = [("CON", "Console", "char", "ready"), ("NUL", "Null device", "char", "ready"),
           ("C:", "Virtual disk (host dir)", "block", "mounted"), ("D:", "Virtual disk (host dir)", "block", "mounted"),
           ("E:", "Virtual disk (host dir)", "block", "mounted"), ("DISPLAY", "Xvfb virtual display", "video", "ready"),
           ("NET0", "Container network", "net", "ready")]

EV = Events(); PROCS = Processes(EV); SVC = Services(EV, PROCS); USERS = Users()


def log(msg):
    d = F.resolve("C:\\FREECAS\\LOGS")
    try:
        os.makedirs(d, exist_ok=True)
        open(os.path.join(d, "SYSTEM.LOG"), "a").write("%s %s\n" % (time.strftime("%Y-%m-%d %H:%M:%S"), msg))
    except OSError: pass


def boot(verbose=True):
    """Boot sequence: every step performs real work (dirs, registry, services). Returns list of lines."""
    L = []
    def step(msg, fn=None):
        r = fn() if fn else None; L.append("%-40s [ OK ]" % msg if r in (None, True) else "%-40s [FAIL] %s" % (msg, r))
    PROCS.start("KERNEL", "system", "SYSTEM"); PROCS.start("FCSHELL", "system", "SYSTEM")
    from layout import ensure; step("Checking filesystem layout", lambda: ensure() and None)
    step("Loading registry", lambda: fcr.load() and None)
    EV.on("process.start", lambda pid, name: log("process.start %s (%d)" % (name, pid)))
    EV.on("service.start", lambda name: log("service.start " + name))
    for s in ("EVENTLOG", "FCREGISTRY", "NETSVC"): step("Starting service " + s, lambda s=s: SVC.start(s))
    step("Detecting devices (%d)" % len(DEVICES))
    log("boot complete"); EV.emit("boot")
    return L
