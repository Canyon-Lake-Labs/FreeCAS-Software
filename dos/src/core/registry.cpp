// Drives + registry. Mirrors freecas.py resolve() and fcr.py.
#include <climits>
#include <cstdlib>
#include <dirent.h>
#include <filesystem>
#include <sys/stat.h>
#include <unistd.h>

#include "core.hpp"

namespace fs = std::filesystem;

namespace dos {

static std::string realpath_s(const std::string& p) {
    char buf[PATH_MAX];
    if (::realpath(p.c_str(), buf)) return buf;
    // Non-existent leaf: resolve the parent and append the leaf.
    fs::path pp(p);
    if (pp.has_parent_path() && pp.parent_path() != pp) {
        std::string parent = realpath_s(pp.parent_path().string());
        return (fs::path(parent) / pp.filename()).string();
    }
    return p;
}

Drives& Drives::get() { static Drives d; return d; }

void Drives::init() {
    const char* c = std::getenv("FREECAS_ROOT");
    std::string home = std::getenv("HOME") ? std::getenv("HOME") : "/tmp";
    std::string root = realpath_s(c ? c : home + "/freecas/drive");
    std::string parent = fs::path(root).parent_path().string();
    const char* d = std::getenv("FREECAS_ROOT_D");
    const char* e = std::getenv("FREECAS_ROOT_E");
    roots['C'] = root;
    roots['D'] = realpath_s(d ? d : parent + "/drive_d");
    roots['E'] = realpath_s(e ? e : parent + "/drive_e");
}

bool Drives::inside(const std::string& real) const {
    for (auto& [l, r] : roots)
        if (real == r || real.compare(0, r.size() + 1, r + "/") == 0) return true;
    return false;
}

std::optional<std::string> Drives::resolve(const std::string& dos_in) const {
    std::string p = dos_in;
    for (auto& ch : p) if (ch == '\\') ch = '/';
    std::string root = roots.at('C');
    if (p.size() >= 2 && p[1] == ':') {
        auto it = roots.find(char(std::toupper((unsigned char)p[0])));
        if (it == roots.end()) return std::nullopt;
        root = it->second;
        p = p.substr(2);
    }
    if (!fs::is_directory(root)) return std::nullopt;
    std::string cur = root;  // DOS Modern Edition has no per-process cwd: relative = drive root
    for (auto& seg : split(p, '/')) {
        if (seg.empty() || seg == ".") continue;
        if (seg == "..") { if (cur != root) cur = fs::path(cur).parent_path().string(); continue; }
        std::string use = seg;
        if (DIR* dh = opendir(cur.c_str())) {
            while (dirent* de = readdir(dh)) {
                if (lower(de->d_name) == lower(seg)) { use = de->d_name; break; }
            }
            closedir(dh);
        }
        cur += "/" + use;
    }
    cur = realpath_s(cur);
    if (!inside(cur)) return std::nullopt;
    return cur;
}

std::string Drives::to_dos(const std::string& real) const {
    for (auto& [l, r] : roots) {
        if (real == r) return std::string(1, l) + ":\\";
        if (real.compare(0, r.size() + 1, r + "/") == 0) {
            std::string rest = real.substr(r.size() + 1);
            for (auto& ch : rest) if (ch == '/') ch = '\\';
            return std::string(1, l) + ":\\" + rest;
        }
    }
    return real;
}

// ---- Registry -----------------------------------------------------------------------------

static Json defaults() {
    Json d = Json::object();
    d["System"]["Name"] = "FreeCAS";
    d["System"]["Version"] = "1.0";
    d["System"]["Owner"] = "Canyon Lake Labs";
    d["Desktop"]["Theme"] = "Win98 Classic";
    d["Desktop"]["Wallpaper"] = "teal";
    d["Packages"] = Json::object();
    d["Services"] = Json::object();
    d["Users"] = Json::object();
    d["Network"]["Hostname"] = "FREECAS";
    d["Network"]["Hosts"]["localhost"] = "127.0.0.1";
    return d;
}

static void merge_defaults(Json& dst, const Json& def) {
    for (auto& [k, v] : def.obj()) {
        if (!dst.has(k)) dst[k] = v;
        else if (v.is_object() && dst[k].is_object()) merge_defaults(dst[k], v);
    }
}

Registry& Registry::get() { static Registry r; return r; }

std::string Registry::file() const {
    auto d = Drives::get().resolve("C:\\FREECAS\\CONFIG");
    return (d ? *d : Drives::get().roots.at('C') + "/FREECAS/CONFIG") + "/REGISTRY.FCR";
}

void Registry::load() {
    std::string text;
    data_ = Json::object();
    if (read_file(file(), text)) {
        try { data_ = Json::parse(text); } catch (std::exception& e) {
            log_error("FCREGISTRY", std::string("registry unreadable, using defaults: ") + e.what());
            data_ = Json::object();
        }
    }
    if (!data_.is_object()) data_ = Json::object();
    merge_defaults(data_, defaults());
}

bool Registry::save() {
    fs::create_directories(fs::path(file()).parent_path());
    return write_file_atomic(file(), data_.dump(1));
}

Json Registry::value(const std::string& path, const Json& def) const {
    const Json* cur = &data_;
    for (auto& seg : split(path, '\\')) {
        if (seg.empty()) continue;
        if (!cur->is_object() || !cur->has(seg)) return def;
        cur = &(*cur)[seg];
    }
    return *cur;
}

void Registry::set(const std::string& path, const Json& v, bool persist) {
    auto segs = split(path, '\\');
    Json* cur = &data_;
    for (size_t i = 0; i + 1 < segs.size(); i++) {
        if (segs[i].empty()) continue;
        Json& nx = (*cur)[segs[i]];
        if (!nx.is_object()) nx = Json::object();
        cur = &nx;
    }
    Json& slot = (*cur)[segs.back()];
    hist_.push_back({path, slot, !slot.is_null()});
    if (hist_.size() > 50) hist_.erase(hist_.begin());
    slot = v;
    if (persist) save();
    notify(path);
}

bool Registry::erase(const std::string& path) {
    auto segs = split(path, '\\');
    Json* cur = &data_;
    for (size_t i = 0; i + 1 < segs.size(); i++) {
        if (!cur->has(segs[i])) return false;
        cur = &(*cur)[segs[i]];
    }
    auto& o = cur->obj();
    auto it = o.find(segs.back());
    if (it == o.end()) return false;
    hist_.push_back({path, it->second, true});
    o.erase(it);
    save();
    notify(path);
    return true;
}

bool Registry::undo() {
    if (hist_.empty()) return false;
    Change c = hist_.back();
    hist_.pop_back();
    if (c.existed) set(c.path, c.old);
    else erase(c.path);
    hist_.pop_back();  // the undo itself recorded a change
    return true;
}

std::string Registry::backup() {
    auto base = Drives::get().roots.at('C') + "/FREECAS/CONFIG/BACKUP";
    fs::create_directories(base);
    std::string name = "REGISTRY-" + now_str("%Y%m%d-%H%M%S") + ".FCR";
    write_file_atomic(base + "/" + name, data_.dump(1));
    return "C:\\FREECAS\\CONFIG\\BACKUP\\" + name;
}

int Registry::watch(const std::string& prefix, std::function<void(const std::string&)> fn) {
    watchers_.push_back({next_watch_, prefix, std::move(fn)});
    return next_watch_++;
}
void Registry::unwatch(int id) {
    for (size_t i = 0; i < watchers_.size(); i++)
        if (watchers_[i].id == id) { watchers_.erase(watchers_.begin() + long(i)); return; }
}
void Registry::notify(const std::string& path) {
    auto ws = watchers_;
    for (auto& w : ws)
        if (path.compare(0, w.prefix.size(), w.prefix) == 0) w.fn(path);
    EventBus::get().emit("registry.changed", Json(Json::Object{{"path", path}}));
}

}  // namespace dos
