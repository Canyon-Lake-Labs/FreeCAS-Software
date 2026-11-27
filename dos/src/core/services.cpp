// Built-in services. Each one does real, observable work; none pretends to drive hardware the
// container does not have. Services run on the main thread via ServiceManager::tick() and throttle
// themselves with now_s(), so a slow service delays the frame. See docs/services.md.
#include <algorithm>
#include <cctype>
#include <ctime>
#include <filesystem>

#include "core.hpp"
#include "sys.hpp"

namespace fs = std::filesystem;

namespace dos {

namespace {

// SEARCHIDX state: DOS paths of indexed files, rebuilt at most once a minute.
std::vector<std::string> g_index;
double g_index_at = -1e9;
const size_t kIndexMax = 20000;

void rebuild_index() {
    g_index.clear();
    std::error_code ec;
    for (auto& [letter, root] : Drives::get().roots) {
        fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end;
        for (; it != end && g_index.size() < kIndexMax; it.increment(ec)) {
            if (ec) break;
            if (it->is_regular_file(ec)) g_index.push_back(Drives::get().to_dos(it->path().string()));
        }
    }
    g_index_at = now_s();
    Registry::get().set("Services\\SEARCHIDX\\Files", Json(int64_t(g_index.size())), false);
}

int g_eventlog_sub = 0;
int g_last_minute = -1;
double g_disk_at = -1e9;

void check_disks() {
    g_disk_at = now_s();
    for (auto& d : disk_info()) {
        if (d.total == 0) continue;
        double pct = 100.0 * double(d.free) / double(d.total);
        if (pct < 5.0) log_warn("FSMON", "Drive " + d.drive + " is low on space");
        EventBus::get().emit("disk.status", Json(Json::Object{{"drive", d.drive}, {"free_pct", pct}}));
    }
}

}  // namespace

std::vector<std::string> search_files(const std::string& q, size_t max) {
    std::vector<std::string> out;
    std::string needle = lower(q);
    if (needle.empty()) return out;
    for (auto& p : g_index) {
        if (lower(p).find(needle) == std::string::npos) continue;
        out.push_back(p);
        if (out.size() >= max) break;
    }
    return out;
}

size_t search_index_size() { return g_index.size(); }

void register_builtin_services() {
    auto& S = ServiceManager::get();
    S.add({"EVENTLOG", "Event Log", "Records service and app events from the event bus in SYSTEM.LOG.", {}, true,
           [](std::string&) {
               g_eventlog_sub = EventBus::get().on("*", [](const Event& e) {
                   if (e.name.rfind("svc.", 0) == 0 || e.name.rfind("app.", 0) == 0)
                       log_info("EVENTLOG", e.name + " " + e.data.dump());
               });
               return true;
           },
           [] { EventBus::get().off(g_eventlog_sub); g_eventlog_sub = 0; }, nullptr});
    S.add({"REGSVC", "Registry", "Keeps REGISTRY.FCR on disk; saves it when stopped.", {"EVENTLOG"}, true,
           [](std::string& e) {
               if (Registry::get().save()) return true;
               e = "cannot write " + Registry::get().file();
               return false;
           },
           [] { Registry::get().save(); }, nullptr});
    S.add({"FSMON", "Drive Monitor", "Checks free space on C: D: E: every 30 s; warns below 5%.", {"EVENTLOG"}, true,
           [](std::string& e) {
               for (char d : {'C', 'D', 'E'})
                   if (!Drives::get().roots.count(d) || !fs::is_directory(Drives::get().roots[d])) {
                       e = std::string("drive ") + d + ": is not mounted";
                       return false;
                   }
               check_disks();
               return true;
           },
           nullptr, [] { if (now_s() - g_disk_at >= 30) check_disks(); }});
    S.add({"NETSVC", "Network", "Reads host interfaces, DNS and the gateway; resolves Network\\Hosts first.",
           {"REGSVC"}, true,
           [](std::string& e) {
               auto ifs = interfaces();
               if (ifs.empty()) { e = "no network interfaces visible"; return false; }
               Registry::get().set("Services\\NETSVC\\Interfaces", Json(int(ifs.size())), false);
               Registry::get().set("Services\\NETSVC\\Gateway", Json(default_gateway()), false);
               return true;
           },
           nullptr, nullptr});
    S.add({"TIMESVC", "Time", "Emits time.minute on the event bus each minute (the taskbar clock uses it).",
           {"EVENTLOG"}, true, [](std::string&) { g_last_minute = -1; return true; }, nullptr,
           [] {
               std::time_t t = std::time(nullptr);
               std::tm lt{};
               localtime_r(&t, &lt);
               if (lt.tm_min == g_last_minute) return;
               g_last_minute = lt.tm_min;
               EventBus::get().emit("time.minute", Json(Json::Object{{"hour", lt.tm_hour}, {"minute", lt.tm_min}}));
           }});
    S.add({"SEARCHIDX", "Search Indexer", "Indexes file names on all drives (max 20000) once a minute.", {"FSMON"},
           true, [](std::string&) { rebuild_index(); return true; }, [] { g_index.clear(); },
           [] { if (now_s() - g_index_at >= 60) rebuild_index(); }});
    // Listed so the gap is visible in Services rather than hidden: there is no audio output driver.
    S.add({"AUDIOSVC", "Audio", "Audio output. Not implemented: starting it always fails with the reason.",
           {"EVENTLOG"}, false,
           [](std::string& e) {
               e = fs::exists("/dev/snd") ? "audio output driver not implemented"
                                          : "no sound device (/dev/snd missing) and no audio output driver";
               return false;
           },
           nullptr, nullptr});
}

}  // namespace dos
