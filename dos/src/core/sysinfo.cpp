// Real host information from /proc, uname and statvfs.
#include <csignal>
#include <cstring>
#include <dirent.h>
#include <fstream>
#include <sstream>
#include <sys/statvfs.h>
#include <sys/utsname.h>
#include <unistd.h>

#include "core.hpp"
#include "sys.hpp"

namespace dos {

CpuInfo cpu_info() {
    CpuInfo c;
    std::ifstream f("/proc/cpuinfo");
    std::string line;
    while (std::getline(f, line)) {
        auto p = line.find(':');
        if (p == std::string::npos) continue;
        std::string k = trim(line.substr(0, p)), v = trim(line.substr(p + 1));
        if (k == "model name" && c.model.empty()) c.model = v;
        else if (k == "processor") c.cores++;
        else if (k == "cpu MHz" && c.mhz == 0) c.mhz = std::atof(v.c_str());
    }
    if (c.cores == 0) c.cores = int(sysconf(_SC_NPROCESSORS_ONLN));
    if (c.model.empty()) {
        utsname u{};
        uname(&u);
        c.model = std::string(u.machine) + " processor";
    }
    return c;
}

MemInfo mem_info() {
    MemInfo m;
    std::ifstream f("/proc/meminfo");
    std::string k;
    uint64_t v;
    std::string unit;
    while (f >> k >> v) {
        std::getline(f, unit);
        if (k == "MemTotal:") m.total = v * 1024;
        else if (k == "MemAvailable:") m.available = v * 1024;
        else if (k == "SwapTotal:") m.swap_total = v * 1024;
        else if (k == "SwapFree:") m.swap_free = v * 1024;
    }
    return m;
}

std::vector<DiskInfo> disk_info() {
    std::vector<DiskInfo> out;
    for (auto& [l, r] : Drives::get().roots) {
        struct statvfs s{};
        DiskInfo d{std::string(1, l) + ":", r};
        if (statvfs(r.c_str(), &s) == 0) {
            d.total = uint64_t(s.f_blocks) * s.f_frsize;
            d.free = uint64_t(s.f_bavail) * s.f_frsize;
        }
        out.push_back(d);
    }
    return out;
}

std::string kernel_version() {
    utsname u{};
    uname(&u);
    return std::string(u.sysname) + " " + u.release + " (" + u.machine + ")";
}

std::string hostname() {
    char b[256] = {0};
    gethostname(b, sizeof b - 1);
    return b;
}

double uptime_s() {
    std::ifstream f("/proc/uptime");
    double u = 0;
    f >> u;
    return u;
}

double load_avg1() {
    std::ifstream f("/proc/loadavg");
    double l = 0;
    f >> l;
    return l;
}

double cpu_usage() {
    static uint64_t pidle = 0, ptotal = 0;
    std::ifstream f("/proc/stat");
    std::string cpu;
    uint64_t v[10] = {0};
    f >> cpu;
    for (auto& x : v) f >> x;
    uint64_t idle = v[3] + v[4], total = 0;
    for (auto x : v) total += x;
    double r = 0;
    if (ptotal && total > ptotal) r = 1.0 - double(idle - pidle) / double(total - ptotal);
    pidle = idle;
    ptotal = total;
    return r < 0 ? 0 : r > 1 ? 1 : r;
}

std::vector<HostProc> host_processes() {
    std::vector<HostProc> out;
    long hz = sysconf(_SC_CLK_TCK);
    DIR* d = opendir("/proc");
    if (!d) return out;
    while (dirent* e = readdir(d)) {
        if (!isdigit((unsigned char)e->d_name[0])) continue;
        int pid = std::atoi(e->d_name);
        std::string stat;
        if (!read_file(std::string("/proc/") + e->d_name + "/stat", stat)) continue;
        auto l = stat.find('('), r = stat.rfind(')');
        if (l == std::string::npos || r == std::string::npos) continue;
        HostProc p{pid, stat.substr(l + 1, r - l - 1), "", 0, 0, 0};
        std::istringstream ss(stat.substr(r + 2));
        std::vector<std::string> f;
        std::string tok;
        while (ss >> tok) f.push_back(tok);
        if (f.size() > 22) {
            p.state = f[0];
            p.cpu_s = double(std::stoull(f[11]) + std::stoull(f[12])) / double(hz);
            p.threads = std::atoi(f[17].c_str());
            p.rss_kb = std::stoull(f[21]) * uint64_t(sysconf(_SC_PAGESIZE)) / 1024;
        }
        out.push_back(p);
    }
    closedir(d);
    return out;
}

bool host_kill(int pid, std::string* err) {
    if (pid == getpid()) { if (err) *err = "Refusing to end the DOS shell itself"; return false; }
    if (::kill(pid, SIGTERM) != 0) { if (err) *err = std::strerror(errno); return false; }
    return true;
}

std::vector<std::string> display_info() {
    std::vector<std::string> v;
    const char* disp = std::getenv("DISPLAY");
    v.push_back(std::string("X display: ") + (disp ? disp : "(none)"));
    bool dri = access("/dev/dri", F_OK) == 0;
    v.push_back(std::string("GPU device nodes (/dev/dri): ") + (dri ? "present" : "none visible in this container"));
    v.push_back("Renderer: DGE software rasterizer (CPU). No GPU acceleration is used.");
    return v;
}

}  // namespace dos
