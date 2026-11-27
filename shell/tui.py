"""FCSHELL - FreeCAS text-mode GUI (curses). Two-pane file manager, viewer, editor, command line."""
import os, io, shutil, curses, contextlib
import freecas as F
import core

KEYS = "F1Help F2Cmd F3View F4Edit F5Copy F6Move F7MkDir F8Del F9Menu F10Quit"
HELP = ["FCSHELL keys", "", "Tab        switch panel", "Enter      open folder / run .FCL .BAT / view file",
        "Backspace  parent folder", "F1 Help   F2 run a shell command   F3 view   F4 edit",
        "F5 copy to other panel   F6 move   F7 make folder   F8 delete",
        "F9 menu   F10 quit", "", "Editor: arrows move, Ctrl-S save, Esc leave",
        "Permissions are policy-only (see README)."]


def parent(p):
    d, rest = p[:2], p[2:].strip("\\")
    return d + "\\" + "\\".join(rest.split("\\")[:-1]) if "\\" in rest else d + "\\"


def join(p, n): return p.rstrip("\\") + "\\" + n


def listing(p):
    r = F.resolve(p)
    if not r or not os.path.isdir(r): return []
    ents = sorted(os.listdir(r), key=str.lower)
    dirs = [e for e in ents if os.path.isdir(os.path.join(r, e))]
    files = [e for e in ents if e not in dirs]
    return [".."] + [d.upper() for d in dirs] + [f.upper() for f in files]


def is_dir(p):
    r = F.resolve(p); return bool(r) and os.path.isdir(r)


def capture(line):
    buf = io.StringIO()
    with contextlib.redirect_stdout(buf):
        try: F.run_line(line)
        except SystemExit: pass
    return buf.getvalue().replace("\x1b[2J\x1b[H", "").splitlines() or ["(no output)"]


def msg(s, text):
    h, w = s.getmaxyx(); s.addstr(h - 2, 0, (" " + text + " ")[:w - 1].ljust(w - 1), curses.A_REVERSE); s.refresh(); s.getch()


def ask(s, label, default=""):
    h, w = s.getmaxyx(); buf = list(default); curses.curs_set(1)
    while True:
        s.addstr(h - 2, 0, (label + " " + "".join(buf)).ljust(w - 1)[:w - 1], curses.A_REVERSE); s.refresh()
        k = s.getch()
        if k in (10, 13): curses.curs_set(0); return "".join(buf).strip()
        if k == 27: curses.curs_set(0); return None
        if k in (8, 127, curses.KEY_BACKSPACE) and buf: buf.pop()
        elif 32 <= k < 127: buf.append(chr(k))


def pager(s, title, lines):
    top = 0
    while True:
        h, w = s.getmaxyx(); s.erase()
        s.addstr(0, 0, (" " + title)[:w - 1].ljust(w - 1), curses.A_REVERSE)
        for i, ln in enumerate(lines[top:top + h - 2]): s.addstr(1 + i, 0, ln.replace("\t", "    ")[:w - 1])
        s.addstr(h - 1, 0, " Up/Down/PgUp/PgDn scroll, any other key = close"[:w - 1], curses.A_REVERSE); s.refresh()
        k = s.getch()
        if k == curses.KEY_DOWN: top = min(top + 1, max(0, len(lines) - 1))
        elif k == curses.KEY_UP: top = max(0, top - 1)
        elif k == curses.KEY_NPAGE: top = min(top + h - 3, max(0, len(lines) - 1))
        elif k == curses.KEY_PPAGE: top = max(0, top - h + 3)
        else: return


def editor(s, path):
    r = F.resolve(path)
    lines = open(r, errors="replace").read().split("\n") if r and os.path.isfile(r) else [""]
    y = x = top = 0; dirty = False; note = ""; curses.curs_set(1)
    while True:
        h, w = s.getmaxyx(); s.erase()
        s.addstr(0, 0, (" EDIT %s%s   Ctrl-S save  Esc exit" % (path, "*" if dirty else "")).ljust(w - 1)[:w - 1], curses.A_REVERSE)
        if y < top: top = y
        if y >= top + h - 2: top = y - h + 3
        for i, ln in enumerate(lines[top:top + h - 2]): s.addstr(1 + i, 0, ln[:w - 1])
        s.addstr(h - 1, 0, (" Ln %d Col %d  %s" % (y + 1, x + 1, note)).ljust(w - 1)[:w - 1], curses.A_REVERSE)
        s.move(1 + y - top, min(x, w - 1)); s.refresh(); k = s.getch(); note = ""
        if k == 27:
            if dirty:
                a = ask(s, "Unsaved changes. Leave anyway? (y/n)")
                if a != "y": continue
            curses.curs_set(0); return
        elif k == 19:
            if not r or not core.USERS.can_write(r): note = "Access denied"
            else: open(r, "w").write("\n".join(lines)); dirty = False; note = "Saved"
        elif k == curses.KEY_UP: y = max(0, y - 1); x = min(x, len(lines[y]))
        elif k == curses.KEY_DOWN: y = min(len(lines) - 1, y + 1); x = min(x, len(lines[y]))
        elif k == curses.KEY_LEFT: x = max(0, x - 1)
        elif k == curses.KEY_RIGHT: x = min(len(lines[y]), x + 1)
        elif k == curses.KEY_HOME: x = 0
        elif k == curses.KEY_END: x = len(lines[y])
        elif k in (10, 13): lines[y:y + 1] = [lines[y][:x], lines[y][x:]]; y += 1; x = 0; dirty = True
        elif k in (8, 127, curses.KEY_BACKSPACE):
            if x: lines[y] = lines[y][:x - 1] + lines[y][x:]; x -= 1; dirty = True
            elif y: x = len(lines[y - 1]); lines[y - 1] += lines.pop(y); y -= 1; dirty = True
        elif 32 <= k < 127: lines[y] = lines[y][:x] + chr(k) + lines[y][x:]; x += 1; dirty = True


class Panel:
    def __init__(self, path): self.path, self.sel, self.top, self.items = path, 0, 0, []; self.refresh()
    def refresh(self): self.items = listing(self.path); self.sel = min(self.sel, max(0, len(self.items) - 1))
    def cur(self): return self.items[self.sel] if self.items else None


def draw(s, panels, act):
    h, w = s.getmaxyx(); s.erase(); half = w // 2
    s.addstr(0, 0, " FCSHELL  Canyon Lake Labs  user: %s" % core.USERS.current, curses.A_REVERSE)
    if w > 37: s.addstr(0, 36, " " * (w - 38), curses.A_REVERSE)
    for i, p in enumerate(panels):
        x0, pw = i * half, half - 1 if i == 0 else w - half
        title = (" " + p.path + " ")[:pw - 2]
        s.addstr(1, x0, "[" + title.center(pw - 2, "-") + "]", curses.A_BOLD if i == act else 0)
        rows = h - 5
        if p.sel < p.top: p.top = p.sel
        if p.sel >= p.top + rows: p.top = p.sel - rows + 1
        for j, n in enumerate(p.items[p.top:p.top + rows]):
            d = n == ".." or is_dir(join(p.path, n)); t = ("\\" + n if d else n)
            attr = curses.A_REVERSE if (p.top + j == p.sel and i == act) else (curses.A_BOLD if d else 0)
            s.addstr(2 + j, x0 + 1, t[:pw - 2].ljust(pw - 2), attr)
    s.addstr(h - 1, 0, KEYS[:w - 1], curses.A_REVERSE)


def menu(s):
    items = ["Help", "View", "Edit", "Copy", "Move", "MkDir", "Delete", "Command", "Quit"]
    keys = [curses.KEY_F1, curses.KEY_F3, curses.KEY_F4, curses.KEY_F5, curses.KEY_F6, curses.KEY_F7, curses.KEY_F8, curses.KEY_F2, curses.KEY_F10]
    i = 0
    while True:
        for j, n in enumerate(items): s.addstr(2 + j, 2, (" %s " % n).ljust(14), curses.A_REVERSE if j == i else curses.A_BOLD)
        s.refresh(); k = s.getch()
        if k == curses.KEY_UP: i = (i - 1) % len(items)
        elif k == curses.KEY_DOWN: i = (i + 1) % len(items)
        elif k in (10, 13): return keys[i]
        elif k == 27: return None


def main(s):
    curses.curs_set(0); s.keypad(True)
    panels = [Panel("C:\\"), Panel("D:\\")]; act = 0
    while True:
        draw(s, panels, act); s.refresh(); k = s.getch()
        p, o = panels[act], panels[1 - act]; n = p.cur(); full = join(p.path, n) if n and n != ".." else None
        if k == curses.KEY_RESIZE: continue
        if k == curses.KEY_F9: k = menu(s) or 0
        if k == 9: act = 1 - act
        elif k == curses.KEY_UP: p.sel = max(0, p.sel - 1)
        elif k == curses.KEY_DOWN: p.sel = min(len(p.items) - 1, p.sel + 1)
        elif k == curses.KEY_PPAGE: p.sel = max(0, p.sel - 10)
        elif k == curses.KEY_NPAGE: p.sel = min(len(p.items) - 1, p.sel + 10)
        elif k in (8, 127, curses.KEY_BACKSPACE): p.path = parent(p.path); p.sel = 0; p.refresh()
        elif k in (10, 13) and n:
            if n == "..": p.path = parent(p.path); p.sel = 0; p.refresh()
            elif is_dir(full): p.path = full; p.sel = 0; p.refresh()
            elif n.endswith((".FCL", ".BAT", ".FCB")):
                pager(s, "Output: " + full, capture(("FCLRUN " if not n.endswith(".BAT") else "CALL ") + full))
            else: k = curses.KEY_F3
        if k == curses.KEY_F1: pager(s, "Help", HELP)
        elif k == curses.KEY_F2:
            c = ask(s, p.path + ">")
            if c: pager(s, "> " + c, capture(c)); [q.refresh() for q in panels]
        elif k == curses.KEY_F3 and full and not is_dir(full):
            try: pager(s, full, open(F.resolve(full), errors="replace").read().splitlines() or ["(empty file)"])
            except OSError as e: msg(s, str(e))
        elif k == curses.KEY_F4:
            name = full or ask(s, "New file name:")
            if name:
                if full is None: name = join(p.path, name)
                if is_dir(name): msg(s, "That is a folder."); continue
                editor(s, name); [q.refresh() for q in panels]
        elif k in (curses.KEY_F5, curses.KEY_F6) and full:
            dst = F.resolve(join(o.path, n)); src = F.resolve(full)
            if not core.USERS.can_write(dst): msg(s, "Access denied.")
            elif os.path.exists(dst): msg(s, "Target exists; not overwritten.")
            else:
                try:
                    (shutil.copytree if os.path.isdir(src) and k == curses.KEY_F5 else shutil.copy2 if k == curses.KEY_F5 else shutil.move)(src, dst)
                except Exception as e: msg(s, "Error: %s" % e)
            [q.refresh() for q in panels]
        elif k == curses.KEY_F7:
            nm = ask(s, "New folder name:")
            if nm:
                t = F.resolve(join(p.path, nm))
                if not t or not core.USERS.can_write(t): msg(s, "Access denied or bad name.")
                else: os.makedirs(t, exist_ok=True)
                [q.refresh() for q in panels]
        elif k == curses.KEY_F8 and full:
            if ask(s, "Delete %s? (y/n)" % n) == "y":
                t = F.resolve(full)
                if not core.USERS.can_write(t): msg(s, "Access denied.")
                else: shutil.rmtree(t) if os.path.isdir(t) else os.remove(t)
                [q.refresh() for q in panels]
        elif k == curses.KEY_F10: return


def run():
    curses.wrapper(main)
