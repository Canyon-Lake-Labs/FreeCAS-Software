// Event bus, logger, users, process table, service manager, core boot.
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <set>

#include "core.hpp"
#include "sys.hpp"

namespace fs = std::filesystem;

namespace dos {

// ---- EventBus -----------------------------------------------------------------------------
EventBus& EventBus::get() { static EventBus b; return b; }
int EventBus::on(const std::string& name, Handler h) { subs_.push_back({next_, name, std::move(h)}); return next_++; }
void EventBus::off(int id) {
    subs_.erase(std::remove_if(subs_.begin(), subs_.end(), [&](const Sub& s) { return s.id == id; }), subs_.end());
}
void EventBus::emit(const std::string& name, Json data) {
    Event e{now_s(), name, std::move(data)};
    log_.push_back(e);
    if (log_.size() > 500) log_.erase(log_.begin(), log_.begin() + 100);
    if (depth_ > 16) return;  // guard against handler feedback loops
    depth_++;
    auto subs = subs_;
    for (auto& s : subs) {
        if (s.name != name && s.name != "*") continue;
        try { s.h(e); } catch (std::exception& ex) {
            Logger::get().write(Level::Error, "EVENTS", "handler for " + name + " threw: " + ex.what());
        }
    }
    depth_--;
}

// ---- Logger -------------------------------------------------------------------------------
Logger& Logger::get() { static Logger l; return l; }
const char* Logger::name(Level l) {
    switch (l) { case Level::Debug: return "DEBUG"; case Level::Info: return "INFO"; case Level::Warn: return "WARN"; default: return "ERROR"; }
}
void Logger::write(Level lv, const std::string& source, const std::string& msg) {
    LogEntry e{now_str(), lv, source, msg};
    mem_.push_back(e);
    if (mem_.size() > 2000) mem_.erase(mem_.begin(), mem_.begin() + 500);
    auto& roots = Drives::get().roots;
    if (roots.count('C')) {
        std::string dir = roots['C'] + "/FREECAS/LOGS";
        std::error_code ec;
        fs::create_directories(dir, ec);
        // Same line format as core.py log(): "<time> <msg>", with level/source prefix in the message.
        std::ofstream f(dir + "/SYSTEM.LOG", std::ios::app);
        if (f) f << e.time << " [DOS] " << name(lv) << " " << source << ": " << msg << "\n";
    }
}
void log_info(const std::string& s, const std::string& m) { Logger::get().write(Level::Info, s, m); }
void log_warn(const std::string& s, const std::string& m) { Logger::get().write(Level::Warn, s, m); }
void log_error(const std::string& s, const std::string& m) { Logger::get().write(Level::Error, s, m); }

// ---- Users --------------------------------------------------------------------------------
Users& Users::get() { static Users u; return u; }
static const std::map<std::string, std::string> BUILTIN = {{"ADMINISTRATOR", "admin"}, {"USER", "standard"}};

std::vector<std::string> Users::list() const {
    std::set<std::string> s;
    for (auto& [k, v] : BUILTIN) s.insert(k);
    Json users = Registry::get().value("Users");  // value() deep-copies; keep it alive
    for (auto& [k, v] : users.obj()) if (v.is_object() && v.has("role")) s.insert(k);
    return {s.begin(), s.end()};
}
std::string Users::role(const std::string& u_) const {
    std::string u = upper(u_.empty() ? current : u_);
    Json r = Registry::get().value("Users\\" + u + "\\role");
    if (r.is_string()) return r.as_str();
    auto it = BUILTIN.find(u);
    return it == BUILTIN.end() ? "" : it->second;
}
bool Users::has_password(const std::string& u) const {
    return !Registry::get().str("Users\\" + upper(u) + "\\password").empty();
}
bool Users::check_password(const std::string& u, const std::string& pw) const {
    std::string h = Registry::get().str("Users\\" + upper(u) + "\\password");
    return h.empty() ? true : password_verify(pw, h);
}
bool Users::set_password(const std::string& u, const std::string& pw) {
    if (!exists(u)) return false;
    Registry::get().set("Users\\" + upper(u) + "\\password", pw.empty() ? Json("") : Json(password_hash(pw)));
    return true;
}
bool Users::add(const std::string& u_, const std::string& role, std::string* err) {
    std::string u = upper(trim(u_));
    if (!is_admin()) { if (err) *err = "Only administrators can add accounts"; return false; }
    if (u.empty() || u.size() > 20 || u.find_first_of("\\/:*?\"<>| ") != std::string::npos) { if (err) *err = "Invalid account name"; return false; }
    if (exists(u)) { if (err) *err = "Account already exists"; return false; }
    if (role != "admin" && role != "standard") { if (err) *err = "Role must be admin or standard"; return false; }
    Registry::get().set("Users\\" + u + "\\role", role);
    Registry::get().set("Users\\" + u + "\\created", now_str());
    if (auto c = Drives::get().resolve("C:\\USERS")) fs::create_directories(*c + "/" + u);
    log_info("USERS", "account created " + u + " (" + role + ")");
    return true;
}
bool Users::remove(const std::string& u_, std::string* err) {
    std::string u = upper(u_);
    if (!is_admin()) { if (err) *err = "Only administrators can remove accounts"; return false; }
    if (BUILTIN.count(u)) { if (err) *err = "Built-in accounts cannot be removed"; return false; }
    if (u == current) { if (err) *err = "Cannot remove the signed-in account"; return false; }
    if (!Registry::get().erase("Users\\" + u)) { if (err) *err = "No such account"; return false; }
    log_info("USERS", "account removed " + u);
    return true;
}
bool Users::login(const std::string& u_, const std::string& pw, std::string* err) {
    std::string u = upper(u_);
    if (!exists(u)) { if (err) *err = "Unknown account"; return false; }
    if (!check_password(u, pw)) { if (err) *err = "Incorrect password"; log_warn("USERS", "failed sign-in for " + u); return false; }
    current = u;
    log_info("USERS", "signed in " + u);
    EventBus::get().emit("user.login", Json(Json::Object{{"user", u}}));
    return true;
}
bool Users::can_write(const std::string& dos_path) const {
    return is_admin() || upper(dos_path).rfind("C:\\FREECAS", 0) != 0;
}
std::string Users::home_dos(const std::string& u) const { return "C:\\USERS\\" + upper(u.empty() ? current : u); }

// ---- Processes ----------------------------------------------------------------------------
Processes& Processes::get() { static Processes p; return p; }
int Processes::start(const std::string& name, const std::string& kind, const std::string& owner, std::function<void()> on_kill) {
    int pid = next_++;
    t_[pid] = Proc{pid, name, kind, owner.empty() ? Users::get().current : owner, now_s(), std::move(on_kill)};
    EventBus::get().emit("process.start", Json(Json::Object{{"pid", pid}, {"name", name}}));
    return pid;
}
bool Processes::end(int pid) {
    auto it = t_.find(pid);
    if (it == t_.end()) return false;
    std::string n = it->second.name;
    t_.erase(it);
    EventBus::get().emit("process.end", Json(Json::Object{{"pid", pid}, {"name", n}}));
    return true;
}
int Processes::kill(const std::string& key, std::string* err) {
    std::vector<int> hits;
    for (auto& [pid, p] : t_)
        if (std::to_string(pid) == key || upper(p.name) == upper(key)) hits.push_back(pid);
    if (hits.empty()) { if (err) *err = "No such task"; return 0; }
    int n = 0;
    for (int pid : hits) {
        auto it = t_.find(pid);
        if (it == t_.end()) continue;
        Proc p = it->second;
        if (p.kind == "system") { if (err) *err = "System tasks cannot be ended"; continue; }
        if (!Users::get().is_admin() && p.owner != Users::get().current) { if (err) *err = "Access denied"; continue; }
        if (p.on_kill) p.on_kill();  // usually closes the window, which calls end()
        end(pid);
        n++;
    }
    return n;
}
Proc* Processes::find(int pid) { auto it = t_.find(pid); return it == t_.end() ? nullptr : &it->second; }
std::vector<Proc> Processes::list() const {
    std::vector<Proc> v;
    for (auto& [k, p] : t_) v.push_back(p);
    return v;
}

// ---- Services -----------------------------------------------------------------------------
ServiceManager& ServiceManager::get() { static ServiceManager m; return m; }
const char* ServiceManager::state_name(SvcState s) {
    switch (s) {
        case SvcState::Stopped: return "Stopped"; case SvcState::Starting: return "Starting";
        case SvcState::Running: return "Running"; case SvcState::Stopping: return "Stopping";
        default: return "Failed";
    }
}
void ServiceManager::add(ServiceDef d) {
    std::string id = d.id;
    if (!s_.count(id)) seq_.push_back(id);
    s_[id].def = std::move(d);
}
const ServiceInfo* ServiceManager::info(const std::string& id) const {
    auto it = s_.find(upper(id));
    return it == s_.end() ? nullptr : &it->second;
}
std::vector<const ServiceInfo*> ServiceManager::all() const {
    std::vector<const ServiceInfo*> v;
    for (auto& id : seq_) v.push_back(&s_.at(id));
    return v;
}
std::vector<std::string> ServiceManager::order(std::string* err) const {
    std::vector<std::string> out;
    std::map<std::string, int> mark;  // 0 new, 1 visiting, 2 done
    std::function<bool(const std::string&)> visit = [&](const std::string& id) {
        if (!s_.count(id)) { if (err) *err = "missing dependency " + id; return false; }
        if (mark[id] == 2) return true;
        if (mark[id] == 1) { if (err) *err = "dependency cycle at " + id; return false; }
        mark[id] = 1;
        for (auto& d : s_.at(id).def.depends) if (!visit(d)) return false;
        mark[id] = 2;
        out.push_back(id);
        return true;
    };
    for (auto& id : seq_) if (!visit(id)) return {};
    return out;
}
static void persist_state(const std::string& id, SvcState st) {
    Registry::get().set("Services\\" + id, Json(Json::Object{{"state", lower(ServiceManager::state_name(st))}}));
}
bool ServiceManager::start(const std::string& id_, std::string* err) {
    std::string id = upper(id_);
    auto it = s_.find(id);
    if (it == s_.end()) { if (err) *err = "Unknown service " + id; return false; }
    ServiceInfo& si = it->second;
    if (si.state == SvcState::Running) return true;
    if (si.state == SvcState::Starting) { if (err) *err = "Dependency cycle"; return false; }
    si.state = SvcState::Starting;
    for (auto& d : si.def.depends) {
        std::string e;
        if (!start(d, &e)) {
            si.state = SvcState::Failed; si.error = "dependency " + d + " failed: " + e;
            if (err) *err = si.error;
            persist_state(id, si.state);
            return false;
        }
    }
    std::string e;
    bool ok = !si.def.start || si.def.start(e);
    if (!ok) {
        si.state = SvcState::Failed; si.error = e; si.since = now_s();
        if (err) *err = e;
        log_error("SERVICES", id + " failed to start: " + e);
        persist_state(id, si.state);
        return false;
    }
    si.state = SvcState::Running; si.error.clear(); si.since = now_s();
    si.pid = Processes::get().start(id, "service", "SYSTEM");
    log_info("SERVICES", "started " + id);
    persist_state(id, si.state);
    EventBus::get().emit("service.start", Json(Json::Object{{"name", id}}));
    return true;
}
bool ServiceManager::stop(const std::string& id_, std::string* err) {
    std::string id = upper(id_);
    auto it = s_.find(id);
    if (it == s_.end()) { if (err) *err = "Unknown service " + id; return false; }
    if (it->second.state != SvcState::Running) { if (err) *err = "Service not running"; return false; }
    for (auto& [oid, o] : s_)
        if (o.state == SvcState::Running && std::count(o.def.depends.begin(), o.def.depends.end(), id)) stop(oid);
    ServiceInfo& si = it->second;
    si.state = SvcState::Stopping;
    if (si.def.stop) si.def.stop();
    Processes::get().end(si.pid);
    si.pid = 0; si.state = SvcState::Stopped; si.since = now_s();
    log_info("SERVICES", "stopped " + id);
    persist_state(id, si.state);
    EventBus::get().emit("service.stop", Json(Json::Object{{"name", id}}));
    return true;
}
bool ServiceManager::restart(const std::string& id, std::string* err) {
    auto* i = info(id);
    if (i && i->state == SvcState::Running && !stop(id, err)) return false;
    return start(id, err);
}
void ServiceManager::start_auto(std::vector<std::string>* report) {
    std::string err;
    for (auto& id : order(&err)) {
        if (!s_[id].def.autostart) continue;
        std::string e;
        bool ok = start(id, &e);
        if (report) {
            char buf[160];
            std::snprintf(buf, sizeof buf, "Starting service %-24s [%s]%s", id.c_str(), ok ? " OK " : "FAIL", ok ? "" : (" " + e).c_str());
            report->push_back(buf);
        }
    }
    if (!err.empty() && report) report->push_back("Service graph error: " + err);
}
void ServiceManager::tick() {
    for (auto& [id, s] : s_)
        if (s.state == SvcState::Running && s.def.tick) s.def.tick();
}

// ---- Boot ---------------------------------------------------------------------------------
std::vector<std::string> boot_core() {
    std::vector<std::string> L;
    auto step = [&](const std::string& m, bool ok, const std::string& e = "") {
        char buf[200];
        std::snprintf(buf, sizeof buf, "%-40s [%s] %s", m.c_str(), ok ? " OK " : "FAIL", e.c_str());
        L.push_back(buf);
    };
    Drives::get().init();
    step("Mounting drives C: D: E:", fs::is_directory(Drives::get().roots['C']));
    std::error_code ec;
    for (auto d : {"FREECAS/BIN", "FREECAS/CONFIG", "FREECAS/DRIVERS", "FREECAS/LIB", "FREECAS/LOGS", "FREECAS/SERVICES",
                   "FREECAS/APPS", "USERS/ADMINISTRATOR", "USERS/USER", "RECYCLE", "TEMP", "DOCS"})
        fs::create_directories(Drives::get().roots['C'] + "/" + d, ec);
    step("Checking filesystem layout", !ec, ec.message());
    Registry::get().load();
    step("Loading registry REGISTRY.FCR", true);
    Processes::get().start("KERNEL", "system", "SYSTEM");
    Processes::get().start("DOSCORE", "system", "SYSTEM");
    register_builtin_services();
    log_info("BOOT", "FreeCAS++ core initialised");
    return L;
}

}  // namespace dos
