"""Applications for the CAS desktop."""
import os, time, random, tkinter as tk
import freecas as F
from cas import Win, button, sunken, GRAY, WHITE, BLACK, NAVY, DARK, FONT, BOLD, MONO


def notepad(desk, path=None):
    w = Win(desk, "Notepad - " + (os.path.basename(path) if path else "(Untitled)"), 120, 60, 460, 320)
    tb = tk.Frame(w.body, bg=GRAY); tb.pack(fill="x")
    t = tk.Text(w.body, font=MONO, bg=WHITE, fg=BLACK, bd=2, relief="sunken", wrap="word")
    t.pack(fill="both", expand=True)
    if path and os.path.isfile(path):
        t.insert("1.0", open(path, errors="replace").read())
    state = {"path": path}
    def save():
        p = state["path"]
        if not p:
            p = os.path.join(F.ROOT, "NOTE%d.TXT" % random.randint(1, 999)); state["path"] = p
        open(p, "w").write(t.get("1.0", "end-1c"))
        w.lbl.config(text="Notepad - " + os.path.basename(p))
    button(tb, "Save", save).pack(side="left", padx=2, pady=2)
    button(tb, "Clear", lambda: t.delete("1.0", "end")).pack(side="left", padx=2)
    button(tb, "Close", w.close).pack(side="right", padx=2)


def calculator(desk):
    w = Win(desk, "Calculator", 200, 80, 220, 280)
    v = tk.StringVar(value="0")
    tk.Label(w.body, textvariable=v, anchor="e", bg=WHITE, bd=2, relief="sunken", font=("Courier", 14)).pack(fill="x", padx=6, pady=6)
    g = tk.Frame(w.body, bg=GRAY); g.pack()
    st = {"s": ""}
    def key(k):
        if k == "C": st["s"] = ""; v.set("0"); return
        if k == "=":
            try: r = F.EXTRA_EVAL(st["s"]) if hasattr(F, "EXTRA_EVAL") else eval(st["s"], {"__builtins__": {}}, {})
            except Exception: r = "Error"
            v.set(str(r)); st["s"] = str(r) if r != "Error" else ""; return
        st["s"] += k; v.set(st["s"])
    rows = ["789/", "456*", "123-", "0.C+"]
    for r, row in enumerate(rows):
        for c, k in enumerate(row):
            button(g, k, lambda k=k: key(k), width=4, height=1).grid(row=r, column=c, padx=2, pady=2)
    button(g, "=", lambda: key("="), width=21).grid(row=4, column=0, columnspan=4, padx=2, pady=2)


def clock(desk):
    w = Win(desk, "Clock", 260, 100, 200, 90)
    l = tk.Label(w.body, bg=GRAY, font=("Courier", 20, "bold")); l.pack(expand=True)
    def tick():
        try: l.config(text=time.strftime("%H:%M:%S")); l.after(1000, tick)
        except tk.TclError: pass
    tick()


def about(desk):
    w = Win(desk, "About CAS", 180, 90, 340, 210)
    tk.Label(w.body, text="FreeCAS", bg=GRAY, font=("Helvetica", 18, "bold")).pack(pady=(14, 0))
    tk.Label(w.body, text="Compute Architectural System", bg=GRAY, font=FONT).pack()
    tk.Label(w.body, text="CAS Desktop Version 1.0", bg=GRAY, font=FONT).pack(pady=4)
    tk.Label(w.body, text="(C) 2026 Canyon Lake Labs. All rights reserved.\nProprietary software - not free software.\nSee LICENSE.TXT.", bg=GRAY, font=("Helvetica", 8)).pack()
    button(w.body, "OK", w.close, width=8).pack(pady=8)


def control_panel(desk):
    w = Win(desk, "Control Panel", 150, 70, 300, 200)
    tk.Label(w.body, text="Desktop colour", bg=GRAY, font=BOLD).pack(pady=8)
    for name, col in (("Teal", "#008080"), ("Navy", "#000080"), ("Green", "#006000"), ("Gray", "#808080"), ("Purple", "#600060")):
        button(w.body, name, lambda c=col: desk.root.configure(bg=c), width=12).pack(pady=1)


def file_manager(desk):
    w = Win(desk, "File Manager", 60, 40, 480, 340)
    st = {"dir": F.ROOT}
    head = tk.Label(w.body, anchor="w", bg=GRAY, font=BOLD); head.pack(fill="x")
    fr = sunken(w.body); fr.pack(fill="both", expand=True, padx=4, pady=4)
    lb = tk.Listbox(fr, font=MONO, bg=WHITE, bd=0, activestyle="none", selectbackground=NAVY)
    lb.pack(fill="both", expand=True)
    def show():
        lb.delete(0, "end")
        rel = os.path.relpath(st["dir"], F.ROOT)
        head.config(text="C:\\" + ("" if rel == "." else rel.replace("/", "\\").upper()))
        if st["dir"] != F.ROOT: lb.insert("end", "[..]")
        for n in sorted(os.listdir(st["dir"]), key=str.lower):
            lb.insert("end", "[%s]" % n.upper() if os.path.isdir(os.path.join(st["dir"], n)) else n.upper())
    def opn(e=None):
        s = lb.get("active")
        if s == "[..]": st["dir"] = os.path.dirname(st["dir"]); show(); return
        name = s.strip("[]")
        real = next((n for n in os.listdir(st["dir"]) if n.upper() == name), None)
        if not real: return
        p = os.path.join(st["dir"], real)
        if os.path.isdir(p): st["dir"] = p; show()
        else: notepad(desk, p)
    lb.bind("<Double-Button-1>", opn); lb.bind("<Return>", opn)
    show()


def terminal(desk):
    w = Win(desk, "FreeCAS Prompt", 100, 50, 480, 300)
    import io, sys
    out = tk.Text(w.body, font=MONO, bg=BLACK, fg="#c0c0c0", insertbackground="#c0c0c0", bd=0, wrap="char")
    out.pack(fill="both", expand=True)
    def prompt(): out.insert("end", F.prompt_text()); out.mark_set("lim", "end-1c"); out.mark_gravity("lim", "left"); out.see("end")
    def enter(e):
        line = out.get("lim", "end-1c"); out.insert("end", "\n")
        old, sys.stdout = sys.stdout, io.StringIO()
        try: F.run_line(line)
        except SystemExit: pass
        finally: txt, sys.stdout = sys.stdout.getvalue(), old
        out.insert("end", txt.replace("\x1b[2J\x1b[H", "")); prompt(); return "break"
    out.bind("<Return>", enter)
    out.bind("<BackSpace>", lambda e: "break" if out.compare("insert", "<=", "lim") else None)
    prompt(); out.focus_set()


def paint(desk):
    w = Win(desk, "Paintbrush", 90, 40, 440, 340)
    st = {"c": BLACK}
    bar = tk.Frame(w.body, bg=GRAY); bar.pack(fill="x")
    for c in ("black", "red", "blue", "green", "yellow", "white"):
        tk.Button(bar, bg=c, width=2, command=lambda c=c: st.update(c=c), relief="raised").pack(side="left", padx=1, pady=2)
    cv = tk.Canvas(w.body, bg=WHITE, bd=2, relief="sunken", highlightthickness=0); cv.pack(fill="both", expand=True)
    last = {}
    def draw(e):
        if last: cv.create_line(last["x"], last["y"], e.x, e.y, fill=st["c"], width=3, capstyle="round")
        last.update(x=e.x, y=e.y)
    cv.bind("<B1-Motion>", draw); cv.bind("<ButtonRelease-1>", lambda e: last.clear())
    button(bar, "Clear", lambda: cv.delete("all")).pack(side="right", padx=2)


from cas_games import minesweeper, snake, solitaire

APPS = {"Notepad": notepad, "Calculator": calculator, "Clock": clock, "About CAS": about,
        "Control Panel": control_panel, "File Manager": file_manager, "Terminal": terminal, "Paint": paint,
        "Minesweeper": minesweeper, "Snake": snake, "Memory": solitaire}
