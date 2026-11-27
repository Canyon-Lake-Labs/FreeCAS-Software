"""CAS - the FreeCAS graphical desktop (Windows 3.1 style). Proprietary software of Canyon Lake Labs."""
import os, time, random, tkinter as tk
import freecas as F

GRAY, WHITE, BLACK, NAVY, TEAL = "#c0c0c0", "#ffffff", "#000000", "#000080", "#008080"
DARK = "#808080"
FONT = ("Helvetica", 10)
BOLD = ("Helvetica", 10, "bold")
MONO = ("Courier", 11)


class Win:
    """A self-drawn window: title bar, system box, close, body frame. Draggable."""
    def __init__(self, desk, title, x, y, w, h, closable=True):
        self.desk, self.title = desk, title
        self.f = tk.Frame(desk.root, bg=GRAY, bd=3, relief="raised", width=w, height=h)
        self.f.place(x=x, y=y)
        self.f.pack_propagate(False)
        self.bar = tk.Frame(self.f, bg=NAVY)
        self.bar.pack(fill="x")
        sysb = tk.Label(self.bar, text="-", bg=GRAY, relief="raised", bd=2, width=2, font=FONT)
        sysb.pack(side="left", padx=1, pady=1)
        self.lbl = tk.Label(self.bar, text=title, bg=NAVY, fg=WHITE, font=BOLD)
        self.lbl.pack(side="left", expand=True, fill="x")
        mx = tk.Label(self.bar, text="▲", bg=GRAY, relief="raised", bd=2, width=2, font=("Helvetica", 7))
        mx.pack(side="right", padx=1, pady=1)
        sysb.bind("<Button-1>", lambda e: self.close() if closable else None)
        for wd in (self.bar, self.lbl):
            wd.bind("<Button-1>", self.start)
            wd.bind("<B1-Motion>", self.drag)
        self.f.bind("<Button-1>", lambda e: self.raise_())
        self.body = tk.Frame(self.f, bg=GRAY)
        self.body.pack(fill="both", expand=True)
        desk.wins.append(self)
        self.on_close = None

    def raise_(self):
        self.f.lift()

    def start(self, e):
        self.raise_()
        self.ox, self.oy = e.x_root - self.f.winfo_x(), e.y_root - self.f.winfo_y()

    def drag(self, e):
        self.f.place(x=max(0, e.x_root - self.ox), y=max(0, e.y_root - self.oy))

    def close(self):
        if self.on_close:
            self.on_close()
        self.f.destroy()
        if self in self.desk.wins:
            self.desk.wins.remove(self)


def sunken(parent, **kw):
    return tk.Frame(parent, bg=kw.pop("bg", WHITE), bd=2, relief="sunken", **kw)


def button(parent, text, cmd, **kw):
    return tk.Button(parent, text=text, command=cmd, bg=GRAY, relief="raised", bd=2,
                     font=FONT, activebackground=GRAY, highlightthickness=0, **kw)


class Desktop:
    def __init__(self, shell=True):
        self.root = tk.Tk()
        self.root.title("CAS")
        self.root.overrideredirect(True)
        self.root.geometry("%dx%d+0+0" % (self.root.winfo_screenwidth(), self.root.winfo_screenheight()))
        self.root.configure(bg=TEAL)
        self.root.bind("<Alt-F4>", lambda e: self.quit())
        self.wins = []
        self.icons = {}
        self.menubar()
        self.pm = None
        from cas_apps import APPS
        self.apps = dict(APPS)
        self.load_user_apps()
        if shell:
            self.open_program_manager()

    def load_user_apps(self):
        """Load C:\\CAS\\APPS\\*.PY. A broken app never takes the desktop down."""
        self.user = []
        d = F.resolve("C:\\CAS\\APPS")
        if not d or not os.path.isdir(d):
            return
        for fn in sorted(os.listdir(d)):
            if not fn.lower().endswith(".py"):
                continue
            try:
                ns = {"__name__": "casapp_" + fn[:-3]}
                exec(compile(open(os.path.join(d, fn)).read(), fn, "exec"), ns)
                name = ns.get("NAME", fn[:-3].title())
                self.apps[name] = (lambda desk, m=ns["main"]: self.guard(m, desk))
                self.user.append(name)
            except Exception as e:
                self.user.append("!" + fn)
                self.apps["!" + fn] = (lambda desk, e=e, fn=fn: self.error(fn, e))

    def guard(self, fn, *a):
        try:
            return fn(*a)
        except Exception as e:
            self.error(getattr(fn, "__module__", "app"), e)

    def error(self, who, e):
        w = Win(self, "Application Error", 200, 140, 360, 130)
        tk.Label(w.body, text="%s\n%s: %s" % (who, type(e).__name__, e), bg=GRAY, font=FONT, wraplength=330).pack(pady=8)
        button(w.body, "OK", w.close, width=8).pack()

    def menubar(self):
        mb = tk.Frame(self.root, bg=GRAY, bd=1, relief="raised")
        mb.pack(side="bottom", fill="x")
        tk.Label(mb, text="CAS 1.0 - Canyon Lake Labs", bg=GRAY, font=FONT).pack(side="left", padx=8)
        self.clock = tk.Label(mb, bg=GRAY, font=FONT)
        self.clock.pack(side="right", padx=8)
        button(mb, "Exit CAS", self.quit_dialog).pack(side="right", padx=4, pady=1)
        self.tick()

    def tick(self):
        self.clock.config(text=time.strftime("%I:%M %p"))
        self.root.after(15000, self.tick)

    def quit_dialog(self):
        w = Win(self, "Exit CAS", 250, 150, 300, 110)
        tk.Label(w.body, text="This will end your CAS session.", bg=GRAY, font=FONT).pack(pady=10)
        r = tk.Frame(w.body, bg=GRAY); r.pack()
        button(r, "OK", self.quit, width=8).pack(side="left", padx=6)
        button(r, "Cancel", w.close, width=8).pack(side="left", padx=6)

    def quit(self):
        self.root.destroy()

    def open_program_manager(self):
        w = Win(self, "Program Manager", 20, 20, 520, 330, closable=False)
        self.pm = w
        groups = [("Main", ["File Manager", "Control Panel", "Clock", "Calculator", "Notepad"]),
                  ("Games", ["Minesweeper", "Snake", "Memory"]),
                  ("Accessories", ["Terminal", "Paint", "About CAS"])]
        if self.user:
            groups.append(("User Apps", self.user))
        for i, (name, items) in enumerate(groups):
            g = Win_group(self, w, name, 10 + i * 20, 10 + i * 20, items)

    def launch(self, name):
        fn = self.apps.get(name)
        if fn:
            fn(self)

    def run(self):
        self.root.mainloop()


def Win_group(desk, pm, name, x, y, items):
    """A group window living inside Program Manager's body."""
    f = tk.Frame(pm.body, bg=GRAY, bd=2, relief="raised", width=300, height=170)
    f.place(x=x, y=y); f.pack_propagate(False)
    tk.Label(f, text=name, bg=GRAY if False else NAVY, fg=WHITE, font=BOLD).pack(fill="x")
    body = tk.Frame(f, bg=WHITE); body.pack(fill="both", expand=True)
    f.bind("<Button-1>", lambda e: f.lift())
    for n, it in enumerate(items):
        c = tk.Frame(body, bg=WHITE)
        c.grid(row=n // 4, column=n % 4, padx=6, pady=6)
        ic = tk.Label(c, text=it[0], bg=NAVY, fg=WHITE, width=3, height=1, font=("Helvetica", 14, "bold"))
        ic.pack()
        lb = tk.Label(c, text=it, bg=WHITE, font=("Helvetica", 8), wraplength=64)
        lb.pack()
        for wd in (ic, lb):
            wd.bind("<Double-Button-1>", lambda e, n=it: desk.launch(n))
    return f


def desktop_files():
    d = F.resolve("C:\\CAS\\DESKTOPS")
    if not d or not os.path.isdir(d):
        return {}
    return {f[:-3].upper(): os.path.join(d, f) for f in sorted(os.listdir(d)) if f.lower().endswith(".py")}


def main(which=None):
    if which and which.upper() != "DEFAULT":
        files = desktop_files()
        f = files.get(which.upper().replace(".PY", ""))
        if not f:
            print("Desktop not found: " + which); return
        ns = {"__name__": "casdesktop"}
        exec(compile(open(f).read(), f, "exec"), ns)
        d = Desktop(shell=False)
        try:
            ns["build"](d)
        except Exception as e:
            d.error(which, e)
        d.run()
        return
    Desktop().run()
