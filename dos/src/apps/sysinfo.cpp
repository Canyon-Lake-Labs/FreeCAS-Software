// System Information: a read-only report of what the desktop can see of the machine it runs on:
// OS build, CPU, memory, drives, display/GPU, network and services. Every value comes from
// sys.hpp (/proc, uname, statvfs) or the FreeCAS++ core; nothing is invented, and entries that
// cannot be read from inside the container say so.
#include <cstdio>
#include <memory>

#include "apps.hpp"
#include "core.hpp"
#include "lists.hpp"
#include "sys.hpp"

namespace apps {

namespace {

using Rows = std::vector<ui::ListView::Row>;

void add(Rows& r, const std::string& k, const std::string& v) { r.push_back({{k, v}, {}, k}); }

std::string duration(double s) {
    char b[64];
    int d = int(s / 86400), h = int(s / 3600) % 24, m = int(s / 60) % 60;
    std::snprintf(b, sizeof b, "%dd %02dh %02dm", d, h, m);
    return b;
}

Rows section_rows(int i) {
    Rows r;
    if (i == 0) {
        add(r, "Operating system", "DOS: Modern Edition on FreeCAS++");
        add(r, "Host name", dos::hostname());
        add(r, "Kernel", dos::kernel_version());
        add(r, "Uptime", duration(dos::uptime_s()));
        add(r, "Current user", dos::Users::get().current);
        add(r, "Theme", ui::theme().name);
    } else if (i == 1) {
        dos::CpuInfo c = dos::cpu_info();
        char mhz[32];
        std::snprintf(mhz, sizeof mhz, "%.0f MHz", c.mhz);
        add(r, "Processor", c.model.empty() ? "(not reported)" : c.model);
        add(r, "Logical cores", std::to_string(c.cores));
        add(r, "Clock", c.mhz > 0 ? mhz : "(not reported)");
        char ld[32];
        std::snprintf(ld, sizeof ld, "%.2f", dos::load_avg1());
        add(r, "Load (1 min)", ld);
    } else if (i == 2) {
        dos::MemInfo m = dos::mem_info();
        add(r, "Total", dos::human_size(m.total));
        add(r, "Available", dos::human_size(m.available));
        add(r, "Swap total", dos::human_size(m.swap_total));
        add(r, "Swap free", dos::human_size(m.swap_free));
    } else if (i == 3) {
        for (const dos::DiskInfo& d : dos::disk_info())
            add(r, d.drive, dos::human_size(d.free) + " free of " + dos::human_size(d.total));
    } else if (i == 4) {
        for (const std::string& l : dos::display_info()) {
            auto c = l.find(':');
            if (c == std::string::npos) add(r, "Display", l);
            else add(r, dos::trim(l.substr(0, c)), dos::trim(l.substr(c + 1)));
        }
        add(r, "Renderer", "DGE software rasteriser (no GPU acceleration)");
    } else if (i == 5) {
        for (const dos::NetIf& n : dos::interfaces())
            if (!n.address.empty())
                add(r, n.name + " (" + n.family + ")", n.address + (n.up ? "" : "  [down]"));
        std::string g = dos::default_gateway();
        add(r, "Default gateway", g.empty() ? "(none)" : g);
        std::string dns;
        for (const std::string& d : dos::dns_servers()) dns += (dns.empty() ? "" : ", ") + d;
        add(r, "DNS servers", dns.empty() ? "(none)" : dns);
    } else {
        for (const dos::ServiceInfo* s : dos::ServiceManager::get().all())
            add(r, s->def.id, dos::ServiceManager::state_name(s->state) + (s->error.empty() ? "" : "  - " + s->error));
    }
    if (r.empty()) add(r, "(nothing)", "Not visible from inside this container");
    return r;
}

const char* kSections[] = {"System", "Processor", "Memory", "Drives", "Display", "Network", "Services"};

}  // namespace

void add_sysinfo(shell::Shell& s) {
    s.add_app({"sysinfo", "System Information", "sysinfo", "System Tools",
               "OS, hardware, drives, display, network and services as seen by the desktop",
               [&s] {
                   auto nav = std::make_shared<ui::ListView>();
                   nav->columns = {{"Category", 140}};
                   nav->header = false;
                   Rows cats;
                   for (const char* c : kSections) cats.push_back({{c}, {}, c});
                   nav->set_rows(cats);
                   auto list = std::make_shared<ui::ListView>();
                   list->columns = {{"Item", 170}, {"Value", 360}};
                   auto split = std::make_shared<ui::Splitter>(nav, list, false, 160);
                   auto f = make_frame(nullptr, split, true);
                   auto status = f.status;
                   nav->on_select = [nav, list, status](int i) {
                       if (i < 0) return;
                       list->set_rows(section_rows(i));
                       status->text = std::string(kSections[i]) + ": " + std::to_string(list->rows().size()) + " entries";
                       status->invalidate();
                   };
                   open_window(s, "sysinfo", "System Information", f.root, 640, 420);
                   nav->select(0);  // fills the right pane via on_select
               },
               {"about", "computer", "hardware", "cpu", "memory", "version", "specs"}});
}

}  // namespace apps
