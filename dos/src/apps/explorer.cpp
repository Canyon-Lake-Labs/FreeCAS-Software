// Explorer: a drive/folder tree on the left and the current folder's contents on the right, with
// back/up navigation, a path box, new folder, rename and delete. Double-clicking a file hands it
// to whichever app registered its extension (open_file); writes go through Users::can_write.
#include <algorithm>
#include <ctime>
#include <filesystem>
#include <map>

#include "apps.hpp"
#include "core.hpp"
#include "lists.hpp"

namespace fs = std::filesystem;

namespace apps {

namespace {

std::map<std::string, Opener>& openers() { static std::map<std::string, Opener> m; return m; }

std::string ext_of(const std::string& name) {
    size_t d = name.find_last_of('.');
    return d == std::string::npos ? "" : dos::upper(name.substr(d + 1));
}

std::string join(const std::string& dir, const std::string& n) { return dir.back() == '\\' ? dir + n : dir + "\\" + n; }

ui::IconFn icon(const std::string& id) { return [id](dge::Canvas& c, dge::Rect r) { shell::draw_icon(c, id, r); }; }

std::string file_icon(const std::string& name) {
    std::string e = ext_of(name);
    if (e == "PNG" || e == "JPG" || e == "JPEG" || e == "BMP" || e == "GIF") return "image";
    if (e == "WAV" || e == "MP3" || e == "OGG") return "music";
    if (e == "ZIP" || e == "TAR" || e == "GZ") return "archive";
    return "text";
}

std::string mtime(const fs::path& p) {
    std::error_code ec;
    auto t = fs::last_write_time(p, ec);
    if (ec) return "";
    auto sys = std::chrono::time_point_cast<std::chrono::system_clock::duration>(
        t - fs::file_time_type::clock::now() + std::chrono::system_clock::now());
    std::time_t tt = std::chrono::system_clock::to_time_t(sys);
    char b[32];
    std::strftime(b, sizeof b, "%Y-%m-%d %H:%M", std::localtime(&tt));
    return b;
}

// Lazily loaded folder node: children are read from disk on first expand.
ui::TreeNodePtr folder_node(const std::string& dos, const std::string& label, const std::string& ic) {
    auto n = std::make_shared<ui::TreeNode>();
    n->text = label;
    n->key = dos;
    n->icon = icon(ic);
    n->load = [](ui::TreeNode& self) {
        auto real = dos::Drives::get().resolve(self.key);
        std::error_code ec;
        if (!real) return;
        std::vector<std::string> names;
        for (auto it = fs::directory_iterator(*real, ec); !ec && it != fs::directory_iterator(); it.increment(ec)) {
            std::string nm = it->path().filename().string();
            if (!nm.empty() && nm[0] != '.' && it->is_directory(ec)) names.push_back(nm);
        }
        std::sort(names.begin(), names.end(), [](auto& a, auto& b) { return dos::upper(a) < dos::upper(b); });
        for (auto& nm : names) self.children.push_back(folder_node(join(self.key, nm), nm, "folder"));
    };
    return n;
}

struct Explorer {
    shell::Shell* s;
    std::string dir;
    std::vector<std::string> back;
    std::shared_ptr<ui::TextBox> path;
    std::shared_ptr<ui::ListView> list;
    std::shared_ptr<ui::Label> status;

    void fail(const std::string& m) { status->text = m; status->invalidate(); }

    bool go(const std::string& d, bool remember = true) {
        auto real = dos::Drives::get().resolve(d);
        std::error_code ec;
        if (!real || !fs::is_directory(*real, ec)) { fail("Not a folder: " + d); return false; }
        std::string nd = dos::Drives::get().to_dos(*real);
        if (remember && !dir.empty() && nd != dir) back.push_back(dir);
        dir = nd;
        path->set_text(dir);
        refresh();
        return true;
    }

    void refresh() {
        auto real = dos::Drives::get().resolve(dir);
        std::error_code ec;
        std::vector<ui::ListView::Row> dirs, files;
        for (auto it = fs::directory_iterator(*real, ec); !ec && it != fs::directory_iterator(); it.increment(ec)) {
            std::string n = it->path().filename().string();
            if (n.empty() || n[0] == '.') continue;
            if (it->is_directory(ec)) dirs.push_back({{n, "", "Folder", mtime(it->path())}, icon("folder"), n});
            else files.push_back({{n, dos::human_size(it->file_size(ec)), ext_of(n).empty() ? "File" : ext_of(n) + " file",
                                   mtime(it->path())}, icon(file_icon(n)), n});
        }
        auto by_name = [](auto& a, auto& b) { return dos::upper(a.key) < dos::upper(b.key); };
        std::sort(dirs.begin(), dirs.end(), by_name);
        std::sort(files.begin(), files.end(), by_name);
        size_t nd = dirs.size(), nf = files.size();
        dirs.insert(dirs.end(), files.begin(), files.end());
        list->set_rows(std::move(dirs));
        fail(std::to_string(nd) + " folders, " + std::to_string(nf) + " files" +
             (dos::Users::get().can_write(join(dir, "x")) ? "" : "  (read-only for you)"));
    }

    std::string selected() const { int i = list->current(); return i < 0 ? "" : list->rows()[i].key; }

    void activate(const std::string& name) {
        std::string p = join(dir, name);
        auto real = dos::Drives::get().resolve(p);
        std::error_code ec;
        if (real && fs::is_directory(*real, ec)) { go(p); return; }
        if (!open_file(*s, p)) fail("No program is registered for ." + dos::lower(ext_of(name)) + " files.");
    }
};

}  // namespace

void register_opener(const std::vector<std::string>& exts, Opener fn) {
    for (auto& e : exts) openers()[dos::upper(e)] = fn;
}

bool open_file(shell::Shell& s, const std::string& dos_path) {
    auto it = openers().find(ext_of(dos_basename(dos_path)));
    if (it == openers().end()) return false;
    it->second(s, dos_path);
    return true;
}

wm::Window* open_explorer(shell::Shell& s, const std::string& start) {
    auto ex = std::make_shared<Explorer>();
    ex->s = &s;
    auto bar = std::make_shared<ui::Box>(false, 4, 4);
    auto b_back = bar->add<ui::Button>("Back");
    auto b_up = bar->add<ui::Button>("Up");
    ex->path = bar->add<ui::TextBox>();
    ex->path->stretch = 1;
    auto b_new = bar->add<ui::Button>("New folder");
    auto b_ren = bar->add<ui::Button>("Rename");
    auto b_del = bar->add<ui::Button>("Delete");
    for (auto b : {b_back, b_up, b_new, b_ren, b_del}) b->flat = true;

    auto tree = std::make_shared<ui::TreeView>();
    std::string home = dos::Users::get().home_dos();
    if (dos::Drives::get().resolve(home)) tree->roots.push_back(folder_node(home, "Home", "folder"));
    for (auto& [letter, real] : dos::Drives::get().roots)
        tree->roots.push_back(folder_node(std::string(1, letter) + ":\\", std::string(1, letter) + ": drive", "explorer"));
    tree->refresh();
    ex->list = std::make_shared<ui::ListView>();
    ex->list->columns = {{"Name", 220}, {"Size", 80, dge::Align::Right}, {"Type", 90}, {"Modified", 130}};
    auto split = std::make_shared<ui::Splitter>(tree, ex->list, false, 180);
    auto body = std::make_shared<ui::Box>(true, 0, 0);
    body->add_child(bar);
    split->stretch = 1;
    body->add_child(split);
    auto f = make_frame(nullptr, body, true);
    ex->status = f.status;

    Explorer* e = ex.get();
    wm::WindowManager* m = &s.wm();
    tree->on_select = [ex](ui::TreeNode& n) { ex->go(n.key); };
    ex->list->on_activate = [ex, m](int i) {
        if (i < 0) return;
        std::string n = ex->list->rows()[i].key;
        m->post([ex, n] { ex->activate(n); });
    };
    ex->path->on_enter = [ex](const std::string& t) { ex->go(t); };
    b_back->on_click = [ex] {
        if (ex->back.empty()) return;
        std::string d = ex->back.back();
        ex->back.pop_back();
        ex->go(d, false);
    };
    b_up->on_click = [ex] { ex->go(dos_dirname(ex->dir)); };
    // Every write checks the account first so the message is clear rather than a raw errno.
    auto writable = [ex](const std::string& p) {
        if (dos::Users::get().can_write(p)) return true;
        ex->fail("Access denied: " + p + " is a system folder (administrators only).");
        return false;
    };
    b_new->on_click = [ex, writable, sp = &s] {
        input_box(*sp, "New folder", "Folder name:", "New Folder", [ex, writable](const std::string& n) {
            std::string p = join(ex->dir, n);
            std::error_code ec;
            if (n.empty() || !writable(p)) return;
            auto real = dos::Drives::get().resolve(p);
            if (!real || !fs::create_directory(*real, ec)) return ex->fail("Could not create " + p + (ec ? ": " + ec.message() : ""));
            ex->refresh();
        });
    };
    b_ren->on_click = [ex, writable, sp = &s] {
        std::string old = ex->selected();
        if (old.empty()) return ex->fail("Select an item to rename.");
        input_box(*sp, "Rename", "New name:", old, [ex, writable, old](const std::string& n) {
            std::string from = join(ex->dir, old), to = join(ex->dir, n);
            if (n.empty() || n == old || !writable(from) || !writable(to)) return;
            auto rf = dos::Drives::get().resolve(from), rt = dos::Drives::get().resolve(to);
            std::error_code ec;
            if (!rf || !rt || fs::exists(*rt, ec)) return ex->fail("Cannot rename to " + n);
            fs::rename(*rf, *rt, ec);
            if (ec) return ex->fail(ec.message());
            ex->refresh();
        });
    };
    b_del->on_click = [ex, writable, sp = &s] {
        std::string n = ex->selected();
        if (n.empty()) return ex->fail("Select an item to delete.");
        std::string p = join(ex->dir, n);
        if (!writable(p)) return;
        confirm_box(*sp, "Delete", "Permanently delete " + p + "? There is no Recycle Bin.", [ex, p](bool yes) {
            auto real = dos::Drives::get().resolve(p);
            std::error_code ec;
            if (!yes || !real) return;
            fs::remove_all(*real, ec);
            if (ec) return ex->fail(ec.message());
            ex->refresh();
        });
    };
    wm::Window* w = open_window(s, "explorer", "Explorer", f.root, 720, 460);
    if (!e->go(start.empty() ? (dos::Drives::get().resolve(home) ? home : "C:\\") : start)) e->go("C:\\");
    return w;
}

void add_explorer(shell::Shell& s) {
    s.add_app({"explorer", "Explorer", "explorer", "Accessories", "Browse and manage files on C:, D: and E:",
               [&s] { open_explorer(s); }, {"files", "folders", "drives", "computer", "documents", "browse"}});
    register_opener({"TXT", "BAT", "INI", "MD", "LOG", "CFG", "CSV", "JSON", "XML", "HTML", "CPP", "H", "PY", "SH"},
                    [](shell::Shell& sh, const std::string& p) { open_notepad(sh, p); });
}

}  // namespace apps
