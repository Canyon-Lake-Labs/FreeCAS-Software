"""Games for the CAS desktop."""
import random, tkinter as tk
from cas import Win, button, GRAY, WHITE, BLACK, NAVY, FONT, BOLD


def minesweeper(desk, n=9, mines=10):
    w = Win(desk, "Minesweeper", 220, 40, n * 30 + 24, n * 30 + 70)
    info = tk.Label(w.body, bg=GRAY, font=BOLD); info.pack()
    g = tk.Frame(w.body, bg=GRAY); g.pack()
    st = {}
    def new():
        for c in g.winfo_children(): c.destroy()
        cells = random.sample(range(n * n), mines)
        st.update(m=set(cells), open=set(), flag=set(), over=False, b={})
        info.config(text="Mines: %d  (right-click = flag)" % mines)
        for i in range(n * n):
            b = tk.Button(g, width=2, height=1, bg=GRAY, relief="raised", bd=2, font=BOLD, padx=0, pady=0)
            b.grid(row=i // n, column=i % n)
            b.bind("<Button-1>", lambda e, i=i: click(i)); b.bind("<Button-3>", lambda e, i=i: flag(i))
            st["b"][i] = b
    def nb(i):
        r, c = divmod(i, n)
        return [(r + a) * n + c + b for a in (-1, 0, 1) for b in (-1, 0, 1)
                if (a or b) and 0 <= r + a < n and 0 <= c + b < n]
    def flag(i):
        if st["over"] or i in st["open"]: return
        st["flag"] ^= {i}; st["b"][i].config(text="F" if i in st["flag"] else "", fg="red")
    def reveal(i):
        stack = [i]
        while stack:
            j = stack.pop()
            if j in st["open"] or j in st["flag"]: continue
            st["open"].add(j); k = sum(x in st["m"] for x in nb(j))
            st["b"][j].config(relief="sunken", text=str(k) if k else "")
            if not k: stack += nb(j)
    def click(i):
        if st["over"] or i in st["flag"]: return
        if i in st["m"]:
            st["over"] = True
            for m in st["m"]: st["b"][m].config(text="*", bg="red")
            info.config(text="BOOM! Game over."); return
        reveal(i)
        if len(st["open"]) == n * n - mines:
            st["over"] = True; info.config(text="You win!")
    button(w.body, "New game", new).pack(pady=2)
    new()


def snake(desk):
    S, N = 16, 20
    w = Win(desk, "Snake", 240, 30, S * N + 14, S * N + 60)
    cv = tk.Canvas(w.body, width=S * N, height=S * N, bg=BLACK, highlightthickness=0); cv.pack(pady=4)
    lab = tk.Label(w.body, text="Arrow keys", bg=GRAY, font=FONT); lab.pack()
    st = {}
    def reset():
        st.update(body=[(10, 10), (9, 10), (8, 10)], d=(1, 0), nd=(1, 0), food=(15, 10), alive=True, score=0)
    reset()
    def key(e):
        m = {"Up": (0, -1), "Down": (0, 1), "Left": (-1, 0), "Right": (1, 0)}.get(e.keysym)
        if m and (m[0] != -st["d"][0] or m[1] != -st["d"][1]): st["nd"] = m
        if e.keysym == "space" and not st["alive"]: reset(); step()
    desk.root.bind("<Key>", key)
    def step():
        if not st["alive"] or not cv.winfo_exists(): return
        st["d"] = st["nd"]; hx, hy = st["body"][0]; h = (hx + st["d"][0], hy + st["d"][1])
        if not (0 <= h[0] < N and 0 <= h[1] < N) or h in st["body"]:
            st["alive"] = False; lab.config(text="Game over: %d  (space to restart)" % st["score"]); return
        st["body"].insert(0, h)
        if h == st["food"]:
            st["score"] += 1; lab.config(text="Score: %d" % st["score"])
            while st["food"] in st["body"]: st["food"] = (random.randrange(N), random.randrange(N))
        else: st["body"].pop()
        cv.delete("all")
        fx, fy = st["food"]; cv.create_rectangle(fx * S, fy * S, fx * S + S, fy * S + S, fill="red")
        for x, y in st["body"]: cv.create_rectangle(x * S, y * S, x * S + S, y * S + S, fill="#00c000", outline=BLACK)
        cv.after(120, step)
    step()


def solitaire(desk):
    """Memory match card game (listed in the Games group)."""
    w = Win(desk, "Memory", 240, 50, 300, 330)
    info = tk.Label(w.body, bg=GRAY, font=BOLD); info.pack()
    g = tk.Frame(w.body, bg=GRAY); g.pack()
    st = {}
    def new():
        for c in g.winfo_children(): c.destroy()
        sym = list("ABCDEFGH") * 2; random.shuffle(sym)
        st.update(sym=sym, up=[], done=set(), moves=0, lock=False, b=[])
        info.config(text="Find the pairs")
        for i in range(16):
            b = tk.Button(g, text="?", width=4, height=2, bg=GRAY, font=BOLD, command=lambda i=i: flip(i))
            b.grid(row=i // 4, column=i % 4, padx=2, pady=2); st["b"].append(b)
    def flip(i):
        if st["lock"] or i in st["up"] or i in st["done"]: return
        st["b"][i].config(text=st["sym"][i]); st["up"].append(i)
        if len(st["up"]) == 2:
            a, b = st["up"]; st["moves"] += 1
            if st["sym"][a] == st["sym"][b]:
                st["done"] |= {a, b}; st["up"] = []
                if len(st["done"]) == 16: info.config(text="Done in %d moves!" % st["moves"])
            else:
                st["lock"] = True
                def back():
                    for j in (a, b):
                        if st["b"][j].winfo_exists(): st["b"][j].config(text="?")
                    st["up"] = []; st["lock"] = False
                g.after(700, back)
    button(w.body, "New game", new).pack(pady=4)
    new()
