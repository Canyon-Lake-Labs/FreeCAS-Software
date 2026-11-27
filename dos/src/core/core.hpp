// FreeCAS++ system core: drives/paths, registry, event bus, logging, services, process table, users.
// This is the C++ expansion of shell/core.py + shell/fcr.py and shares their on-disk formats
// (REGISTRY.FCR, LOGS\SYSTEM.LOG) so the Python shell and DOS Modern Edition see the same state.
#pragma once
#include <chrono>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "json.hpp"

namespace dos {

std::string upper(std::string s);
std::string lower(std::string s);
std::vector<std::string> split(const std::string& s, char sep);
std::string trim(const std::string& s);
std::string now_str(const char* fmt = "%Y-%m-%d %H:%M:%S");
double now_s();  // monotonic seconds since process start
std::string human_size(uint64_t n);
bool read_file(const std::string& path, std::string& out);
bool write_file_atomic(const std::string& path, const std::string& data);

// ---- Drives -------------------------------------------------------------------------------
// C:, D:, E: map to host directories exactly as freecas.py does (FREECAS_ROOT, FREECAS_ROOT_D/E).
struct Drives {
    std::map<char, std::string> roots;
    static Drives& get();
    void init();
    // DOS path ("C:\\DOCS\\a.txt", "C:/docs") -> host path confined to a drive, or nullopt.
    // Matching is case-insensitive like the Python shell.
    std::optional<std::string> resolve(const std::string& dos) const;
    // Host path -> DOS path ("C:\\DOCS\\A.TXT" keeps real case).
    std::string to_dos(const std::string& real) const;
    bool inside(const std::string& real) const;
};

// ---- Registry -----------------------------------------------------------------------------
class Registry {
public:
    static Registry& get();
    void load();
    bool save();
    // Backslash-separated paths: "Desktop\\Theme".
    Json value(const std::string& path, const Json& def = Json()) const;
    std::string str(const std::string& path, const std::string& def = "") const { return value(path, def).as_str(def); }
    double num(const std::string& path, double def = 0) const { return value(path, def).as_num(def); }
    bool flag(const std::string& path, bool def = false) const { return value(path, def).as_bool(def); }
    void set(const std::string& path, const Json& v, bool persist = true);
    bool erase(const std::string& path);
    const Json& root() const { return data_; }
    std::string file() const;
    // Watchers fire after set/erase for any path that starts with prefix.
    int watch(const std::string& prefix, std::function<void(const std::string&)> fn);
    void unwatch(int id);
    // Undo history of the last 50 changes (path, old value).
    struct Change { std::string path; Json old; bool existed; };
    const std::vector<Change>& history() const { return hist_; }
    bool undo();
    std::string backup();  // copies REGISTRY.FCR to BACKUP\REGISTRY-<ts>.FCR, returns DOS path
private:
    Json data_;
    std::vector<Change> hist_;
    struct W { int id; std::string prefix; std::function<void(const std::string&)> fn; };
    std::vector<W> watchers_;
    int next_watch_ = 1;
    void notify(const std::string& path);
};

// ---- Event bus ----------------------------------------------------------------------------
struct Event {
    double time;
    std::string name;
    Json data;
};
class EventBus {
public:
    static EventBus& get();
    using Handler = std::function<void(const Event&)>;
    int on(const std::string& name, Handler h);  // "*" receives everything
    void off(int id);
    void emit(const std::string& name, Json data = Json::object());
    const std::vector<Event>& recent() const { return log_; }
private:
    struct Sub { int id; std::string name; Handler h; };
    std::vector<Sub> subs_;
    std::vector<Event> log_;
    int next_ = 1;
    int depth_ = 0;
};

// ---- Logger -------------------------------------------------------------------------------
enum class Level { Debug, Info, Warn, Error };
struct LogEntry { std::string time; Level level; std::string source; std::string msg; };
class Logger {
public:
    static Logger& get();
    void write(Level lv, const std::string& source, const std::string& msg);
    const std::vector<LogEntry>& entries() const { return mem_; }
    static const char* name(Level l);
private:
    std::vector<LogEntry> mem_;
};
void log_info(const std::string& src, const std::string& msg);
void log_warn(const std::string& src, const std::string& msg);
void log_error(const std::string& src, const std::string& msg);

// ---- Users --------------------------------------------------------------------------------
// Accounts mirror core.py (ADMINISTRATOR=admin, USER=standard), plus accounts added in the
// registry under Users\<NAME>. Passwords, when set, are stored as scrypt hashes (see sys.hpp).
// Permissions are FreeCAS policy enforced by FreeCAS code; they are NOT a kernel security boundary.
class Users {
public:
    static Users& get();
    std::string current = "ADMINISTRATOR";
    std::vector<std::string> list() const;
    std::string role(const std::string& u = "") const;  // "admin", "standard", "" if unknown
    bool exists(const std::string& u) const { return !role(u).empty(); }
    bool is_admin() const { return role() == "admin"; }
    bool has_password(const std::string& u) const;
    bool check_password(const std::string& u, const std::string& pw) const;
    bool set_password(const std::string& u, const std::string& pw);
    bool add(const std::string& u, const std::string& role, std::string* err = nullptr);
    bool remove(const std::string& u, std::string* err = nullptr);
    bool login(const std::string& u, const std::string& pw, std::string* err = nullptr);
    bool can_write(const std::string& dos_path) const;
    std::string home_dos(const std::string& u = "") const;  // C:\USERS\<NAME>
};

// ---- Processes ----------------------------------------------------------------------------
// In-process task table. DOS apps run inside the single `dos` host process, cooperatively
// scheduled on the UI thread; a PID here is a FreeCAS task ID, not a kernel PID.
struct Proc {
    int pid;
    std::string name, kind, owner;  // kind: system | service | app
    double started;
    std::function<void()> on_kill;
    double cpu_ms = 0;              // accumulated time spent in this task's callbacks
    size_t mem_hint = 0;            // bytes of surfaces/buffers owned (approximate)
};
class Processes {
public:
    static Processes& get();
    int start(const std::string& name, const std::string& kind = "app", const std::string& owner = "",
              std::function<void()> on_kill = nullptr);
    bool end(int pid);
    int kill(const std::string& key, std::string* err = nullptr);  // pid or name
    Proc* find(int pid);
    std::vector<Proc> list() const;
private:
    std::map<int, Proc> t_;
    int next_ = 100;
};

// ---- Services -----------------------------------------------------------------------------
enum class SvcState { Stopped, Starting, Running, Stopping, Failed };
struct ServiceDef {
    std::string id, name, description;
    std::vector<std::string> depends;
    bool autostart = true;
    std::function<bool(std::string&)> start;  // returns false + error on failure
    std::function<void()> stop;
    std::function<void()> tick;               // optional periodic work (main thread)
};
struct ServiceInfo { ServiceDef def; SvcState state = SvcState::Stopped; int pid = 0; std::string error; double since = 0; };
class ServiceManager {
public:
    static ServiceManager& get();
    void add(ServiceDef d);
    bool start(const std::string& id, std::string* err = nullptr);  // starts dependencies first
    bool stop(const std::string& id, std::string* err = nullptr);   // stops dependents first
    bool restart(const std::string& id, std::string* err = nullptr);
    void start_auto(std::vector<std::string>* report = nullptr);
    void tick();
    const ServiceInfo* info(const std::string& id) const;
    std::vector<const ServiceInfo*> all() const;
    static const char* state_name(SvcState s);
    // Topological start order; empty + err if there is a cycle or missing dependency.
    std::vector<std::string> order(std::string* err = nullptr) const;
private:
    std::map<std::string, ServiceInfo> s_;
    std::vector<std::string> seq_;
};

// Built-in services (services.cpp): EVENTLOG, REGSVC, FSMON, NETSVC, TIMESVC, SEARCHIDX, AUDIOSVC.
// boot_core() registers them; the desktop calls ServiceManager::start_auto().
void register_builtin_services();
// File-name search over the SEARCHIDX index (DOS paths, case-insensitive substring).
std::vector<std::string> search_files(const std::string& q, size_t max = 200);
size_t search_index_size();

// Boots the FreeCAS++ core: drives, directory layout, registry, built-in services. Returns lines.
std::vector<std::string> boot_core();

}  // namespace dos
