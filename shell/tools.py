"""FreeCAS programming tools: EDIT (line editor), PY (run a Python program), BASIC (interpreter)."""
import os, sys, re, subprocess, resource
import freecas as F


def _file(a, cmd):
    if not a:
        F.err("Required parameter missing"); return None
    r = F.resolve(a[0])
    if r is None:
        F.err("Invalid path"); return None
    return r


def cmd_edit(a):
    p = _file(a, "EDIT")
    if not p: return
    lines = open(p, errors="replace").read().split("\n") if os.path.isfile(p) else []
    if lines and lines[-1] == "": lines.pop()
    print("FreeCAS EDIT - %s  (H = help)" % a[0].upper())
    def show():
        for i, l in enumerate(lines, 1): print("%3d: %s" % (i, l))
    while True:
        try: c = input("*")
        except EOFError: return
        u = c.strip(); op = u[:1].upper(); rest = u[1:].lstrip()
        if op == "H": print("L list | A append mode (end with a single .) | I n insert before n | n text replace line n\n D n delete line n | S save | Q quit | X save and quit")
        elif op == "L": show()
        elif op in ("A", "I"):
            at = len(lines)
            if op == "I":
                try: at = int(rest) - 1
                except ValueError: print("Usage: I n"); continue
            while True:
                try: t = input("%3d> " % (at + 1))
                except EOFError: break
                if t == ".": break
                lines.insert(at, t); at += 1
        elif op == "D":
            try: del lines[int(rest) - 1]
            except (ValueError, IndexError): print("Bad line number")
        elif op in ("S", "X"):
            open(p, "w").write("\n".join(lines) + ("\n" if lines else "")); print("Saved %d lines." % len(lines))
            if op == "X": return
        elif op == "Q": return
        else:
            m = re.match(r"(\d+)\s?(.*)", u)
            if m and 1 <= int(m[1]) <= len(lines): lines[int(m[1]) - 1] = m[2]
            elif m and int(m[1]) == len(lines) + 1: lines.append(m[2])
            elif u: print("?  (H for help)")


def _limits():
    resource.setrlimit(resource.RLIMIT_CPU, (15, 15))
    resource.setrlimit(resource.RLIMIT_AS, (512 << 20, 512 << 20))
    resource.setrlimit(resource.RLIMIT_NPROC, (64, 64))
    resource.setrlimit(resource.RLIMIT_FSIZE, (20 << 20, 20 << 20))


def cmd_py(a):
    p = _file(a, "PY")
    if not p: return
    if not os.path.isfile(p): F.err("File not found"); return
    try:
        sys.stdout.flush()
        subprocess.run([sys.executable, "-I", p] + a[1:], cwd=F.cwd, timeout=60, preexec_fn=_limits)
    except subprocess.TimeoutExpired:
        F.err("Program timed out (60 s limit)")


class Basic:
    def __init__(self): self.prog = {}
    def ev(self, e, v):
        e = re.sub(r"<>", "!=", e)
        e = re.sub(r"(?<![<>!=])=(?!=)", "==", e)
        e = re.sub(r"\bAND\b", " and ", e, flags=re.I); e = re.sub(r"\bOR\b", " or ", e, flags=re.I)
        e = re.sub(r"\bRND\(", "_rnd(", e, flags=re.I); e = re.sub(r"\bINT\(", "_int(", e, flags=re.I)
        import random
        env = {"_rnd": lambda n: random.random() * (n or 1), "_int": lambda x: int(x), "__builtins__": {}}
        env.update({k.upper(): x for k, x in v.items()})
        return eval(e.upper() if '"' not in e else e, env)
    def run(self):
        keys = sorted(self.prog); pc = 0; v = {}; stack = []; loops = {}
        idx = {k: i for i, k in enumerate(keys)}
        def go(n):
            if n not in idx: raise RuntimeError("Undefined line %d" % n)
            return idx[n]
        steps = 0; pend = []
        while pc < len(keys):
            steps += 1
            if steps > 2_000_000: print("Program stopped (step limit)"); return
            if pend: st = pend.pop(); ln = keys[pc - 1]
            else: ln = keys[pc]; st = self.prog[ln].strip(); pc += 1
            m = re.match(r"([A-Za-z]+)\s*(.*)", st); kw = m[1].upper() if m else ""; arg = m[2] if m else st
            try:
                if kw == "REM" or not st: continue
                elif kw == "PRINT":
                    out = ""
                    for part in re.findall(r'"[^"]*"|[^;,]+|[;,]', arg):
                        if part in ";,": continue
                        out += part[1:-1] if part.startswith('"') else str(self.ev(part, v))
                    print(out)
                elif kw == "INPUT":
                    name = arg.split(",")[-1].strip().upper(); t = input("? ")
                    try: v[name] = float(t) if "." in t else int(t)
                    except ValueError: v[name] = t
                elif kw == "LET": n, _, e = arg.partition("="); v[n.strip().upper()] = self.ev(e, v)
                elif kw == "GOTO": pc = go(int(arg))
                elif kw == "GOSUB": stack.append(pc); pc = go(int(arg))
                elif kw == "RETURN": pc = stack.pop()
                elif kw == "END": return
                elif kw == "IF":
                    c, t = re.split(r"\bTHEN\b", arg, 1, flags=re.I)
                    if self.ev(c, v):
                        t = t.strip()
                        if t.isdigit(): pc = go(int(t))
                        else: pend.append(t)
                elif kw == "FOR":
                    mm = re.match(r"(\w+)\s*=\s*(.+?)\s+TO\s+(.+?)(?:\s+STEP\s+(.+))?$", arg, re.I)
                    n = mm[1].upper(); v[n] = self.ev(mm[2], v)
                    loops[n] = (pc, self.ev(mm[3], v), self.ev(mm[4], v) if mm[4] else 1)
                elif kw == "NEXT":
                    n = arg.strip().upper(); start, lim, stp = loops[n]; v[n] += stp
                    if (stp > 0 and v[n] <= lim) or (stp < 0 and v[n] >= lim): pc = start
                else: v[kw] = self.ev(st.partition("=")[2], v)
            except (EOFError, KeyboardInterrupt): return
            except Exception as e: print("Error in %d: %s" % (ln, e)); return

def cmd_basic(a):
    b = Basic()
    def load(p):
        for l in open(p, errors="replace").read().splitlines():
            m = re.match(r"\s*(\d+)\s?(.*)", l)
            if m: b.prog[int(m[1])] = m[2]
    if a:
        r = F.resolve(a[0])
        if not r or not os.path.isfile(r): F.err("File not found"); return
        load(r); b.run(); return
    print("FreeCAS BASIC 1.0 - RUN, LIST, NEW, LOAD f, SAVE f, SYSTEM")
    while True:
        try: l = input("Ok\n")
        except EOFError: return
        u = l.strip(); w = u.upper().split()
        m = re.match(r"(\d+)\s?(.*)", u)
        if m:
            if m[2]: b.prog[int(m[1])] = m[2]
            else: b.prog.pop(int(m[1]), None)
        elif not w: continue
        elif w[0] == "RUN": b.run()
        elif w[0] == "LIST":
            for k in sorted(b.prog): print(k, b.prog[k])
        elif w[0] == "NEW": b.prog.clear()
        elif w[0] in ("SYSTEM", "QUIT", "BYE"): return
        elif w[0] in ("LOAD", "SAVE") and len(w) > 1:
            r = F.resolve(u.split()[1])
            if not r: F.err("Invalid path"); continue
            if w[0] == "LOAD":
                if os.path.isfile(r): b.prog.clear(); load(r)
                else: F.err("File not found")
            else: open(r, "w").write("\n".join("%d %s" % (k, b.prog[k]) for k in sorted(b.prog)) + "\n")
        else: print("Syntax error")


TOOLS = {"EDIT": cmd_edit, "PY": cmd_py, "PYTHON": cmd_py, "BASIC": cmd_basic}
import fccmd; TOOLS.update(fccmd.FC)

import syscmd; TOOLS.update(syscmd.SYS)
