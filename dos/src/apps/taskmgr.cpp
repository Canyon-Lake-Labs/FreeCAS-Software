// Task Manager: FreeCAS tasks (the in-process task table), services (start/stop with
// dependencies), host processes seen from inside the container, and CPU/memory usage. All
// numbers come from Processes, ServiceManager and /proc; nothing is simulated. Refreshes once a
// second.
#include <cstdio>
#include <memory>

#include "apps.hpp"
#include "core.hpp"
#include "lists.hpp"
#include "sys.hpp"

namespace apps {

namespace {

// A column box whose tick runs a callback: the page refresh timer.
struct Ticker : ui::Box {
    Ticker() : ui::Box(true, 6, 8) {}
    std::function<void(double)> fn;
    void tick(double now_ms) override { if (fn) fn(now_ms); }
};

using Rows = std::vector<ui::ListView::Row>;

Rows task_rows() {
    Rows r;
    double now = dos::now_s();
    for (const dos::Proc& p : dos::Processes::get().list()) {
        char cpu[32], up[32];
        std::snprintf(cpu, sizeof cpu, "%.1f ms", p.cpu_ms);
        std::snprintf(up, sizeof up, "%.0f s", now - p.started);
        r.push_back({{std::to_string(p.pid), p.name, p.kind, p.owner, cpu, up}, {}, std::to_string(p.pid)});
    }
    return r;
}

Rows service_rows() {
    Rows r;
    for (const dos::ServiceInfo* i : dos::ServiceManager::get().all()) {
        std::string deps;
        for (const std::string& d : i->def.depends) deps += (deps.empty() ? "" : ", ") + d;
        r.push_back({{i->def.id, i->def.name, dos::ServiceManager::state_name(i->state), deps, i->error}, {}, i->def.id});
    }
    return r;
}

Rows host_rows() {
    Rows r;
    for (const dos::HostProc& p : dos::host_processes()) {
        char cpu[32];
        std::snprintf(cpu, sizeof cpu, "%.1f s", p.cpu_s);
        r.push_back({{std::to_string(p.pid), p.name, p.state, dos::human_size(p.rss_kb * 1024), cpu,
                      std::to_string(p.threads)}, {}, std::to_string(p.pid)});
    }
    return r;
}

std::shared_ptr<ui::ListView> make_list(std::vector<ui::ListView::Column> cols) {
    auto l = std::make_shared<ui::ListView>();
    l->columns = std::move(cols);
    l->stretch = 1;
    return l;
}

}  // namespace

void add_taskmgr(shell::Shell& s) {
    s.add_app({"taskmgr", "Task Manager", "taskmgr", "System Tools", "Tasks, services, host processes and performance",
               [&s] {
                   auto root = std::make_shared<Ticker>();
                   auto tabs = root->add<ui::TabBar>();
                   tabs->tabs = {"Tasks", "Services", "Host", "Performance"};
                   auto tasks = make_list({{"PID", 50}, {"Name", 150}, {"Kind", 70}, {"Owner", 80},
                                           {"CPU", 80, dge::Align::Right}, {"Up", 60, dge::Align::Right}});
                   auto svcs = make_list({{"ID", 90}, {"Name", 150}, {"State", 80}, {"Depends", 120}, {"Error", 160}});
                   auto host = make_list({{"PID", 60}, {"Name", 160}, {"State", 50}, {"Memory", 90, dge::Align::Right},
                                          {"CPU", 80, dge::Align::Right}, {"Thr", 40, dge::Align::Right}});
                   auto perf = std::make_shared<ui::Box>(true, 8, 4);
                   perf->stretch = 1;
                   auto cpu_l = perf->add<ui::Label>("CPU");
                   auto cpu_b = perf->add<ui::ProgressBar>();
                   auto mem_l = perf->add<ui::Label>("Memory");
                   auto mem_b = perf->add<ui::ProgressBar>();
                   auto info = perf->add<ui::Label>();
                   info->wrap = true;
                   info->dim = true;
                   perf->add<ui::Spacer>();
                   for (auto& w : std::vector<WidgetPtr>{tasks, svcs, host, perf}) root->add_child(w);

                   auto err = root->add<ui::Label>();
                   err->color = ui::theme().error;
                   auto row = root->add<ui::Box>(false, 6, 0);
                   row->add<ui::Spacer>();
                   auto start = row->add<ui::Button>("Start");
                   auto stop = row->add<ui::Button>("Stop");
                   auto end = row->add<ui::Button>("End Task");

                   std::vector<WidgetPtr> pages{tasks, svcs, host, perf};
                   ui::Box* rp = root.get();
                   auto refresh = [=] {
                       int t = tabs->current;
                       if (t == 0) tasks->set_rows(task_rows());
                       if (t == 1) svcs->set_rows(service_rows());
                       if (t == 2) host->set_rows(host_rows());
                       if (t == 3) {
                           double c = dos::cpu_usage();
                           dos::MemInfo m = dos::mem_info();
                           double used = m.total ? double(m.total - m.available) / m.total : 0;
                           char buf[96];
                           std::snprintf(buf, sizeof buf, "CPU  %.0f%%   (load %.2f)", c * 100, dos::load_avg1());
                           cpu_l->text = buf;
                           cpu_b->value = c * 100;
                           mem_l->text = "Memory  " + dos::human_size(m.total - m.available) + " of " + dos::human_size(m.total);
                           mem_b->value = used * 100;
                           dos::CpuInfo ci = dos::cpu_info();
                           info->text = ci.model + ", " + std::to_string(ci.cores) + " cores. Host: " + dos::hostname() +
                                        ", kernel " + dos::kernel_version() + ". Figures are for the container's view of the host.";
                       }
                       rp->invalidate();
                   };
                   auto show = [=](int t) {
                       for (size_t i = 0; i < pages.size(); ++i) pages[i]->visible = int(i) == t;
                       start->visible = stop->visible = t == 1;
                       end->visible = t == 0 || t == 2;
                       err->text.clear();
                       refresh();
                       rp->layout_tree();
                   };
                   tabs->on_change = show;
                   auto fail = [err](const std::string& m) { err->text = m; err->invalidate(); };

                   end->on_click = [=] {
                       std::string e;
                       if (tabs->current == 0) {
                           int i = tasks->current();
                           if (i < 0) return fail("Select a task first.");
                           if (!dos::Processes::get().kill(tasks->rows()[i].key, &e)) return fail(e);
                       } else {
                           int i = host->current();
                           if (i < 0) return fail("Select a process first.");
                           if (!dos::host_kill(std::stoi(host->rows()[i].key), &e)) return fail(e);
                       }
                       err->text.clear();
                       refresh();
                   };
                   auto svc_op = [=](bool on) {
                       int i = svcs->current();
                       if (i < 0) return fail("Select a service first.");
                       std::string id = svcs->rows()[i].key, e;
                       bool ok = on ? dos::ServiceManager::get().start(id, &e) : dos::ServiceManager::get().stop(id, &e);
                       if (!ok) return fail(id + ": " + e);
                       err->text.clear();
                       refresh();
                   };
                   start->on_click = [svc_op] { svc_op(true); };
                   stop->on_click = [svc_op] { svc_op(false); };
                   auto last = std::make_shared<double>(0);
                   root->fn = [refresh, last](double now) {
                       if (now - *last < 1000) return;
                       *last = now;
                       refresh();
                   };

                   open_window(s, "taskmgr", "Task Manager", root, 640, 440);
                   show(0);
               },
               {"processes", "kill", "services", "performance", "cpu", "memory"}});
}

}  // namespace apps
