"""Applications for DESK98. Each takes the desktop and opens a Window."""
import os, io, sys, time, calendar, datetime, tkinter as tk
from tkinter import filedialog
import freecas as F
import fcr, core
from desk98 import Window, FONT, BOLD, THEMES

MONO = ("Courier", 10)


def _real(path):
    return path if os.path.isabs(path) else F.resolve(path)


def notepad(desk, path=None):
    t = desk.t
    w = Window(desk, "Notepad", 140, 60, 480, 340)
    st = {"p": path}
    txt = tk.Text(w.body, font=MONO, bg=t["bg"], fg=t["text"], insertbackground=t["text"], bd=2, relief="sunken", wrap="word", undo=True)
    bar = tk.Frame(w.body, bg=t["face"]); bar.pack(fill="x"); txt.pack(fill="both", expand=True)
    def name(): w.lbl.config(text="Notepad - " + (os.path.basename(st["p"]) if st["p"] else "Untitled")); w.task.config(text=w.lbl["text"][:20])
    def load(p):
        txt.delete("1.0", "end"); txt.insert("1.0", open(p, errors="replace").read()); st["p"] = p; name()
    def save_path(dp):
        p = F.resolve(dp)
        if not p or not core.USERS.can_write(p): return desk.message("Notepad", "Cannot save there (access denied or invalid path).")
        open(p, "w").write(txt.get("1.0", "end-1c")); st["p"] = p; name()
    def save():
        if st["p"]:
            if not core.USERS.can_write(st["p"]): return desk.message("Notepad", "Access denied.")
            open(st["p"], "w").write(txt.get("1.0", "end-1c"))
        else: ask("Save as (e.g. C:\\TEMP\\NOTE.TXT):", save_path)
    def op(): ask("Open file:", lambda p: (_real(p) and os.path.isfile(_real(p))) and load(_real(p)) or desk.message("Notepad", "File not found."))
    def ask(prompt, cb):
        d = Window(desk, "Notepad", 260, 200, 340, 110, resizable=False)
        tk.Label(d.body, text=prompt, bg=t["face"], fg=t["text"], font=FONT).pack(anchor="w", padx=8, pady=4)
        e = tk.Entry(d.body, font=FONT); e.pack(fill="x", padx=8); e.focus_set()
        def ok(): v = e.get().strip(); d.close(); v and cb(v)
        e.bind("<Return>", lambda ev: ok()); desk.btn(d.body, "OK", ok).pack(side="right", padx=8, pady=4)
    for l, c in (("Open", op), ("Save", save), ("Clear", lambda: txt.delete("1.0", "end"))):
        tk.Button(bar, text=l, font=FONT, bg=t["face"], fg=t["text"], relief="raised", bd=2, command=c).pack(side="left", padx=2, pady=2)
    if path and os.path.isfile(path): load(path)
    else: name()
    return txt


def calculator(desk):
    t = desk.t; w = Window(desk, "Calculator", 220, 90, 230, 300, resizable=False)
    v = tk.StringVar(value="0"); s = {"e": ""}
    tk.Label(w.body, textvariable=v, anchor="e", bg=t["bg"], fg=t["text"], bd=2, relief="sunken", font=("Courier", 14)).pack(fill="x", padx=6, pady=6)
    g = tk.Frame(w.body, bg=t["face"]); g.pack()
    def safe(e):
        import ast, operator as o
        ops = {ast.Add: o.add, ast.Sub: o.sub, ast.Mult: o.mul, ast.Div: o.truediv, ast.USub: o.neg}
        def ev(n):
            if isinstance(n, ast.Expression): return ev(n.body)
            if isinstance(n, ast.Constant) and isinstance(n.value, (int, float)): return n.value
            if isinstance(n, ast.BinOp) and type(n.op) in ops: return ops[type(n.op)](ev(n.left), ev(n.right))
            if isinstance(n, ast.UnaryOp) and type(n.op) in ops: return ops[type(n.op)](ev(n.operand))
            raise ValueError("bad expression")
        return ev(ast.parse(e, mode="eval"))
    def key(k):
        if k == "C": s["e"] = ""; v.set("0"); return
        if k == "=":
            try: r = safe(s["e"] or "0"); r = int(r) if float(r).is_integer() else round(r, 10)
            except Exception: v.set("Error"); s["e"] = ""; return
            v.set(str(r)); s["e"] = str(r); return
        s["e"] += k; v.set(s["e"])
    for r, row in enumerate(["789/", "456*", "123-", "0.C+"]):
        for c, k in enumerate(row):
            tk.Button(g, text=k, width=4, font=FONT, bg=t["face"], fg=t["text"], relief="raised", bd=2, command=lambda k=k: key(k)).grid(row=r, column=c, padx=2, pady=2)
    tk.Button(g, text="=", width=21, font=FONT, bg=t["face"], fg=t["text"], relief="raised", bd=2, command=lambda: key("=")).grid(row=4, column=0, columnspan=4, pady=2)


def terminal(desk):
    t = desk.t; w = Window(desk, "FreeCAS Prompt", 110, 50, 540, 340)
    out = tk.Text(w.body, font=MONO, bg="#000000", fg="#c0c0c0", insertbackground="#c0c0c0", bd=0, wrap="char"); out.pack(fill="both", expand=True)
    hist, pos = [], [0]
    def prompt(): out.insert("end", F.prompt_text()); out.mark_set("lim", "end-1c"); out.mark_gravity("lim", "left"); out.see("end")
    def enter(e):
        line = out.get("lim", "end-1c"); out.insert("end", "\n"); hist.append(line); pos[0] = len(hist)
        old, sys.stdout = sys.stdout, io.StringIO()
        try: F.run_line(line)
        except SystemExit: pass
        finally: txt, sys.stdout = sys.stdout.getvalue(), old
        out.insert("end", txt.replace("\x1b[2J\x1b[H", "")); prompt(); return "break"
    def hk(d):
        def f(e):
            pos[0] = max(0, min(len(hist), pos[0] + d)); out.delete("lim", "end-1c"); out.insert("end", hist[pos[0]] if pos[0] < len(hist) else ""); return "break"
        return f
    out.bind("<Return>", enter); out.bind("<Up>", hk(-1)); out.bind("<Down>", hk(1))
    out.bind("<BackSpace>", lambda e: "break" if out.compare("insert", "<=", "lim") else None)
    prompt(); out.focus_set()


def file_manager(desk):
    t = desk.t; w = Window(desk, "File Manager", 70, 40, 520, 360); st = {"d": F.ROOT}
    head = tk.Label(w.body, anchor="w", bg=t["face"], fg=t["text"], font=BOLD); head.pack(fill="x")
    bar = tk.Frame(w.body, bg=t["face"]); bar.pack(fill="x")
    lb = tk.Listbox(w.body, font=MONO, bg=t["bg"], fg=t["text"], bd=2, relief="sunken", activestyle="none"); lb.pack(fill="both", expand=True, padx=3, pady=3)
    def show():
        lb.delete(0, "end"); head.config(text=F.dos_path(st["d"]))
        if F.drive_of(st["d"])[1] != st["d"]: lb.insert("end", "[..]")
        for n in sorted(os.listdir(st["d"]), key=str.lower): lb.insert("end", ("[%s]" if os.path.isdir(os.path.join(st["d"], n)) else "%s") % n.upper())
    def sel(): return lb.get("active")
    def real(s): return next((n for n in os.listdir(st["d"]) if n.upper() == s.strip("[]")), None)
    def opn(e=None):
        s = sel()
        if s == "[..]": st["d"] = os.path.dirname(st["d"]); return show()
        n = real(s)
        if not n: return
        p = os.path.join(st["d"], n)
        if os.path.isdir(p): st["d"] = p; show()
        elif n.lower() in () or n.lower().endswith((".png", ".gif", ".ppm")): desk.launch_with("Image Viewer", p)
        elif n.lower().endswith((".fcl", ".fcp")): desk.launch_with("FCL IDE", p)
        else: notepad(desk, p)
    def mk():
        n = "NEWFOLDER"; p = os.path.join(st["d"], n)
        if not core.USERS.can_write(p): return desk.message("File Manager", "Access denied.")
        os.makedirs(p, exist_ok=True); show()
    def rm():
        n = real(sel()); p = n and os.path.join(st["d"], n)
        if not p or not core.USERS.can_write(p): return desk.message("File Manager", "Access denied or nothing selected.")
        rec = F.resolve("C:\\RECYCLE"); os.makedirs(rec, exist_ok=True)
        os.replace(p, os.path.join(rec, "%d_%s" % (time.time(), n))); show()
    lb.bind("<Double-Button-1>", opn); lb.bind("<Return>", opn)
    for l, c in (("Open", opn), ("New Folder", mk), ("Delete", rm), ("Refresh", show)):
        tk.Button(bar, text=l, font=FONT, bg=t["face"], fg=t["text"], relief="raised", bd=2, command=c).pack(side="left", padx=2, pady=2)
    show()


def calendar_app(desk):
    t = desk.t; w = Window(desk, "Calendar", 300, 80, 300, 250); today = datetime.date.today(); st = [today.year, today.month]
    lab = tk.Label(w.body, font=BOLD, bg=t["face"], fg=t["text"]); lab.pack(pady=4)
    box = tk.Label(w.body, font=MONO, bg=t["bg"], fg=t["text"], justify="left", bd=2, relief="sunken"); box.pack(padx=8)
    def draw():
        lab.config(text="%s %d" % (calendar.month_name[st[1]], st[0])); box.config(text=calendar.TextCalendar(6).formatmonth(st[0], st[1]))
    def mv(d):
        m = st[1] + d; st[0] += (m - 1) // 12; st[1] = (m - 1) % 12 + 1; draw()
    r = tk.Frame(w.body, bg=t["face"]); r.pack(pady=4)
    desk.btn(r, "< Prev", lambda: mv(-1)).pack(side="left", padx=4); desk.btn(r, "Next >", lambda: mv(1)).pack(side="left", padx=4)
    draw()


def system_monitor(desk):
    t = desk.t; w = Window(desk, "System Monitor", 200, 70, 380, 300)
    box = tk.Text(w.body, font=MONO, bg=t["bg"], fg=t["text"], bd=2, relief="sunken", height=12); box.pack(fill="both", expand=True, padx=4, pady=4)
    cv = tk.Canvas(w.body, height=50, bg="#000000", highlightthickness=0); cv.pack(fill="x", padx=4, pady=4); hist = []
    def upd():
        if not w.f.winfo_exists(): return
        m = {}
        try:
            for l in open("/proc/meminfo"): k, v = l.split(":"); m[k] = int(v.split()[0])
        except OSError: pass
        used = (m.get("MemTotal", 0) - m.get("MemAvailable", 0)) >> 10; hist.append(used); del hist[:-60]
        box.config(state="normal"); box.delete("1.0", "end")
        box.insert("end", "Memory used: %d MB / %d MB\n\nPID   Name         Kind\n" % (used, m.get("MemTotal", 0) >> 10))
        for p in core.PROCS.list(): box.insert("end", "%-5d %-12s %s\n" % (p["pid"], p["name"], p["kind"]))
        box.config(state="disabled"); cv.delete("all")
        top = max(hist) or 1; cw = cv.winfo_width() or 360
        pts = [c for i, v in enumerate(hist) for c in (i * cw / 60, 50 - v * 48 / top)]
        if len(pts) >= 4: cv.create_line(*pts, fill="#00ff00")
        w.f.after(1500, upd)
    upd()


def image_viewer(desk, path=None):
    t = desk.t; w = Window(desk, "Image Viewer", 180, 60, 420, 340)
    cv = tk.Label(w.body, bg=t["bg"], bd=2, relief="sunken", text="No image. Open a PNG/GIF/PPM via File Manager.", font=FONT, fg=t["text"]); cv.pack(fill="both", expand=True, padx=4, pady=4)
    def load(p):
        try: img = tk.PhotoImage(file=p); cv.config(image=img, text=""); cv.image = img; w.lbl.config(text="Image Viewer - " + os.path.basename(p))
        except tk.TclError as e: cv.config(image="", text="Cannot display: %s" % e)
    if path: load(path)


def paint(desk):
    t = desk.t; w = Window(desk, "Paint", 100, 40, 460, 360); st = {"c": "black", "w": 3, "last": None}
    bar = tk.Frame(w.body, bg=t["face"]); bar.pack(fill="x")
    for c in ("black", "red", "blue", "green", "yellow", "white"): tk.Button(bar, bg=c, width=2, relief="raised", command=lambda c=c: st.update(c=c)).pack(side="left", padx=1, pady=2)
    cv = tk.Canvas(w.body, bg="white", highlightthickness=0, bd=2, relief="sunken"); cv.pack(fill="both", expand=True)
    def draw(e):
        if st["last"]: cv.create_line(*st["last"], e.x, e.y, fill=st["c"], width=st["w"], capstyle="round")
        st["last"] = (e.x, e.y)
    cv.bind("<B1-Motion>", draw); cv.bind("<ButtonRelease-1>", lambda e: st.update(last=None))
    def save():
        p = F.resolve("C:\\USERS\\ADMINISTRATOR\\PICTURES\\PAINT.PS")
        if not p: return
        cv.postscript(file=p); desk.message("Paint", "Saved as PostScript: C:\\USERS\\ADMINISTRATOR\\PICTURES\\PAINT.PS (PNG export not supported without Pillow).")
    desk.btn(bar, "Clear", lambda: cv.delete("all")).pack(side="right", padx=2); desk.btn(bar, "Save", save).pack(side="right")


FCL_KW = ("LET", "IF", "ELSE", "END", "WHILE", "FOR", "FUNC", "RETURN", "PRINT", "IMPORT", "BREAK", "CONTINUE", "THEN", "DO", "TO", "IN")


def fcl_ide(desk, path=None):
    import fcl
    t = desk.t; w = Window(desk, "FCL IDE", 60, 30, 640, 440); st = {"p": path, "bp": set()}
    bar = tk.Frame(w.body, bg=t["face"]); bar.pack(fill="x")
    mid = tk.Frame(w.body, bg=t["face"]); mid.pack(fill="both", expand=True)
    gut = tk.Text(mid, width=5, font=MONO, bg=t["face"], fg=t["text"], bd=0, state="disabled", cursor="arrow")
    gut.pack(side="left", fill="y")
    ed = tk.Text(mid, font=MONO, bg=t["bg"], fg=t["text"], insertbackground=t["text"], undo=True, wrap="none", bd=2, relief="sunken")
    ed.pack(side="left", fill="both", expand=True)
    vars_ = tk.Text(w.body, height=4, font=MONO, bg=t["bg"], fg=t["text"], state="disabled", bd=2, relief="sunken"); vars_.pack(fill="x")
    out = tk.Text(w.body, height=7, font=MONO, bg="#000000", fg="#c0c0c0", state="disabled"); out.pack(fill="x")
    ed.tag_config("kw", foreground="#0000c0"); ed.tag_config("str", foreground="#008000"); ed.tag_config("com", foreground="#808080")
    ed.tag_config("err", background="#ff8080")
    def put(wd, s, clear=False):
        wd.config(state="normal")
        if clear: wd.delete("1.0", "end")
        wd.insert("end", s); wd.see("end"); wd.config(state="disabled")
    def paint_(e=None):
        import re
        for tg in ("kw", "str", "com"): ed.tag_remove(tg, "1.0", "end")
        src = ed.get("1.0", "end-1c"); lines = src.split("\n")
        for i, ln in enumerate(lines, 1):
            for m in re.finditer(r"\b(%s)\b" % "|".join(FCL_KW), ln, re.I): ed.tag_add("kw", "%d.%d" % (i, m.start()), "%d.%d" % (i, m.end()))
            for m in re.finditer(r'"[^"]*"', ln): ed.tag_add("str", "%d.%d" % (i, m.start()), "%d.%d" % (i, m.end()))
            c = ln.find("#")
            if c >= 0 and ln[:c].count('"') % 2 == 0: ed.tag_add("com", "%d.%d" % (i, c), "%d.end" % i)
        gut.config(state="normal"); gut.delete("1.0", "end")
        gut.insert("end", "\n".join(("*" if i in st["bp"] else " ") + "%3d" % i for i in range(1, len(lines) + 1))); gut.config(state="disabled")
    def gutclick(e):
        ln = int(gut.index("@%d,%d" % (e.x, e.y)).split(".")[0]); st["bp"] ^= {ln}; paint_(); return "break"
    gut.bind("<Button-1>", gutclick)
    def complete(e):
        import re
        pre = ed.get("insert linestart", "insert"); m = re.search(r"[A-Za-z_.]+$", pre)
        if not m: return "break"
        cands = sorted({k for k in list(fcl.BUILTINS) + list(FCL_KW) if k.startswith(m.group(0).upper())})
        if len(cands) == 1: ed.insert("insert", cands[0][len(m.group(0)):])
        elif cands: put(out, "Completions: " + " ".join(cands) + "\n")
        return "break"
    ed.bind("<Tab>", complete); ed.bind("<KeyRelease>", paint_)
    def run():
        put(out, "", True); put(vars_, "", True); ed.tag_remove("err", "1.0", "end")
        def trace(ln, vm, loc):
            if ln in st["bp"]:
                snap = dict(vm.g); snap.update(loc or {})
                put(vars_, "line %d: %s\n" % (ln, ", ".join("%s=%s" % (k, fcl._fmt(v)) for k, v in sorted(snap.items()))))
        try:
            vm = fcl.run_source(ed.get("1.0", "end-1c"), st["p"] or "<ide>", lambda s: put(out, s if s.endswith("\n") else s + "\n"), trace)
            put(vars_, "final: " + ", ".join("%s=%s" % (k, fcl._fmt(v)) for k, v in sorted(vm.g.items())) + "\n")
        except fcl.FCLError as e:
            put(out, "Error: %s\n" % e)
            m = __import__("re").search(r"line (\d+)", str(e))
            if m: ed.tag_add("err", "%s.0" % m.group(1), "%s.end" % m.group(1))
        except Exception as e: put(out, "%s: %s\n" % (type(e).__name__, e))
    def ask(prompt, cb):
        d = Window(desk, "FCL IDE", 280, 220, 340, 100, resizable=False)
        tk.Label(d.body, text=prompt, bg=t["face"], fg=t["text"], font=FONT).pack(anchor="w", padx=8, pady=4)
        e = tk.Entry(d.body, font=FONT); e.pack(fill="x", padx=8); e.focus_set()
        def ok(): v = e.get().strip(); d.close(); v and cb(v)
        e.bind("<Return>", lambda ev: ok())
    def load(dp):
        p = F.resolve(dp)
        if not p or not os.path.isfile(p): return desk.message("FCL IDE", "File not found.")
        ed.delete("1.0", "end"); ed.insert("1.0", open(p, errors="replace").read()); st["p"] = p; paint_()
    def save():
        def do(dp):
            p = F.resolve(dp)
            if not p or not core.USERS.can_write(p): return desk.message("FCL IDE", "Cannot save there.")
            open(p, "w").write(ed.get("1.0", "end-1c")); st["p"] = p; w.lbl.config(text="FCL IDE - " + os.path.basename(p))
        if st["p"] and core.USERS.can_write(st["p"]): open(st["p"], "w").write(ed.get("1.0", "end-1c"))
        else: ask("Save as (C:\\USERS\\ADMINISTRATOR\\PROJECTS\\X.FCL):", do)
    for l, c in (("Run", run), ("Open", lambda: ask("Open file:", load)), ("Save", save)):
        tk.Button(bar, text=l, font=FONT, bg=t["face"], fg=t["text"], relief="raised", bd=2, command=c).pack(side="left", padx=2, pady=2)
    tk.Label(bar, text="Tab=complete  click gutter=breakpoint (logs variables, does not pause)", bg=t["face"], fg=t["text"], font=("Helvetica", 7)).pack(side="left", padx=6)
    if path and os.path.isfile(path): ed.insert("1.0", open(path, errors="replace").read())
    else: ed.insert("1.0", 'LET x = 6\nPRINT "Hello from FCL", x * 7\n')
    paint_()


def package_manager(desk):
    import fccmd
    t = desk.t; w = Window(desk, "Package Manager", 150, 70, 460, 320)
    lb = tk.Listbox(w.body, font=MONO, bg=t["bg"], fg=t["text"], bd=2, relief="sunken"); lb.pack(fill="both", expand=True, padx=4, pady=4)
    msg = tk.Label(w.body, anchor="w", bg=t["face"], fg=t["text"], font=FONT); msg.pack(fill="x")
    bar = tk.Frame(w.body, bg=t["face"]); bar.pack(fill="x")
    def show():
        lb.delete(0, "end")
        for k, p in sorted((fcr.get("Packages", {}) or {}).items()): lb.insert("end", "%-14s %-8s %s" % (k, p.get("version", ""), p.get("description", "")))
    def inst():
        d = Window(desk, "Install package", 240, 200, 360, 100, resizable=False)
        tk.Label(d.body, text="Path to .FCA file:", bg=t["face"], fg=t["text"], font=FONT).pack(anchor="w", padx=8, pady=4)
        e = tk.Entry(d.body, font=FONT); e.pack(fill="x", padx=8); e.focus_set()
        def ok():
            p = F.resolve(e.get().strip()); d.close()
            if not core.USERS.can_write(F.resolve("C:\\FREECAS\\PROGRAMS") or ""): return msg.config(text="Access denied: installing needs Administrator.")
            try: m = fccmd.install(p); msg.config(text="Installed %s %s" % (m["name"], m["version"])); desk.load_apps()
            except Exception as ex: msg.config(text="Install failed: %s" % ex)
            show()
        e.bind("<Return>", lambda ev: ok())
    def rem():
        s = lb.get("active").split()
        if not s: return
        if not core.USERS.can_write(F.resolve("C:\\FREECAS\\PROGRAMS") or ""): return msg.config(text="Access denied: removing needs Administrator.")
        msg.config(text="Removed %s" % s[0] if fccmd.uninstall(s[0]) else "Not installed"); desk.load_apps(); show()
    for l, c in (("Install...", inst), ("Remove", rem), ("Refresh", show)):
        tk.Button(bar, text=l, font=FONT, bg=t["face"], fg=t["text"], relief="raised", bd=2, command=c).pack(side="left", padx=2, pady=2)
    show()


def control_panel(desk):
    t = desk.t; w = Window(desk, "Control Panel", 170, 60, 360, 330)
    tk.Label(w.body, text="Theme (applies on next DESK98 start)", bg=t["face"], fg=t["text"], font=BOLD).pack(pady=(8, 2))
    note = tk.Label(w.body, text="", bg=t["face"], fg=t["text"], font=FONT); note.pack()
    for n in THEMES: desk.btn(w.body, n, lambda n=n: (fcr.set("Desktop\\Theme", n), note.config(text="Theme saved: " + n))).pack(fill="x", padx=40, pady=1)
    tk.Label(w.body, text="Wallpaper colour", bg=t["face"], fg=t["text"], font=BOLD).pack(pady=(8, 2))
    r = tk.Frame(w.body, bg=t["face"]); r.pack()
    for n in ("teal", "navy", "green", "gray", "black"):
        desk.btn(r, n, lambda n=n: (fcr.set("Desktop\\Wallpaper", n), desk.area.configure(bg=desk.wall_color()), note.config(text="Wallpaper: " + n))).pack(side="left", padx=1)
    tk.Label(w.body, text="Current user: %s" % core.USERS.current, bg=t["face"], fg=t["text"], font=FONT).pack(pady=8)


def find(desk):
    t = desk.t; w = Window(desk, "Find Files", 140, 80, 440, 320)
    e = tk.Entry(w.body, font=FONT); e.pack(fill="x", padx=6, pady=4)
    lb = tk.Listbox(w.body, font=MONO, bg=t["bg"], fg=t["text"], bd=2, relief="sunken"); lb.pack(fill="both", expand=True, padx=6, pady=2)
    def go(ev=None):
        lb.delete(0, "end"); pat = e.get().strip().lower(); n = 0
        if not pat: return
        for L, root in F.DRIVES.items():
            for dp, dn, fn in os.walk(root):
                for f in dn + fn:
                    if pat in f.lower():
                        lb.insert("end", F.dos_path(os.path.join(dp, f))); n += 1
                        if n >= 300: return lb.insert("end", "(first 300 shown)")
        if not n: lb.insert("end", "No matches.")
    e.bind("<Return>", go); desk.btn(w.body, "Find", go).pack(pady=4); e.focus_set()


HELP = """FreeCAS Help
------------
DESK98 is a self-drawn Win98-style desktop running on Tk.
Open the Terminal (FreeCAS Prompt) for the DOS shell; type HELP there.
FCL programs: open the FCL IDE, or use FCLRUN file.FCL in the shell.
Packages: FCPACK BUILD/INSTALL/REMOVE/LIST, or the Package Manager.
Settings are stored in the FreeCAS Registry (FCR); see Control Panel.
Limits: virtualized environment, not a bootable OS. Permissions are policy
enforced by FreeCAS tools only, not a security boundary."""


def help_(desk):
    t = desk.t; w = Window(desk, "Help", 200, 80, 420, 300)
    x = tk.Text(w.body, font=MONO, bg=t["bg"], fg=t["text"], wrap="word"); x.pack(fill="both", expand=True); x.insert("1.0", HELP); x.config(state="disabled")


def recycle(desk):
    t = desk.t; w = Window(desk, "Recycle Bin", 220, 90, 380, 280); d = F.resolve("C:\\RECYCLE")
    lb = tk.Listbox(w.body, font=MONO, bg=t["bg"], fg=t["text"], bd=2, relief="sunken"); lb.pack(fill="both", expand=True, padx=4, pady=4)
    bar = tk.Frame(w.body, bg=t["face"]); bar.pack(fill="x")
    def show():
        lb.delete(0, "end")
        for n in sorted(os.listdir(d)) if d and os.path.isdir(d) else []: lb.insert("end", n)
    def restore():
        n = lb.get("active")
        if not n: return
        dst = F.resolve("C:\\USERS\\ADMINISTRATOR\\DOCUMENTS\\" + n.split("_", 1)[-1])
        os.replace(os.path.join(d, n), dst); show()
    def empty():
        import shutil
        for n in os.listdir(d): p = os.path.join(d, n); shutil.rmtree(p) if os.path.isdir(p) else os.remove(p)
        show()
    desk.btn(bar, "Restore", restore).pack(side="left", padx=2, pady=2); desk.btn(bar, "Empty", empty).pack(side="left", padx=2); show()


APPS = {"File Manager": file_manager, "Notepad": notepad, "Terminal": terminal, "Calculator": calculator, "Paint": paint,
        "System Monitor": system_monitor, "Image Viewer": image_viewer, "Calendar": calendar_app, "FCL IDE": fcl_ide,
        "Package Manager": package_manager, "Control Panel": control_panel, "Find": find, "Help": help_, "Recycle Bin": recycle}
