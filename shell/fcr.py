"""FCR - the FreeCAS registry. A JSON tree stored at C:\\FREECAS\\CONFIG\\REGISTRY.FCR, shared by DOS and the GUI."""
import os, json
import freecas as F

DEFAULTS = {"System": {"Name": "FreeCAS", "Version": "1.0", "Owner": "Canyon Lake Labs"},
            "Desktop": {"Theme": "Win98 Classic", "Wallpaper": "teal"},
            "Packages": {}, "Services": {}, "Users": {}, "Network": {"Hostname": "FREECAS", "Hosts": {"localhost": "127.0.0.1"}}}


def _file():
    p = F.resolve("C:\\FREECAS\\CONFIG")
    os.makedirs(p, exist_ok=True)
    return os.path.join(p, "REGISTRY.FCR")


def load():
    try:
        d = json.load(open(_file()))
    except (OSError, ValueError):
        d = {}
    for k, v in DEFAULTS.items():
        d.setdefault(k, json.loads(json.dumps(v)))
    return d


def save(d):
    tmp = _file() + ".tmp"
    json.dump(d, open(tmp, "w"), indent=1)
    os.replace(tmp, _file())


def get(path, default=None):
    n = load()
    for p in path.strip("\\").split("\\"):
        if not isinstance(n, dict) or p not in n: return default
        n = n[p]
    return n


def set(path, value):
    d = load(); n = d
    parts = path.strip("\\").split("\\")
    for p in parts[:-1]:
        n = n.setdefault(p, {})
    n[parts[-1]] = value; save(d)


def delete(path):
    d = load(); n = d
    parts = path.strip("\\").split("\\")
    for p in parts[:-1]:
        n = n.get(p, {})
    ok = n.pop(parts[-1], None) is not None; save(d); return ok
