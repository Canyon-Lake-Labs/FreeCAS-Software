"""FCL toolchain commands and FCPACK package manager."""
import os, sys, json, zipfile, shutil, time
import freecas as F
import fcl, fcr


def _src(a, exts=(".FCL",)):
    if not a:
        print("File name required"); return None, None
    p = F.resolve(a[0])
    if p and not os.path.isfile(p) and os.path.isfile(p + ".fcl"): p += ".fcl"
    if not p or not os.path.isfile(p):
        print("File not found - " + a[0].upper()); return None, None
    return p, os.path.basename(p)


def _libs():
    return [F.resolve("C:\\FREECAS\\LIB") or "."]


def _run(p, name, trace=None):
    try:
        if p.lower().endswith(".fcb"): code = fcl.load_fcb(p)
        else: code = fcl.compile_source(open(p).read(), name)
        vm = fcl.VM(name, trace=trace, libdirs=_libs() + [os.path.dirname(p)])
        vm.run(code); return vm
    except fcl.FCLError as e:
        print("FCL error: %s" % e)
    except KeyboardInterrupt:
        print("^C")


def cmd_fclrun(a):
    p, n = _src(a)
    if p: _run(p, n)


def cmd_fcl(a):
    """FCL file | FCL (interactive: one statement per line, blank line to leave)"""
    if a: return cmd_fclrun(a)
    print("FCL %s interactive. Blank line exits." % fcl.FCL_VERSION)
    vm = fcl.VM("<repl>", libdirs=_libs()); funcs = set()
    while True:
        try: line = input("FCL> ")
        except EOFError: break
        if not line.strip(): break
        try:
            vm.run(fcl.compile_source(line, "<repl>", set(vm.funcs) | set(vm.g)))
        except fcl.FCLError as e:
            if "undefined variable" in e.msg and e.msg.split()[-1] in vm.g: pass
            print("error:", e.msg)


def cmd_fclbuild(a):
    p, n = _src(a)
    if not p: return
    try:
        code = fcl.compile_source(open(p).read(), n)
    except fcl.FCLError as e:
        print("FCL error: %s" % e); return
    out = os.path.splitext(p)[0] + ".fcb"
    fcl.save_fcb(code, out, n)
    print("%s -> %s (%d instructions)" % (n.upper(), os.path.basename(out).upper(), len(code)))


def cmd_fcldebug(a):
    """FCLDEBUG file [line ...]  - run with breakpoints; at a break: Enter=step, C=continue, V=vars, Q=quit"""
    p, n = _src(a)
    if not p: return
    bps = {int(x) for x in a[1:] if x.isdigit()}
    st = {"step": not bps}
    def trace(ln, vm, loc):
        if ln in bps or st["step"]:
            print("[%d] %s" % (ln, open(p).read().split("\n")[ln - 1].strip()))
            while True:
                try: c = input("(fcldbg) ").strip().upper()
                except EOFError: c = "C"
                if c == "V":
                    for k, v in {**vm.g, **(loc or {})}.items():
                        if not k.startswith("$"): print("  %s = %s" % (k, fcl._q(v)))
                elif c == "C": st["step"] = False; return
                elif c == "Q": raise fcl.FCLError("debugger quit")
                else: st["step"] = True; return
    _run(p, n, trace)


def cmd_fcedit(a):
    import tools
    tools.cmd_edit(a)


# ------------------------------------------------------------ projects: FCPROJECT NEW|BUILD|RUN name
def cmd_fcproject(a):
    if len(a) < 2 or a[0].upper() not in ("NEW", "BUILD", "RUN"):
        print("Usage: FCPROJECT NEW|BUILD|RUN name"); return
    verb, name = a[0].upper(), a[1]
    base = F.resolve("C:\\USERS\\ADMINISTRATOR\\PROJECTS") or F.ROOT
    d = os.path.join(base, name.upper())
    man = os.path.join(d, "PROJECT.FCP")
    if verb == "NEW":
        if os.path.exists(d): print("Project exists"); return
        os.makedirs(d)
        json.dump({"name": name, "version": "1.0", "main": "MAIN.FCL"}, open(man, "w"), indent=1)
        open(os.path.join(d, "MAIN.FCL"), "w").write('SYSTEM "%s"\nPRINT "Hello from", SYSTEM.NAME(), SYSTEM.VERSION()\n' % name)
        print("Created %s" % F.dos_path(d)); return
    if not os.path.isfile(man): print("Not a project: " + name.upper()); return
    main = os.path.join(d, json.load(open(man))["main"])
    if verb == "BUILD": cmd_fclbuild([F.dos_path(main)])
    else: _run(main, os.path.basename(main))


# ------------------------------------------------------------ packages (.fca = zip with manifest.json)
def pkg_dir():
    p = F.resolve("C:\\FREECAS\\PROGRAMS"); os.makedirs(p, exist_ok=True); return p


def pack(src_dir, out):
    mf = os.path.join(src_dir, "manifest.json")
    m = json.load(open(mf))
    for k in ("name", "version", "entry"):
        if k not in m: raise ValueError("manifest missing '%s'" % k)
    if not os.path.isfile(os.path.join(src_dir, m["entry"])): raise ValueError("entry file missing: " + m["entry"])
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as z:
        for r, _, fs in os.walk(src_dir):
            for f in fs: z.write(os.path.join(r, f), os.path.relpath(os.path.join(r, f), src_dir))
    return m


def install(fca):
    """Real install: validate, extract with path-traversal check, register in FCR. Raises on any problem."""
    with zipfile.ZipFile(fca) as z:
        if "manifest.json" not in z.namelist(): raise ValueError("no manifest.json in package")
        m = json.loads(z.read("manifest.json"))
        for k in ("name", "version", "entry"):
            if k not in m: raise ValueError("manifest missing '%s'" % k)
        if not m["name"].replace("_", "").replace("-", "").isalnum(): raise ValueError("bad package name")
        dest = os.path.join(pkg_dir(), m["name"].upper())
        for n in z.namelist():
            t = os.path.realpath(os.path.join(dest, n))
            if not (t == os.path.realpath(dest) or t.startswith(os.path.realpath(dest) + os.sep)): raise ValueError("unsafe path in package: " + n)
        if m["entry"] not in z.namelist(): raise ValueError("entry file not in package")
        shutil.rmtree(dest, ignore_errors=True); z.extractall(dest)
    fcr.set("Packages\\" + m["name"].upper(), {"version": m["version"], "entry": m["entry"], "type": m.get("type", "app"),
                                              "description": m.get("description", ""), "installed": time.strftime("%Y-%m-%d %H:%M")})
    return m


def uninstall(name):
    ok = fcr.delete("Packages\\" + name.upper())
    shutil.rmtree(os.path.join(pkg_dir(), name.upper()), ignore_errors=True)
    return ok


def cmd_fcpack(a):
    v = a[0].upper() if a else ""
    try:
        if v == "BUILD" and len(a) == 3:
            m = pack(F.resolve(a[1]), F.resolve(a[2])); print("Packed %s %s" % (m["name"], m["version"]))
        elif v == "INSTALL" and len(a) == 2:
            m = install(F.resolve(a[1])); print("Installed %s %s" % (m["name"], m["version"]))
        elif v == "REMOVE" and len(a) == 2:
            print("Removed" if uninstall(a[1]) else "Package not installed")
        elif v == "LIST":
            ps = fcr.get("Packages", {})
            for k, p in sorted(ps.items()): print("%-16s %-8s %s" % (k, p["version"], p.get("description", "")))
            print("%d package(s)" % len(ps))
        elif v == "RUN" and len(a) == 2:
            p = fcr.get("Packages\\" + a[1].upper())
            if not p: print("Package not installed"); return
            f = os.path.join(pkg_dir(), a[1].upper(), p["entry"])
            if f.lower().endswith((".fcl", ".fcb")): _run(f, os.path.basename(f))
            else: print("Entry %s is a GUI app; launch from the desktop" % p["entry"])
        else: print("Usage: FCPACK BUILD dir file.fca | INSTALL file.fca | REMOVE name | LIST | RUN name")
    except (ValueError, OSError, zipfile.BadZipFile, KeyError, TypeError, json.JSONDecodeError) as e:
        print("FCPACK error: %s" % e)


FC = {"FCL": cmd_fcl, "FCLRUN": cmd_fclrun, "FCLBUILD": cmd_fclbuild, "FCLDEBUG": cmd_fcldebug,
      "FCEDIT": cmd_fcedit, "FCPROJECT": cmd_fcproject, "FCPACK": cmd_fcpack}
