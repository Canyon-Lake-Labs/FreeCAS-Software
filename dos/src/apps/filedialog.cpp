// File open/save chooser over the DOS drives: a drive row, a path field, a folder listing (folders
// first) and, for saving, a name field. Paths shown and returned are DOS paths.
#include <algorithm>
#include <filesystem>

#include "apps.hpp"
#include "core.hpp"
#include "lists.hpp"

namespace fs = std::filesystem;

namespace apps {

namespace {

struct FileDlg {
    std::string dir;
    std::shared_ptr<ui::TextBox> path, name;
    std::shared_ptr<ui::ListView> list;
    std::shared_ptr<ui::Label> err;

    void go(const std::string& d) {
        auto real = dos::Drives::get().resolve(d);
        std::error_code ec;
        if (!real || !fs::is_directory(*real, ec)) { err->text = "Not a folder: " + d; err->invalidate(); return; }
        dir = dos::Drives::get().to_dos(*real);
        path->set_text(dir);
        err->text.clear();
        std::vector<ui::ListView::Row> dirs, files;
        if (dir.size() > 3) dirs.push_back({{"..", "", "Up"}, {}, ".."});
        for (auto it = fs::directory_iterator(*real, ec); !ec && it != fs::directory_iterator(); it.increment(ec)) {
            std::string n = it->path().filename().string();
            if (n.empty() || n[0] == '.') continue;
            if (it->is_directory(ec)) dirs.push_back({{n, "", "Folder"}, {}, n});
            else files.push_back({{n, dos::human_size(it->file_size(ec)), "File"}, {}, n});
        }
        auto by_name = [](auto& a, auto& b) { return dos::upper(a.key) < dos::upper(b.key); };
        std::sort(dirs.begin() + (dirs.size() && dirs[0].key == ".." ? 1 : 0), dirs.end(), by_name);
        std::sort(files.begin(), files.end(), by_name);
        dirs.insert(dirs.end(), files.begin(), files.end());
        list->set_rows(std::move(dirs));
        list->invalidate();
    }
    std::string join(const std::string& n) const { return dir.back() == '\\' ? dir + n : dir + "\\" + n; }
};

}  // namespace

void file_dialog(shell::Shell& s, bool save, const std::string& start_dir, std::function<void(const std::string&)> ok) {
    wm::WindowManager& m = s.wm();
    auto d = std::make_shared<FileDlg>();
    auto win_id = std::make_shared<int>(0);
    auto root = std::make_shared<ui::Box>(true, 6, 10);
    auto drives = root->add<ui::Box>(false, 4, 0);
    d->path = root->add<ui::TextBox>();
    d->list = root->add<ui::ListView>();
    d->list->columns = {{"Name", 260}, {"Size", 80, dge::Align::Right}, {"Type", 80}};
    d->list->stretch = 1;
    d->name = root->add<ui::TextBox>();
    d->name->placeholder = "File name";
    d->name->visible = save;
    d->err = root->add<ui::Label>();
    d->err->color = ui::theme().error;
    auto row = root->add<ui::Box>(false, 8, 0);
    row->add<ui::Spacer>();

    auto finish = [&m, d, win_id, ok](const std::string& chosen) {
        m.post([&m, win_id, ok, chosen] {
            if (wm::Window* x = m.find(*win_id)) m.destroy(x);
            if (ok) ok(chosen);
        });
    };
    auto accept = [d, save, finish] {
        std::string n = save ? dos::trim(d->name->text()) : std::string();
        int cur = d->list->current();
        if (!save && cur >= 0) n = d->list->rows()[cur].key;
        if (n.empty() || n == "..") { d->err->text = "Choose a file"; d->err->invalidate(); return; }
        std::error_code ec;
        auto real = dos::Drives::get().resolve(d->join(n));
        if (real && fs::is_directory(*real, ec)) { d->go(d->join(n)); return; }
        if (!save && (!real || !fs::exists(*real, ec))) { d->err->text = "File not found"; d->err->invalidate(); return; }
        finish(d->join(n));
    };
    for (auto& [letter, _] : dos::Drives::get().roots) {
        std::string root_dir = std::string(1, letter) + ":\\";
        drives->add<ui::Button>(root_dir, [d, root_dir] { d->go(root_dir); })->pref_w = 48;
    }
    drives->add<ui::Spacer>();
    row->add<ui::Button>(save ? "Save" : "Open", accept)->pref_w = 84;
    row->add<ui::Button>("Cancel", [&m, win_id] {
        m.post([&m, win_id] { if (wm::Window* x = m.find(*win_id)) m.destroy(x); });
    })->pref_w = 84;

    d->path->on_enter = [d](const std::string& t) { d->go(dos::trim(t)); };
    d->name->on_enter = [accept](const std::string&) { accept(); };
    d->list->on_select = [d, save](int i) {
        const auto& r = d->list->rows()[i];
        if (save && r.cells[2] == "File") d->name->set_text(r.key);
    };
    d->list->on_activate = [d, accept](int i) {
        const auto& r = d->list->rows()[i];
        if (r.key == "..") d->go(dos_dirname(d->dir));
        else if (r.cells[2] == "Folder") d->go(d->join(r.key));
        else accept();
    };

    wm::Window* win = m.create(save ? "Save As" : "Open", root, 460, 340);
    *win_id = win->id;
    win->app = "dialog";
    win->icon = "folder";
    win->maximizable = win->minimizable = false;
    d->go(start_dir.empty() ? dos::Users::get().home_dos() : start_dir);
    if (d->list->rows().empty() && d->dir.empty()) d->go("C:\\");
    win->set_focus(save ? static_cast<ui::Widget*>(d->name.get()) : d->list.get());
}

}  // namespace apps
