// Settings: appearance (theme, wallpaper), taskbar (auto-hide, pinned apps) and accounts. Every
// choice is written to the registry (Desktop\Theme, Desktop\Wallpaper, Shell\AutoHide,
// Shell\Pinned) and applied immediately, so it survives a restart.
#include <algorithm>
#include <memory>

#include "apps.hpp"
#include "core.hpp"
#include "image.hpp"
#include "lists.hpp"

namespace apps {

namespace {

// Re-renders everything after a theme change: window surfaces, the taskbar and the desktop.
void apply_theme(shell::Shell& s, const std::string& id) {
    if (!ui::set_theme(id)) return;
    dos::Registry::get().set("Desktop\\Theme", id);
    for (auto& w : s.wm().windows()) w->invalidate();
    s.rebuild();
    s.wm().damage_all();
}

// `dos_path` empty = the theme's gradient. Returns an error message, or "" on success.
std::string apply_wallpaper(shell::Shell& s, const std::string& dos_path) {
    dge::Image img;
    if (!dos_path.empty()) {
        auto real = dos::Drives::get().resolve(dos_path);
        std::string err;
        if (!real) return "Invalid path: " + dos_path;
        if (!dge::load_image(*real, img, &err)) return err;
    }
    s.wm().set_wallpaper(std::move(img));
    dos::Registry::get().set("Desktop\\Wallpaper", dos_path.empty() ? std::string("teal") : dos_path);
    s.wm().damage_all();
    return "";
}

std::shared_ptr<ui::Box> appearance_page(shell::Shell& s) {
    auto p = std::make_shared<ui::Box>(true, 8, 10);
    p->add<ui::Label>("Theme")->dim = true;
    auto list = p->add<ui::ListView>();
    list->columns = {{"Theme", 160}, {"Effects", 260}};
    list->stretch = 1;
    std::vector<ui::ListView::Row> rows;
    int cur = 0;
    for (const ui::Theme& t : ui::builtin_themes()) {
        if (t.id == ui::theme().id) cur = int(rows.size());
        std::string fx = t.glass ? "glass, shadows, animation" : t.shadows ? "shadows, animation" : "none (fastest)";
        rows.push_back({{t.name, fx}, {}, t.id});
    }
    list->set_rows(rows);
    list->select(cur);
    shell::Shell* sp = &s;
    list->on_select = [sp, list](int i) { if (i >= 0) apply_theme(*sp, list->rows()[i].key); };

    p->add<ui::Label>("Wallpaper")->dim = true;
    auto cur_wp = p->add<ui::Label>();
    std::string wp = dos::Registry::get().str("Desktop\\Wallpaper");
    cur_wp->text = wp.find(':') == std::string::npos ? "Theme gradient" : wp;
    auto err = p->add<ui::Label>();
    err->color = ui::theme().error;
    auto row = p->add<ui::Box>(false, 6, 0);
    auto browse = row->add<ui::Button>("Browse...");
    auto none = row->add<ui::Button>("Use theme gradient");
    row->add<ui::Spacer>();
    auto set = [sp, cur_wp, err](const std::string& path) {
        err->text = apply_wallpaper(*sp, path);
        if (err->text.empty()) cur_wp->text = path.empty() ? "Theme gradient" : path;
        cur_wp->invalidate();
        err->invalidate();
    };
    browse->on_click = [sp, set] { file_dialog(*sp, false, "C:\\", set); };
    none->on_click = [set] { set(""); };
    return p;
}

std::shared_ptr<ui::Box> taskbar_page(shell::Shell& s) {
    auto p = std::make_shared<ui::Box>(true, 8, 10);
    auto hide = p->add<ui::CheckBox>("Automatically hide the taskbar");
    hide->set_checked(s.auto_hide());
    shell::Shell* sp = &s;
    hide->on_change = [sp](bool on) { sp->set_auto_hide(on); };
    p->add<ui::Label>("Pinned to the start menu (tick to pin)")->dim = true;
    auto scroll_box = std::make_shared<ui::Box>(true, 4, 0);
    std::vector<std::string> pinned = s.pinned();
    for (const shell::AppInfo& a : s.apps()) {
        if (a.hidden) continue;
        auto c = scroll_box->add<ui::CheckBox>(a.name);
        c->set_checked(std::find(pinned.begin(), pinned.end(), a.id) != pinned.end());
        std::string id = a.id;
        c->on_change = [sp, id](bool on) { sp->set_pinned(id, on); };
    }
    auto sv = p->add<ui::ScrollView>(scroll_box);
    sv->stretch = 1;
    return p;
}

std::shared_ptr<ui::Box> accounts_page() {
    auto p = std::make_shared<ui::Box>(true, 8, 10);
    dos::Users& u = dos::Users::get();
    p->add<ui::Label>("Signed in as " + u.current + (u.is_admin() ? " (administrator)" : ""));
    auto list = p->add<ui::ListView>();
    list->columns = {{"User", 160}, {"Role", 120}, {"Home", 200}};
    list->stretch = 1;
    std::vector<ui::ListView::Row> rows;
    for (const std::string& n : u.list()) rows.push_back({{n, u.role(n), u.home_dos(n)}, {}, n});
    list->set_rows(rows);
    auto note = p->add<ui::Label>("Accounts are FreeCAS++ users (scrypt password hashes in the registry). "
                                  "They control file write access inside the desktop, not host OS permissions.");
    note->wrap = true;
    note->dim = true;
    return p;
}

}  // namespace

void add_settings(shell::Shell& s) {
    s.add_app({"settings", "Settings", "settings", "System Tools", "Theme, wallpaper, taskbar and accounts",
               [&s] {
                   auto root = std::make_shared<ui::Box>(true, 0, 0);
                   auto tabs = root->add<ui::TabBar>();
                   tabs->tabs = {"Appearance", "Taskbar", "Accounts"};
                   std::vector<WidgetPtr> pages{appearance_page(s), taskbar_page(s), accounts_page()};
                   for (auto& pg : pages) { pg->stretch = 1; root->add_child(pg); }
                   ui::Box* rp = root.get();
                   tabs->on_change = [pages, rp](int t) {
                       for (size_t i = 0; i < pages.size(); ++i) pages[i]->visible = int(i) == t;
                       rp->layout_tree();
                       rp->invalidate();
                   };
                   open_window(s, "settings", "Settings", root, 560, 460);
                   tabs->on_change(0);
               },
               {"theme", "wallpaper", "background", "dark", "aero", "taskbar", "personalize", "accounts", "users"}});
}

}  // namespace apps
