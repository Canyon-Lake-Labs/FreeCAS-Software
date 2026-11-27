// App framework: process-tracked windows, the standard frame layout, DOS-path file helpers and
// the registration list.
#include "apps.hpp"

#include "core.hpp"

namespace apps {

wm::Window* open_window(shell::Shell& s, const std::string& app_id, const std::string& title, WidgetPtr root,
                        int w, int h) {
    wm::WindowManager& m = s.wm();
    wm::Window* win = m.create(title, std::move(root), w, h);
    win->app = app_id;
    if (const shell::AppInfo* a = s.app(app_id)) win->icon = a->icon;
    int id = win->id;
    // Killing from Task Manager skips the on_close veto: the window goes away immediately.
    int pid = dos::Processes::get().start(title, "app", "", [&m, id] {
        if (wm::Window* x = m.find(id)) m.destroy(x);
    });
    win->on_destroy = [pid] { dos::Processes::get().end(pid); };
    return win;
}

Frame make_frame(WidgetPtr menubar, WidgetPtr body, bool status_line) {
    Frame f;
    f.root = std::make_shared<ui::Box>(true, 0, 0);
    if (menubar) f.root->add_child(menubar);
    body->stretch = 1;
    f.root->add_child(body);
    if (status_line) {
        f.status = f.root->add<ui::Label>();
        f.status->dim = true;
        f.status->pref_h = ui::theme().row_h;
    }
    return f;
}

bool load_dos_file(const std::string& dos_path, std::string& out, std::string* err) {
    auto real = dos::Drives::get().resolve(dos_path);
    if (!real) { if (err) *err = "Invalid path: " + dos_path; return false; }
    if (!dos::read_file(*real, out)) { if (err) *err = "Cannot read " + dos_path; return false; }
    return true;
}

bool save_dos_file(const std::string& dos_path, const std::string& data, std::string* err) {
    auto real = dos::Drives::get().resolve(dos_path);
    if (!real) { if (err) *err = "Invalid path: " + dos_path; return false; }
    if (!dos::Users::get().can_write(dos_path)) { if (err) *err = "Access denied: " + dos_path; return false; }
    if (!dos::write_file_atomic(*real, data)) { if (err) *err = "Cannot write " + dos_path; return false; }
    dos::EventBus::get().emit("file.saved", dos::Json(dos::Json::Object{{"path", dos_path}}));
    return true;
}

std::string dos_basename(const std::string& p) {
    size_t i = p.find_last_of('\\');
    return i == std::string::npos ? p : p.substr(i + 1);
}

std::string dos_dirname(const std::string& p) {
    size_t i = p.find_last_of('\\');
    if (i == std::string::npos) return p;
    if (i <= 2) return p.substr(0, 3);  // keep the root's backslash: C:\ .
    return p.substr(0, i);
}

void register_apps(shell::Shell& s) {
    add_notepad(s);
    add_calculator(s);
    add_taskmgr(s);
    add_sysinfo(s);
    add_settings(s);
    add_explorer(s);
    add_help(s);
    add_control(s);
}

}  // namespace apps
