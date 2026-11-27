// Control Panel: one place that lists every system tool and settings page. Each entry is just a
// shortcut to a registered app; entries whose app is not installed are left out rather than shown
// as dead links.
#include <memory>

#include "apps.hpp"
#include "lists.hpp"

namespace apps {

namespace {

struct Applet { const char* app; const char* title; const char* what; };
const Applet kApplets[] = {
    {"settings", "Appearance and Personalisation", "Theme, wallpaper and visual effects"},
    {"settings", "Taskbar and Start Menu", "Auto-hide and pinned programs"},
    {"settings", "User Accounts", "Who is signed in and which accounts exist"},
    {"taskmgr", "Tasks and Services", "Running tasks, services and their dependencies"},
    {"sysinfo", "System", "Processor, memory, drives, display and network"},
    {"appmgr", "Programs", "Install and remove local application packages"},
    {"explorer", "Drives and Files", "Browse C:, D: and E:"},
    {"help", "Help and Support", "How the desktop works and what it cannot do"},
};

}  // namespace

void add_control(shell::Shell& s) {
    s.add_app({"control", "Control Panel", "control", "System Tools", "Every system setting and tool in one place",
               [&s] {
                   auto list = std::make_shared<ui::ListView>();
                   list->columns = {{"Item", 220}, {"Description", 300}};
                   std::vector<ui::ListView::Row> rows;
                   std::vector<std::string> targets;
                   for (const Applet& a : kApplets) {
                       const shell::AppInfo* info = s.app(a.app);
                       if (!info) continue;
                       std::string icon = info->icon;
                       rows.push_back({{a.title, a.what}, [icon](dge::Canvas& c, dge::Rect r) { shell::draw_icon(c, icon, r); }, a.title});
                       targets.push_back(a.app);
                   }
                   list->set_rows(rows);
                   auto f = make_frame(nullptr, list, true);
                   f.status->text = "Double-click an item to open it.";
                   shell::Shell* sp = &s;
                   wm::WindowManager* m = &s.wm();
                   // Launch after the click finishes so the new window takes focus cleanly.
                   list->on_activate = [sp, m, targets](int i) {
                       if (i < 0 || i >= int(targets.size())) return;
                       std::string id = targets[i];
                       m->post([sp, id] { sp->launch(id); });
                   };
                   open_window(s, "control", "Control Panel", f.root, 560, 340);
               },
               {"control panel", "settings", "system", "preferences", "configuration"}});
}

}  // namespace apps
