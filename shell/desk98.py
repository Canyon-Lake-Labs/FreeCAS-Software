"""DESK98 - FreeCAS Windows 98-style desktop (taskbar, Start menu, resizable windows, themes). Canyon Lake Labs."""
import os, time, tkinter as tk
import freecas as F
import fcr

THEMES = {
    "Win98 Classic": dict(face="#c0c0c0", title="#000080", title2="#1084d0", titlefg="#ffffff", desk="#008080", text="#000000", bg="#ffffff"),
    "Win95": dict(face="#c0c0c0", title="#000080", title2="#000080", titlefg="#ffffff", desk="#008080", text="#000000", bg="#ffffff"),
    "FreeCAS Classic": dict(face="#b8b8b0", title="#003060", title2="#003060", titlefg="#ffffff", desk="#205040", text="#000000", bg="#f8f8f0"),
    "FreeCAS Modern": dict(face="#e8e8ec", title="#2b5797", title2="#2b5797", titlefg="#ffffff", desk="#1e3a5f", text="#101010", bg="#ffffff"),
    "High Contrast": dict(face="#000000", title="#ffff00", title2="#ffff00", titlefg="#000000", desk="#000000", text="#ffffff", bg="#000000"),
}
FONT = ("Helvetica", 9)
BOLD = ("Helvetica", 9, "bold")
WALL = {"teal": None, "navy": "#000080", "green": "#006000", "gray": "#808080", "black": "#000000"}


class Desk98:
    def __init__(self):
        self.root = tk.Tk(); self.root.title("FreeCAS Desktop"); self.root.overrideredirect(True)
        self.W, self.H = self.root.winfo_screenwidth(), self.root.winfo_screenheight()
        self.root.geometry("%dx%d+0+0" % (self.W, self.H))
        self.wins, self.apps, self.menu = [], {}, None
        self.theme_name = fcr.get("Desktop\\Theme", "Win98 Classic")
        if self.theme_name not in THEMES: self.theme_name = "Win98 Classic"
        self.t = THEMES[self.theme_name]
        self.build()
        self.load_apps()

    def build(self):
        t = self.t
        self.area = tk.Frame(self.root, bg=self.wall_color()); self.area.pack(fill="both", expand=True)
        self.bar = tk.Frame(self.root, bg=t["face"], bd=2, relief="raised"); self.bar.pack(side="bottom", fill="x")
        self.start = tk.Button(self.bar, text=" Start", font=BOLD, bg=t["face"], fg=t["text"], relief="raised", bd=2, command=self.toggle_start)
        self.start.pack(side="left", padx=2, pady=2)
        ql = tk.Frame(self.bar, bg=t["face"]); ql.pack(side="left", padx=4)
        for label, app in (("T", "Terminal"), ("F", "File Manager"), ("N", "Notepad")):
            tk.Button(ql, text=label, width=2, font=BOLD, bg=t["face"], fg=t["text"], relief="flat", command=lambda a=app: self.launch(a)).pack(side="left")
        self.tasks = tk.Frame(self.bar, bg=t["face"]); self.tasks.pack(side="left", fill="x", expand=True, padx=4)
        self.tray = tk.Label(self.bar, font=FONT, bg=t["face"], fg=t["text"], bd=2, relief="sunken", padx=8)
        self.tray.pack(side="right", padx=2, pady=2)
        self.area.bind("<Button-1>", lambda e: self.close_menu()); self.area.bind("<Button-3>", self.ctx)
        self.root.bind("<Alt-F4>", lambda e: self.shutdown())
        self.icons()
        self.tick()

    def wall_color(self):
        w = fcr.get("Desktop\\Wallpaper", "teal")
        return WALL.get(w) or self.t["desk"]

    def icons(self):
        for i, (n, app) in enumerate((("My Computer", "File Manager"), ("Documents", "File Manager"), ("Terminal", "Terminal"),
                                      ("Notepad", "Notepad"), ("Recycle Bin", "Recycle Bin"))):
            f = tk.Frame(self.area, bg=self.area["bg"]); f.place(x=16, y=12 + i * 78)
            ic = tk.Label(f, text=n[0], width=3, bg=self.t["title"], fg=self.t["titlefg"], font=("Helvetica", 16, "bold")); ic.pack()
            lb = tk.Label(f, text=n, bg=self.area["bg"], fg="#ffffff", font=FONT); lb.pack()
            for w in (ic, lb): w.bind("<Double-Button-1>", lambda e, a=app: self.launch(a))

    def tick(self):
        self.tray.config(text=time.strftime("%I:%M %p")); self.root.after(15000, self.tick)

    # ---- Start menu
    def toggle_start(self):
        if self.menu: return self.close_menu()
        t = self.t
        m = self.menu = tk.Frame(self.root, bg=t["face"], bd=3, relief="raised")
        side = tk.Label(m, text="FreeCAS 1.0", bg=t["title"], fg=t["titlefg"], font=("Helvetica", 13, "bold"), width=3, wraplength=20)
        side.pack(side="left", fill="y")
        col = tk.Frame(m, bg=t["face"]); col.pack(side="left")
        def item(label, fn, sub=False):
            b = tk.Button(col, text=label + ("   >" if sub else ""), anchor="w", width=22, font=FONT, bg=t["face"], fg=t["text"], relief="flat",
                          command=lambda: (self.close_menu(), fn())); b.pack(fill="x"); return b
        item("Programs", self.programs_menu, True)
        item("Documents", lambda: self.launch("File Manager"), True)
        item("Settings (Control Panel)", lambda: self.launch("Control Panel"), True)
        item("Find...", lambda: self.launch("Find"))
        item("Help", lambda: self.launch("Help"))
        item("Run...", self.run_dialog)
        tk.Frame(col, height=2, bd=1, relief="sunken", bg=t["face"]).pack(fill="x", pady=2)
        item("Shut Down...", self.shutdown_dialog)
        m.place(x=2, y=self.H - 40, anchor="sw"); m.lift()

    def close_menu(self):
        if self.menu: self.menu.destroy(); self.menu = None

    def programs_menu(self):
        pm = tk.Menu(self.root, tearoff=0, font=FONT)
        for n in sorted(self.apps): pm.add_command(label=n, command=lambda n=n: self.launch(n))
        pm.tk_popup(10, self.H - 200)

    def ctx(self, e):
        m = tk.Menu(self.root, tearoff=0, font=FONT)
        m.add_command(label="New Folder", command=self.new_folder)
        m.add_command(label="Properties (Control Panel)", command=lambda: self.launch("Control Panel"))
        m.add_command(label="Refresh", command=self.refresh)
        m.tk_popup(e.x_root, e.y_root)

    def new_folder(self):
        d = F.resolve("C:\\USERS\\ADMINISTRATOR\\DESKTOP")
        if d:
            n, i = "NEW FOLDER", 1
            while os.path.exists(os.path.join(d, n)): i += 1; n = "NEW FOLDER (%d)" % i
            os.makedirs(os.path.join(d, n))

    def refresh(self):
        self.area.configure(bg=self.wall_color())

    # ---- dialogs and apps
    def run_dialog(self):
        w = Window(self, "Run", 300, 200, 340, 120)
        tk.Label(w.body, text="Type the name of an application:", bg=self.t["face"], fg=self.t["text"], font=FONT).pack(anchor="w", padx=8, pady=4)
        e = tk.Entry(w.body, font=FONT); e.pack(fill="x", padx=8)
        def go():
            n = e.get().strip().lower()
            m = next((a for a in self.apps if a.lower() == n), None)
            w.close()
            if m: self.launch(m)
            else: self.message("Run", "Cannot find '%s'." % n)
        e.bind("<Return>", lambda ev: go()); e.focus_set()
        self.btn(w.body, "OK", go).pack(side="right", padx=8, pady=6)

    def btn(self, p, text, cmd):
        return tk.Button(p, text=text, command=cmd, width=9, font=FONT, bg=self.t["face"], fg=self.t["text"], relief="raised", bd=2)

    def message(self, title, text):
        w = Window(self, title, 320, 240, 300, 110, resizable=False)
        tk.Label(w.body, text=text, bg=self.t["face"], fg=self.t["text"], font=FONT, wraplength=270).pack(pady=10)
        self.btn(w.body, "OK", w.close).pack()

    def shutdown_dialog(self):
        w = Window(self, "Shut Down FreeCAS", 300, 220, 320, 120, resizable=False)
        tk.Label(w.body, text="Are you sure you want to end this session?", bg=self.t["face"], fg=self.t["text"], font=FONT).pack(pady=12)
        r = tk.Frame(w.body, bg=self.t["face"]); r.pack()
        self.btn(r, "Yes", self.shutdown).pack(side="left", padx=6); self.btn(r, "No", w.close).pack(side="left", padx=6)

    def shutdown(self):
        try: self.root.destroy()
        except tk.TclError: pass

    def load_apps(self):
        import desk98_apps
        self.apps = dict(desk98_apps.APPS)
        d = F.resolve("C:\\CAS\\APPS")
        if d and os.path.isdir(d):
            for fn in sorted(os.listdir(d)):
                if fn.lower().endswith(".py"):
                    try:
                        ns = {"__name__": "usrapp"}; exec(compile(open(os.path.join(d, fn)).read(), fn, "exec"), ns)
                        self.apps[ns.get("NAME", fn[:-3].title())] = (lambda desk, m=ns["main"]: m(desk))
                    except Exception as e: self.apps["!" + fn] = (lambda desk, e=e, fn=fn: desk.message("Application Error", "%s: %s" % (fn, e)))
        for n, entry in F_installed().items(): self.apps[n] = entry

    def launch(self, name):
        fn = self.apps.get(name)
        if not fn: return self.message("FreeCAS", "No such application: " + name)
        try: fn(self)
        except Exception as e: self.message("Application Error", "%s: %s: %s" % (name, type(e).__name__, e))

    def launch_with(self, name, path):
        import desk98_apps as A
        fn = {"Image Viewer": A.image_viewer, "FCL IDE": A.fcl_ide, "Notepad": A.notepad}.get(name)
        try: fn(self, path)
        except Exception as e: self.message("Application Error", "%s: %s" % (name, e))

    def launch_package(self, name):
        import fccmd, fcl, io
        info = fcr.get("Packages\\" + name.upper())
        f = os.path.join(fccmd.pkg_dir(), name.upper(), (info or {}).get("entry", ""))
        if not info or not os.path.isfile(f): return self.message("Package", "Package files for %s are missing." % name)
        if not f.lower().endswith((".fcl", ".fcb")): return self.message("Package", "Entry %s is not an FCL program." % info["entry"])
        buf = io.StringIO()
        try: fcl.run_source(open(f).read(), f, buf.write)
        except Exception as e: buf.write("Error: %s\n" % e)
        w = Window(self, name, 200, 100, 380, 240); x = tk.Text(w.body, font=("Courier", 10), bg=self.t["bg"], fg=self.t["text"])
        x.pack(fill="both", expand=True); x.insert("1.0", buf.getvalue() or "(no output)")

    def run(self):
        self.root.mainloop()


def F_installed():
    """Packages installed with FCPACK that declare an FCL entry appear as launchable programs."""
    out = {}
    for n, info in (fcr.get("Packages", {}) or {}).items():
        out[n] = (lambda desk, n=n: desk.launch_package(n))
    return out


class Window:
    """Self-drawn window with drag, resize (bottom-right grip), minimize, maximize and close; shown on the taskbar."""
    MIN_W, MIN_H = 160, 90

    def __init__(self, desk, title, x, y, w, h, resizable=True):
        self.desk, self.title, self.resizable = desk, title, resizable
        t = desk.t; self.t = t; self.max = False; self.mini = False; self.geo = (x, y, w, h)
        self.f = tk.Frame(desk.area, bg=t["face"], bd=3, relief="raised", width=w, height=h)
        self.f.place(x=x, y=y); self.f.pack_propagate(False)
        self.bar = tk.Frame(self.f, bg=t["title"]); self.bar.pack(fill="x")
        self.lbl = tk.Label(self.bar, text=title, bg=t["title"], fg=t["titlefg"], font=BOLD, anchor="w"); self.lbl.pack(side="left", fill="x", expand=True, padx=3)
        for sym, fn in (("x", self.close), ("▢", self.toggle_max), ("_", self.minimize)):
            if sym == "▢" and not resizable: continue
            tk.Button(self.bar, text=sym, width=2, font=("Helvetica", 7, "bold"), bg=t["face"], fg=t["text"], relief="raised", bd=2, command=fn).pack(side="right", padx=1, pady=1)
        for wd in (self.bar, self.lbl): wd.bind("<Button-1>", self.start); wd.bind("<B1-Motion>", self.drag); wd.bind("<Double-Button-1>", lambda e: self.toggle_max())
        self.body = tk.Frame(self.f, bg=t["face"]); self.body.pack(fill="both", expand=True)
        if resizable:
            g = tk.Label(self.f, text="◢", bg=t["face"], fg=t["text"], cursor="bottom_right_corner", font=("Helvetica", 7))
            g.place(relx=1.0, rely=1.0, anchor="se"); g.bind("<B1-Motion>", self.resize); g.bind("<Button-1>", self.start)
        self.f.bind("<Button-1>", lambda e: self.raise_())
        self.task = tk.Button(desk.tasks, text=title[:20], font=FONT, bg=t["face"], fg=t["text"], relief="sunken", width=16, command=self.taskclick)
        self.task.pack(side="left", padx=1)
        self.on_close = None; desk.wins.append(self); self.raise_()

    def raise_(self):
        if self.mini: self.f.place(x=self.geo[0], y=self.geo[1]); self.mini = False
        self.f.lift(); self.desk.close_menu()

    def start(self, e):
        self.raise_(); self.ox, self.oy = e.x_root - self.f.winfo_x(), e.y_root - self.f.winfo_y()
        self.sw, self.sh, self.sx, self.sy = self.f.winfo_width(), self.f.winfo_height(), e.x_root, e.y_root

    def drag(self, e):
        if self.max: return
        x, y = max(0, e.x_root - self.ox), max(0, e.y_root - self.oy); self.f.place(x=x, y=y)
        self.geo = (x, y, self.f.winfo_width(), self.f.winfo_height())

    def resize(self, e):
        w = max(self.MIN_W, self.sw + e.x_root - self.sx); h = max(self.MIN_H, self.sh + e.y_root - self.sy)
        self.f.place(width=w, height=h); self.f.configure(width=w, height=h); self.geo = (self.f.winfo_x(), self.f.winfo_y(), w, h)

    def toggle_max(self):
        if self.max:
            x, y, w, h = self.geo; self.f.place(x=x, y=y, width=w, height=h); self.f.configure(width=w, height=h); self.max = False
        else:
            self.geo = (self.f.winfo_x(), self.f.winfo_y(), self.f.winfo_width(), self.f.winfo_height())
            W, H = self.desk.area.winfo_width(), self.desk.area.winfo_height()
            self.f.place(x=0, y=0, width=W, height=H); self.f.configure(width=W, height=H); self.max = True
        self.f.lift()

    def minimize(self):
        self.mini = True; self.f.place_forget(); self.task.config(relief="raised")

    def taskclick(self):
        if self.mini: self.f.place(x=self.geo[0], y=self.geo[1]); self.mini = False; self.f.lift()
        else: self.minimize()

    def close(self):
        if self.on_close: self.on_close()
        self.task.destroy(); self.f.destroy()
        if self in self.desk.wins: self.desk.wins.remove(self)


def main():
    Desk98().run()
