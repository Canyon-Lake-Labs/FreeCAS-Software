"""FCL - FreeCAS Command Language. Lexer, parser, semantic check, bytecode compiler, stack VM, stdlib.
(C) Canyon Lake Labs. Source .fcl -> bytecode .fcb (JSON container)."""
import os, re, json, time, math

FCL_VERSION = "1.0"
KEYWORDS = {"SYSTEM", "LET", "CONST", "PRINT", "IF", "THEN", "ELSEIF", "ELSE", "ENDIF", "WHILE", "DO", "ENDWHILE",
            "FOR", "TO", "STEP", "ENDFOR", "FUNC", "ENDFUNC", "RETURN", "TRY", "CATCH", "ENDTRY", "THROW",
            "IMPORT", "BREAK", "CONTINUE", "AND", "OR", "NOT", "TRUE", "FALSE", "NULL", "REM"}
NAMESPACES = {"SYSTEM", "WINDOW", "DESKTOP", "FILE", "MATH", "STR", "ARRAY", "NET"}
TYPES = {"NUMBER", "STRING", "BOOL", "ARRAY", "STRUCT", "NULL", "ANY"}


class FCLError(Exception):
    def __init__(self, msg, line=0, file="<fcl>"):
        Exception.__init__(self, msg)
        self.msg, self.line, self.file = msg, line, file

    def __str__(self):
        return "%s(%d): %s" % (self.file, self.line, self.msg)


# ---------------------------------------------------------------- lexer
TOKEN = re.compile(r'''\s*(?:(?P<num>\d+\.\d+|\d+)|(?P<str>"(?:[^"\\]|\\.)*")|(?P<id>[A-Za-z_][A-Za-z0-9_]*)'''
                   r'''|(?P<op>==|!=|<>|<=|>=|[-+*/%<>=(),\[\]{}.:]))''')


def lex(src, file="<fcl>"):
    """Return list of (kind, value, line). kinds: NUM STR ID KW OP NL EOF."""
    out = []
    for ln, raw in enumerate(src.split("\n"), 1):
        line = raw.rstrip("\r")
        s = line.strip()
        if not s or s.startswith(("//", "#")) or s.upper() == "REM" or s.upper().startswith("REM "):
            continue
        pos = 0
        while pos < len(line):
            if not line[pos:].strip() or line[pos:].lstrip().startswith("//"):
                break
            m = TOKEN.match(line, pos)
            if not m:
                raise FCLError("unexpected character %r" % line[pos:].strip()[0], ln, file)
            pos = m.end()
            if m.group("num"):
                t = m.group("num"); out.append(("NUM", float(t) if "." in t else int(t), ln))
            elif m.group("str"):
                out.append(("STR", bytes(m.group("str")[1:-1], "utf-8").decode("unicode_escape").encode("latin-1").decode("utf-8", "replace"), ln))
            elif m.group("id"):
                u = m.group("id").upper()
                out.append(("KW" if u in KEYWORDS else "ID", u, ln))
            else:
                out.append(("OP", m.group("op"), ln))
        out.append(("NL", "\n", ln))
    out.append(("EOF", "", len(src.split("\n"))))
    return out


# ---------------------------------------------------------------- parser (AST = tuples (kind, line, ...))
class Parser:
    def __init__(self, toks, file):
        self.t, self.i, self.file = toks, 0, file

    def err(self, msg, tok=None):
        raise FCLError(msg, (tok or self.t[self.i])[2], self.file)

    def peek(self):
        return self.t[self.i]

    def next(self):
        tk = self.t[self.i]; self.i += 1; return tk

    def at(self, kind, val=None):
        k, v, _ = self.t[self.i]
        return k == kind and (val is None or v == val)

    def accept(self, kind, val=None):
        if self.at(kind, val):
            return self.next()

    def expect(self, kind, val=None):
        if not self.at(kind, val):
            self.err("expected %s but found %r" % (val or kind, self.peek()[1]))
        return self.next()

    def eol(self):
        if not self.at("EOF"):
            self.expect("NL")

    def block(self, ends):
        body = []
        while not (self.peek()[0] == "KW" and self.peek()[1] in ends):
            if self.at("EOF"):
                self.err("missing %s" % "/".join(sorted(ends)))
            body.append(self.stmt())
        return body

    def program(self):
        body = []
        while not self.at("EOF"):
            body.append(self.stmt())
        return body

    def stmt(self):
        k, v, ln = self.peek()
        if k == "KW":
            self.next()
            if v == "SYSTEM":
                n = self.expect("STR")[1]; self.eol(); return ("sysname", ln, n)
            if v in ("LET", "CONST"):
                name = self.expect("ID")[1]; ty = None
                if self.accept("OP", ":"):
                    ty = self.expect("ID")[1]
                    if ty not in TYPES:
                        self.err("unknown type " + ty)
                self.expect("OP", "="); e = self.expr(); self.eol()
                return ("let", ln, name, e, v == "CONST", ty)
            if v == "PRINT":
                a = [self.expr()]
                while self.accept("OP", ","):
                    a.append(self.expr())
                self.eol(); return ("print", ln, a)
            if v == "IF":
                return self.if_rest(ln)
            if v == "WHILE":
                c = self.expr(); self.accept("KW", "DO"); self.eol()
                b = self.block({"ENDWHILE"}); self.next(); self.eol(); return ("while", ln, c, b)
            if v == "FOR":
                n = self.expect("ID")[1]; self.expect("OP", "="); a = self.expr(); self.expect("KW", "TO"); b = self.expr()
                st = self.expr() if self.accept("KW", "STEP") else ("num", ln, 1)
                self.eol(); body = self.block({"ENDFOR"}); self.next(); self.eol()
                return ("for", ln, n, a, b, st, body)
            if v == "FUNC":
                n = self.expect("ID")[1]; ps = []
                self.expect("OP", "(")
                while not self.at("OP", ")"):
                    ps.append(self.expect("ID")[1])
                    if not self.accept("OP", ","):
                        break
                self.expect("OP", ")"); self.eol()
                body = self.block({"ENDFUNC"}); self.next(); self.eol()
                return ("func", ln, n, ps, body)
            if v == "RETURN":
                e = None if self.at("NL") else self.expr(); self.eol(); return ("return", ln, e)
            if v == "TRY":
                self.eol(); b = self.block({"CATCH"}); self.next()
                n = self.expect("ID")[1]; self.eol()
                h = self.block({"ENDTRY"}); self.next(); self.eol(); return ("try", ln, b, n, h)
            if v == "THROW":
                e = self.expr(); self.eol(); return ("throw", ln, e)
            if v == "IMPORT":
                n = self.expect("STR")[1]; self.eol(); return ("import", ln, n)
            if v in ("BREAK", "CONTINUE"):
                self.eol(); return (v.lower(), ln)
            self.err("unexpected keyword " + v)
        e = self.expr()
        if self.accept("OP", "="):
            if e[0] not in ("var", "index", "attr"):
                self.err("cannot assign to this expression")
            r = self.expr(); self.eol(); return ("assign", ln, e, r)
        if e[0] == "name" and not self.at("NL") and not self.at("EOF"):   # command style: WINDOW.CREATE "x", 1
            a = [self.expr()]
            while self.accept("OP", ","):
                a.append(self.expr())
            e = ("call", ln, e[2], a)
        self.eol()
        return ("expr", ln, e)

    def if_rest(self, ln):
        c = self.expr(); self.expect("KW", "THEN"); self.eol()
        b = self.block({"ELSEIF", "ELSE", "ENDIF"}); other = []
        k = self.next()[1]
        if k == "ELSEIF":
            other = [self.if_rest(self.peek()[2])]; return ("if", ln, c, b, other)
        if k == "ELSE":
            self.eol(); other = self.block({"ENDIF"}); self.next()
        self.eol()
        return ("if", ln, c, b, other)

    LEVELS = [("KW", {"OR"}), ("KW", {"AND"}), None,
              ("OP", {"==", "!=", "<>", "<", ">", "<=", ">="}), ("OP", {"+", "-"}), ("OP", {"*", "/", "%"})]

    def expr(self, lvl=0):
        if lvl == 2:
            if self.accept("KW", "NOT"):
                return ("un", self.t[self.i - 1][2], "NOT", self.expr(2))
            return self.expr(3)
        if lvl >= len(self.LEVELS):
            return self.unary()
        kind, ops = self.LEVELS[lvl]
        l = self.expr(lvl + 1)
        while self.peek()[0] == kind and self.peek()[1] in ops:
            op = self.next()
            r = self.expr(lvl + 1)
            l = ("bin", op[2], "!=" if op[1] == "<>" else op[1], l, r)
        return l

    def unary(self):
        if self.at("OP", "-"):
            ln = self.next()[2]; return ("un", ln, "-", self.unary())
        return self.postfix()

    def postfix(self):
        e = self.primary()
        while True:
            ln = self.peek()[2]
            if self.at("OP", "("):
                if e[0] not in ("var", "name"):
                    self.err("only named functions can be called")
                self.next(); a = []
                while not self.at("OP", ")"):
                    a.append(self.expr())
                    if not self.accept("OP", ","):
                        break
                self.expect("OP", ")"); e = ("call", ln, e[2], a)
            elif self.at("OP", "["):
                self.next(); i = self.expr(); self.expect("OP", "]"); e = ("index", ln, e, i)
            elif self.at("OP", ".") and e[0] != "name":
                self.next(); e = ("attr", ln, e, self.expect("ID")[1])
            else:
                return e

    def primary(self):
        k, v, ln = self.next()
        if k == "NUM":
            return ("num", ln, v)
        if k == "STR":
            return ("str", ln, v)
        if k == "KW" and v in ("TRUE", "FALSE", "NULL"):
            return ("lit", ln, {"TRUE": True, "FALSE": False, "NULL": None}[v])
        if k == "KW" and v == "SYSTEM" or k == "ID":
            if k == "KW" or v in NAMESPACES:
                n = v
                if self.at("OP", "."):
                    while self.accept("OP", "."):
                        n += "." + self.expect("ID")[1]
                    return ("name", ln, n)
            return ("var", ln, v)
        if k == "OP" and v == "(":
            e = self.expr(); self.expect("OP", ")"); return e
        if k == "OP" and v == "[":
            a = []
            while not self.at("OP", "]"):
                a.append(self.expr())
                if not self.accept("OP", ","):
                    break
            self.expect("OP", "]"); return ("array", ln, a)
        if k == "OP" and v == "{":
            ks, vs = [], []
            while not self.at("OP", "}"):
                ks.append(self.next()[1]); self.expect("OP", ":"); vs.append(self.expr())
                if not self.accept("OP", ","):
                    break
            self.expect("OP", "}"); return ("struct", ln, ks, vs)
        self.err("unexpected %r" % (v if v != "\n" else "end of line"), (k, v, ln))


# ---------------------------------------------------------------- semantic analysis
def _fmt(v):
    if v is None: return "NULL"
    if v is True: return "TRUE"
    if v is False: return "FALSE"
    if isinstance(v, float) and v == int(v) and abs(v) < 1e15: return str(int(v))
    if isinstance(v, list): return "[" + ", ".join(_q(x) for x in v) + "]"
    if isinstance(v, dict): return "{" + ", ".join("%s: %s" % (k, _q(x)) for k, x in v.items()) + "}"
    return str(v)


def _q(v):
    return '"%s"' % v if isinstance(v, str) else _fmt(v)


def typeof(v):
    if v is None: return "NULL"
    if isinstance(v, bool): return "BOOL"
    if isinstance(v, (int, float)): return "NUMBER"
    if isinstance(v, str): return "STRING"
    if isinstance(v, list): return "ARRAY"
    return "STRUCT"


def _need_num(x):
    if isinstance(x, bool) or not isinstance(x, (int, float)):
        raise FCLError("expected NUMBER, got " + typeof(x))
    return x


def _fpath(p):
    import freecas as F
    r = F.resolve(str(p))
    if not r:
        raise FCLError("bad path: %s" % p)
    return r


def _fread(p):
    try: return open(_fpath(p), errors="replace").read()
    except OSError as e: raise FCLError("FILE.READ: %s" % e.strerror)


def _fwrite(p, t, m="w"):
    try:
        with open(_fpath(p), m) as f: f.write(str(t))
    except OSError as e: raise FCLError("FILE.WRITE: %s" % e.strerror)
    return True


def _flist(p="."):
    try: return sorted(os.listdir(_fpath(p)))
    except OSError as e: raise FCLError("FILE.LIST: %s" % e.strerror)


def _fdel(p):
    try: os.remove(_fpath(p)); return True
    except OSError as e: raise FCLError("FILE.DELETE: %s" % e.strerror)


START = time.time()
HOST = {}     # set by a desktop: "WINDOW.CREATE" -> callable. Absent => clear error, never a fake success.

BUILTINS = {
    "SYSTEM.VERSION": lambda: FCL_VERSION, "SYSTEM.USER": lambda: os.environ.get("FCUSER", "ADMINISTRATOR"),
    "SYSTEM.UPTIME": lambda: int(time.time() - START), "SYSTEM.NAME": lambda: "FreeCAS",
    "MATH.ABS": lambda x: abs(_need_num(x)), "MATH.SQRT": lambda x: math.sqrt(_need_num(x)),
    "MATH.FLOOR": lambda x: math.floor(_need_num(x)), "MATH.CEIL": lambda x: math.ceil(_need_num(x)),
    "MATH.ROUND": lambda x, n=0: round(_need_num(x), int(n)), "MATH.POW": lambda a, b: _need_num(a) ** _need_num(b),
    "MATH.MIN": lambda *a: min(a), "MATH.MAX": lambda *a: max(a), "MATH.PI": lambda: math.pi,
    "MATH.SIN": lambda x: math.sin(x), "MATH.COS": lambda x: math.cos(x), "MATH.RANDOM": lambda: __import__("random").random(),
    "STR.LEN": lambda s: len(str(s)), "STR.UPPER": lambda s: str(s).upper(), "STR.LOWER": lambda s: str(s).lower(),
    "STR.TRIM": lambda s: str(s).strip(), "STR.SPLIT": lambda s, d=" ": str(s).split(str(d)),
    "STR.JOIN": lambda a, d="": str(d).join(_fmt(x) for x in a), "STR.REPLACE": lambda s, a, b: str(s).replace(str(a), str(b)),
    "STR.FIND": lambda s, t: str(s).find(str(t)), "STR.SUBSTR": lambda s, i, n=None: str(s)[int(i):(None if n is None else int(i) + int(n))],
    "ARRAY.LEN": len, "ARRAY.PUSH": lambda a, x: (a.append(x), a)[1], "ARRAY.POP": lambda a: a.pop(),
    "ARRAY.SORT": lambda a: sorted(a), "ARRAY.REVERSE": lambda a: a[::-1], "ARRAY.CONTAINS": lambda a, x: x in a,
    "FILE.READ": _fread, "FILE.WRITE": lambda p, t: _fwrite(p, t), "FILE.APPEND": lambda p, t: _fwrite(p, t, "a"),
    "FILE.EXISTS": lambda p: os.path.exists(_fpath(p)), "FILE.LIST": _flist, "FILE.DELETE": _fdel,
    "TYPEOF": typeof, "LEN": lambda x: len(x), "STR": _fmt, "INPUT": lambda p="": input(str(p)),
    "NUM": lambda x: float(x) if "." in str(x) else int(x), "RANGE": lambda a, b=None: list(range(int(a)) if b is None else range(int(a), int(b))),
    "KEYS": lambda d: list(d.keys()),
}
HOST_NAMES = {"WINDOW.CREATE", "WINDOW.SETSIZE", "WINDOW.SHOW", "WINDOW.CLOSE", "WINDOW.LABEL", "WINDOW.BUTTON",
              "DESKTOP.NOTIFY", "NET.GET"}


def check(ast, file="<fcl>", extra_funcs=()):
    """Semantic pass: undefined names/functions, CONST reassignment, RETURN outside FUNC, duplicate FUNC, literal type mismatch."""
    declared, consts, funcs = set(), set(), set(extra_funcs)

    def collect(body):
        for n in body:
            k = n[0]
            if k == "let": declared.add(n[2]); n[4] and consts.add(n[2])
            elif k == "for": declared.add(n[2]); collect(n[6])
            elif k == "func":
                if n[2] in funcs: raise FCLError("duplicate function " + n[2], n[1], file)
                funcs.add(n[2]); declared.update(n[3]); collect(n[4])
            elif k == "while": collect(n[3])
            elif k == "if": collect(n[3]); collect(n[4])
            elif k == "try": declared.add(n[3]); collect(n[2]); collect(n[4])
    collect(ast)

    def ex(e, ln):
        k = e[0]
        if k == "var":
            if e[2] not in declared: raise FCLError("undefined variable " + e[2], e[1], file)
        elif k == "name":
            if e[2] not in BUILTINS and e[2] not in HOST_NAMES: raise FCLError("unknown function " + e[2], e[1], file)
        elif k == "call":
            if e[2] not in funcs and e[2] not in BUILTINS and e[2] not in HOST_NAMES:
                raise FCLError("unknown function " + e[2], e[1], file)
            for a in e[3]: ex(a, ln)
        elif k in ("bin",): ex(e[3], ln); ex(e[4], ln)
        elif k == "un": ex(e[3], ln)
        elif k == "index": ex(e[2], ln); ex(e[3], ln)
        elif k == "attr": ex(e[2], ln)
        elif k == "array":
            for a in e[2]: ex(a, ln)
        elif k == "struct":
            for a in e[3]: ex(a, ln)

    def walk(body, infunc):
        for n in body:
            k = n[0]
            if k == "let":
                ex(n[3], n[1])
                if n[5] and n[5] != "ANY" and n[3][0] in ("num", "str", "lit"):
                    t = {"num": "NUMBER", "str": "STRING"}.get(n[3][0]) or ("BOOL" if isinstance(n[3][2], bool) else "NULL")
                    if t != n[5]: raise FCLError("type mismatch: %s declared %s, got %s" % (n[2], n[5], t), n[1], file)
            elif k == "print":
                for a in n[2]: ex(a, n[1])
            elif k == "if": ex(n[2], n[1]); walk(n[3], infunc); walk(n[4], infunc)
            elif k == "while": ex(n[2], n[1]); walk(n[3], infunc)
            elif k == "for": ex(n[3], n[1]); ex(n[4], n[1]); ex(n[5], n[1]); walk(n[6], infunc)
            elif k == "func": walk(n[4], True)
            elif k == "return":
                if not infunc: raise FCLError("RETURN outside FUNC", n[1], file)
                n[2] and ex(n[2], n[1])
            elif k == "try": walk(n[2], infunc); walk(n[4], infunc)
            elif k == "throw": ex(n[2], n[1])
            elif k == "assign":
                if n[2][0] == "var" and n[2][2] in consts: raise FCLError("cannot assign to CONST " + n[2][2], n[1], file)
                ex(n[2], n[1]); ex(n[3], n[1])
            elif k == "expr": ex(n[2], n[1])
    walk(ast, False)


# ---------------------------------------------------------------- bytecode compiler: code = [[op, arg, line], ...]
class Compiler:
    def __init__(self):
        self.c, self.loops, self.n = [], [], 0

    def emit(self, op, arg=None, ln=0):
        self.c.append([op, arg, ln]); return len(self.c) - 1

    def body(self, b):
        for s in b: self.stmt(s)

    def stmt(self, n):
        k, ln = n[0], n[1]
        e = self.emit
        if k == "sysname": e("NOP", n[2], ln)
        elif k == "let":
            self.ex(n[3]);
            if n[5]: e("CHECK", n[5], ln)
            e("DEF", n[2], ln)
        elif k == "print": [self.ex(a) for a in n[2]]; e("PRINT", len(n[2]), ln)
        elif k == "if":
            self.ex(n[2]); j = e("JZ", 0, ln); self.body(n[3])
            if n[4]:
                j2 = e("JMP", 0, ln); self.c[j][1] = len(self.c); self.body(n[4]); self.c[j2][1] = len(self.c)
            else: self.c[j][1] = len(self.c)
        elif k == "while":
            top = len(self.c); self.ex(n[2]); j = e("JZ", 0, ln)
            self.loops.append(([], top)); self.body(n[3]); e("JMP", top, ln)
            brk, _ = self.loops.pop(); end = len(self.c); self.c[j][1] = end
            for b in brk: self.c[b][1] = end
        elif k == "for":
            self.n += 1; v, en, sp = n[2], "$E%d" % self.n, "$S%d" % self.n
            self.ex(n[3]); e("DEF", v, ln); self.ex(n[4]); e("DEF", en, ln); self.ex(n[5]); e("DEF", sp, ln)
            top = len(self.c); e("LOAD", v, ln); e("LOAD", en, ln); e("LOAD", sp, ln); e("FORCHK", None, ln)
            j = e("JZ", 0, ln); self.loops.append(([], None)); cont = []
            self.loops[-1] = (self.loops[-1][0], ("fix", cont)); self.body(n[6])
            nxt = len(self.c); e("LOAD", v, ln); e("LOAD", sp, ln); e("BIN", "+", ln); e("SET", v, ln); e("JMP", top, ln)
            brk, _ = self.loops.pop(); end = len(self.c); self.c[j][1] = end
            for b in brk: self.c[b][1] = end
            for c in cont: self.c[c][1] = nxt
        elif k == "break": self.loops[-1][0].append(e("JMP", 0, ln))
        elif k == "continue":
            t = self.loops[-1][1]
            if isinstance(t, tuple): t[1].append(e("JMP", 0, ln))
            else: e("JMP", t, ln)
        elif k == "func":
            s = Compiler(); s.body(n[4]); s.emit("PUSH", None, ln); s.emit("RET", None, ln)
            e("FUNC", [n[2], n[3], s.c], ln)
        elif k == "return":
            self.ex(n[2]) if n[2] else e("PUSH", None, ln); e("RET", None, ln)
        elif k == "try":
            t = e("TRY", 0, ln); self.body(n[2]); e("ENDTRY", None, ln); j = e("JMP", 0, ln)
            self.c[t][1] = len(self.c); e("DEF", n[3], ln); self.body(n[4]); self.c[j][1] = len(self.c)
        elif k == "throw": self.ex(n[2]); e("THROW", None, ln)
        elif k == "import": e("IMPORT", n[2], ln)
        elif k == "assign":
            t = n[2]
            if t[0] == "var": self.ex(n[3]); e("SET", t[2], ln)
            elif t[0] == "index": self.ex(t[2]); self.ex(t[3]); self.ex(n[3]); e("SETIDX", None, ln)
            else: self.ex(t[2]); e("PUSH", t[3], ln); self.ex(n[3]); e("SETIDX", None, ln)
        elif k == "expr": self.ex(n[2]); e("POP", None, ln)
        else: raise FCLError("cannot compile " + k, ln)

    def ex(self, n):
        k, ln = n[0], n[1]
        e = self.emit
        if k in ("num", "str", "lit"): e("PUSH", n[2], ln)
        elif k == "var": e("LOAD", n[2], ln)
        elif k == "name": e("CALL", [n[2], 0], ln)
        elif k == "call": [self.ex(a) for a in n[3]]; e("CALL", [n[2], len(n[3])], ln)
        elif k == "un": self.ex(n[3]); e("UN", n[2], ln)
        elif k == "bin":
            if n[2] in ("AND", "OR"):
                self.ex(n[3]); e("DUP", None, ln); j = e("JZ" if n[2] == "AND" else "JNZ", 0, ln)
                e("POP", None, ln); self.ex(n[4]); self.c[j][1] = len(self.c)
                # JZ/JNZ here keep the value (see VM: *K variants)
                self.c[j][0] = "JZK" if n[2] == "AND" else "JNZK"
            else: self.ex(n[3]); self.ex(n[4]); e("BIN", n[2], ln)
        elif k == "index": self.ex(n[2]); self.ex(n[3]); e("IDX", None, ln)
        elif k == "attr": self.ex(n[2]); e("PUSH", n[3], ln); e("IDX", None, ln)
        elif k == "array": [self.ex(a) for a in n[2]]; e("MKARR", len(n[2]), ln)
        elif k == "struct": [(e("PUSH", kk, ln), self.ex(v)) for kk, v in zip(n[2], n[3])]; e("MKST", len(n[2]), ln)
        else: raise FCLError("cannot compile " + k, ln)


def compile_ast(ast):
    c = Compiler(); c.body(ast); c.emit("HALT"); return c.c


def compile_source(src, file="<fcl>", extra_funcs=()):
    ast = Parser(lex(src, file), file).program()
    check(ast, file, extra_funcs)
    return compile_ast(ast)


def save_fcb(code, path, name=""):
    json.dump({"magic": "FCB1", "fcl": FCL_VERSION, "name": name, "code": code}, open(path, "w"))


def load_fcb(path):
    d = json.load(open(path))
    if d.get("magic") != "FCB1": raise FCLError("not an FCB file", 0, path)
    return d["code"]


# ---------------------------------------------------------------- virtual machine
def _truth(v):
    return bool(v) and v != 0 or v is True


def _binop(op, a, b):
    if op == "+":
        if isinstance(a, str) or isinstance(b, str): return _fmt(a) + _fmt(b)
        if isinstance(a, list) and isinstance(b, list): return a + b
        return _need_num(a) + _need_num(b)
    if op in ("==", "!="):
        return (a == b) == (op == "==")
    if op in ("<", ">", "<=", ">="):
        try: return {"<": a < b, ">": a > b, "<=": a <= b, ">=": a >= b}[op]
        except TypeError: raise FCLError("cannot compare %s with %s" % (typeof(a), typeof(b)))
    _need_num(a); _need_num(b)
    if op == "-": return a - b
    if op == "*": return a * b
    if b == 0: raise FCLError("division by zero")
    if op == "/": r = a / b; return int(r) if r == int(r) else r
    return a % b


class VM:
    def __init__(self, file="<fcl>", out=None, trace=None, libdirs=()):
        self.g, self.funcs, self.file, self.depth, self.libdirs = {}, {}, file, 0, list(libdirs)
        self.out = out or (lambda s: print(s))
        self.trace, self.line, self.imported = trace, 0, set()

    def run(self, code):
        self.exec(code, None)

    def call(self, name, args):
        if name in self.funcs:
            ps, code = self.funcs[name]
            if len(args) != len(ps): raise FCLError("%s expects %d argument(s), got %d" % (name, len(ps), len(args)))
            self.depth += 1
            if self.depth > 150: self.depth = 0; raise FCLError("stack overflow (recursion too deep)")
            try: return self.exec(code, dict(zip(ps, args)))
            finally: self.depth = max(0, self.depth - 1)
        if name in HOST_NAMES:
            if name not in HOST: raise FCLError("%s needs the desktop (run from a FreeCAS window session)" % name)
            return HOST[name](*args)
        f = BUILTINS.get(name)
        if not f: raise FCLError("unknown function " + name)
        try: return f(*args)
        except FCLError: raise
        except TypeError as e: raise FCLError("%s: bad arguments (%s)" % (name, e))
        except (ValueError, IndexError, KeyError, EOFError) as e: raise FCLError("%s: %s" % (name, e))

    def lookup(self, loc, n):
        if loc is not None and n in loc: return loc[n]
        if n in self.g: return self.g[n]
        raise FCLError("undefined variable " + n)

    def exec(self, code, loc):
        st, pc, hs = [], 0, []
        while pc < len(code):
            op, arg, ln = code[pc]; pc += 1
            try:
                if ln and ln != self.line:
                    self.line = ln
                    if self.trace: self.trace(ln, self, loc)
                if op == "PUSH": st.append(arg)
                elif op == "NOP": pass
                elif op == "POP": st.pop()
                elif op == "DUP": st.append(st[-1])
                elif op == "LOAD": st.append(self.lookup(loc, arg))
                elif op == "DEF": (self.g if loc is None else loc)[arg] = st.pop()
                elif op == "SET":
                    v = st.pop()
                    if loc is not None and arg in loc: loc[arg] = v
                    elif arg in self.g: self.g[arg] = v
                    else: raise FCLError("undefined variable " + arg)
                elif op == "BIN": b = st.pop(); st.append(_binop(arg, st.pop(), b))
                elif op == "UN":
                    v = st.pop(); st.append(not _truth(v) if arg == "NOT" else -_need_num(v))
                elif op == "JMP": pc = arg
                elif op == "JZ":
                    if not _truth(st.pop()): pc = arg
                elif op == "JZK":
                    if not _truth(st.pop()): pc = arg
                elif op == "JNZK":
                    if _truth(st.pop()): pc = arg
                elif op == "PRINT":
                    vs = st[len(st) - arg:]; del st[len(st) - arg:]; self.out(" ".join(_fmt(v) for v in vs))
                elif op == "FORCHK":
                    s, e, v = st.pop(), st.pop(), st.pop()
                    st.append(v <= e if s > 0 else v >= e)
                elif op == "CALL":
                    n = arg[1]; a = st[len(st) - n:] if n else []; del st[len(st) - n:]
                    st.append(self.call(arg[0], a))
                elif op == "FUNC": self.funcs[arg[0]] = (arg[1], arg[2])
                elif op == "RET": return st.pop()
                elif op == "MKARR": a = st[len(st) - arg:] if arg else []; del st[len(st) - arg:]; st.append(list(a))
                elif op == "MKST":
                    a = st[len(st) - 2 * arg:] if arg else []; del st[len(st) - 2 * arg:]
                    st.append({str(a[i]): a[i + 1] for i in range(0, len(a), 2)})
                elif op == "IDX":
                    i, o = st.pop(), st.pop()
                    if isinstance(o, dict): st.append(o[str(i)] if str(i) in o else o[str(i).upper()])
                    elif isinstance(o, (list, str)):
                        if not isinstance(i, int) or isinstance(i, bool): raise FCLError("index must be an integer")
                        st.append(o[i])
                    else: raise FCLError("cannot index " + typeof(o))
                elif op == "SETIDX":
                    v, i, o = st.pop(), st.pop(), st.pop()
                    if isinstance(o, dict): o[str(i)] = v
                    elif isinstance(o, list): o[i] = v
                    else: raise FCLError("cannot assign into " + typeof(o))
                elif op == "CHECK":
                    if arg != "ANY" and typeof(st[-1]) != arg: raise FCLError("type error: expected %s, got %s" % (arg, typeof(st[-1])))
                elif op == "TRY": hs.append((arg, len(st)))
                elif op == "ENDTRY": hs.pop()
                elif op == "THROW": raise FCLError(_fmt(st.pop()))
                elif op == "IMPORT": self.do_import(arg)
                elif op == "HALT": return None
                else: raise FCLError("bad opcode " + op)
            except Exception as ex:
                if not isinstance(ex, FCLError):
                    ex = FCLError("%s: %s" % (type(ex).__name__, ex)) if not isinstance(ex, RecursionError) else FCLError("stack overflow")
                if ex.line == 0: ex.line, ex.file = ln, self.file
                if not hs: raise ex
                addr, depth = hs.pop(); del st[depth:]; st.append(ex.msg); pc = addr
        return None

    def do_import(self, name):
        if name.upper() in self.imported: return
        self.imported.add(name.upper())
        for d in self.libdirs + ["."]:
            for ext in (".FCM", ".FCL", ".fcm", ".fcl"):
                p = os.path.join(d, name + ext)
                if os.path.isfile(p):
                    old = self.file; self.file = p
                    try: self.run(compile_source(open(p).read(), p, set(self.funcs)))
                    finally: self.file = old
                    return
        raise FCLError("module not found: " + name)


def run_source(src, file="<fcl>", out=None, trace=None, libdirs=()):
    vm = VM(file, out, trace, libdirs)
    vm.run(compile_source(src, file)); return vm
