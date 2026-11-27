// Notepad: a plain-text editor over a TextArea. Open/Save go through the file dialog and the
// DOS-path helpers (so user permissions apply); closing with unsaved changes asks first.
#include <memory>

#include "apps.hpp"
#include "core.hpp"
#include "menu.hpp"
#include "textarea.hpp"

namespace apps {

namespace {

struct Pad {
    shell::Shell* s;
    int win = 0;
    std::string path;      // DOS path, empty for an untitled document
    std::string needle;    // last Find text
    bool closing_ok = false;
    std::shared_ptr<ui::TextArea> area;
    std::shared_ptr<ui::Label> status;

    wm::Window* window() const { return s->wm().find(win); }
    void retitle() {
        if (wm::Window* w = window()) {
            w->title = (area->modified ? "*" : "") + (path.empty() ? std::string("Untitled") : dos_basename(path)) + " - Notepad";
            s->wm().damage(w->frame);  // repaint the title bar
            if (s->wm().on_windows_changed) s->wm().on_windows_changed();
        }
    }
    void show_caret() {
        ui::TextPos p = area->caret();
        status->text = "Ln " + std::to_string(p.line + 1) + ", Col " + std::to_string(p.col + 1) + "   " +
                       std::to_string(area->line_count()) + " lines";
        status->invalidate();
    }
    void load(const std::string& p) {
        std::string data, err;
        if (!load_dos_file(p, data, &err)) { message_box(*s, "Notepad", err); return; }
        area->set_text(data);
        path = p;
        retitle();
        show_caret();
    }
    // Writes to `p`; on success runs `then`. Errors (access denied, bad path) show a message.
    void write(const std::string& p, std::function<void()> then = {}) {
        std::string err;
        if (!save_dos_file(p, area->text(), &err)) { message_box(*s, "Notepad", err); return; }
        path = p;
        area->modified = false;
        retitle();
        if (then) then();
    }
    void save_as(std::function<void()> then = {}) {
        std::weak_ptr<Pad> self = shared();
        file_dialog(*s, true, path.empty() ? dos::Users::get().home_dos() : dos_dirname(path),
                    [self, then](const std::string& p) { if (auto d = self.lock()) d->write(p, then); });
    }
    void save(std::function<void()> then = {}) { path.empty() ? save_as(then) : write(path, then); }
    // Runs `fn` once the document may be discarded: immediately if unmodified, else after asking.
    void when_discardable(std::function<void()> fn) {
        if (!area->modified) { fn(); return; }
        std::weak_ptr<Pad> self = shared();
        confirm_box(*s, "Notepad", "Save changes to " + (path.empty() ? std::string("Untitled") : dos_basename(path)) + "?",
                    [self, fn](bool yes) {
                        auto d = self.lock();
                        if (!d) return;
                        if (yes) d->save(fn); else fn();
                    });
    }
    void close_now() {
        closing_ok = true;
        if (wm::Window* w = window()) s->wm().close(w);
    }
    std::shared_ptr<Pad> shared() { return self_.lock(); }
    std::weak_ptr<Pad> self_;
};

}  // namespace

wm::Window* open_notepad(shell::Shell& s, const std::string& dos_path) {
    auto d = std::make_shared<Pad>();
    d->self_ = d;
    d->s = &s;
    d->area = std::make_shared<ui::TextArea>();
    std::weak_ptr<Pad> w = d;
    auto with = [w](void (*fn)(Pad&)) { return [w, fn] { if (auto p = w.lock()) fn(*p); }; };

    auto bar = std::make_shared<ui::MenuBar>();
    bar->menus = {
        {"File", {ui::item("New", with([](Pad& p) { p.when_discardable([&p] { p.area->set_text(""); p.path.clear(); p.retitle(); }); }), "Ctrl+N"),
                  ui::item("Open...", with([](Pad& p) {
                      p.when_discardable([&p] {
                          std::weak_ptr<Pad> self = p.shared();
                          file_dialog(*p.s, false, p.path.empty() ? dos::Users::get().home_dos() : dos_dirname(p.path),
                                      [self](const std::string& f) { if (auto q = self.lock()) q->load(f); });
                      });
                  }), "Ctrl+O"),
                  ui::item("Save", with([](Pad& p) { p.save(); }), "Ctrl+S"),
                  ui::item("Save As...", with([](Pad& p) { p.save_as(); })), ui::MenuItem::sep(),
                  ui::item("Exit", with([](Pad& p) {
                      std::weak_ptr<Pad> self = p.shared();
                      p.s->wm().post([self] { if (auto q = self.lock()) if (wm::Window* x = q->window()) q->s->wm().close(x); });
                  }))}},
        {"Edit", {ui::item("Undo", with([](Pad& p) { p.area->undo(); }), "Ctrl+Z"), ui::MenuItem::sep(),
                  ui::item("Select All", with([](Pad& p) { p.area->select_all(); }), "Ctrl+A")}},
        {"Search", {ui::item("Find...", with([](Pad& p) {
                        std::weak_ptr<Pad> self = p.shared();
                        input_box(*p.s, "Find", "Find what:", p.needle, [self](const std::string& t) {
                            auto q = self.lock();
                            if (!q || t.empty()) return;
                            q->needle = t;
                            if (!q->area->find(t)) message_box(*q->s, "Notepad", "Cannot find \"" + t + "\"");
                        });
                    }), "Ctrl+F"),
                    ui::item("Find Next", with([](Pad& p) { if (!p.needle.empty()) p.area->find(p.needle); }), "F3"),
                    ui::item("Replace All...", with([](Pad& p) {
                        std::weak_ptr<Pad> self = p.shared();
                        input_box(*p.s, "Replace", "Find what:", p.needle, [self](const std::string& t) {
                            auto q = self.lock();
                            if (!q || t.empty()) return;
                            q->needle = t;
                            input_box(*q->s, "Replace", "Replace with:", "", [self, t](const std::string& r) {
                                auto z = self.lock();
                                if (!z) return;
                                z->status->text = std::to_string(z->area->replace_all(t, r)) + " replaced";
                                z->status->invalidate();
                            });
                        });
                    }))}}};

    Frame f = make_frame(bar, d->area, true);
    d->status = f.status;
    f.root->keys = [w, bar](const dge::Event& e) {
        if (e.type != dge::Event::Type::KeyDown) return false;
        auto p = w.lock();
        if (!p) return false;
        if (e.key == dge::Key::F3) { if (!p->needle.empty()) p->area->find(p->needle); return true; }
        if (!(e.mods & dge::ModCtrl) || e.key != dge::Key::Char) return false;
        const char* keys = "nosf";  // File: New, Open, Save; Search: Find
        int menu[] = {0, 0, 0, 2}, idx[] = {0, 1, 2, 0};
        for (int i = 0; keys[i]; ++i)
            if (e.ch == char32_t(keys[i])) { bar->menus[menu[i]].items[idx[i]].action(); return true; }
        return false;
    };
    d->area->on_change = [w] { if (auto p = w.lock()) { p->retitle(); p->show_caret(); } };

    wm::Window* win = open_window(s, "notepad", "Untitled - Notepad", f.root, 620, 420);
    d->win = win->id;
    win->on_close = [d] {  // the window owns the Pad; dialogs hold weak refs
        if (d->closing_ok || !d->area->modified) return true;
        std::weak_ptr<Pad> self = d;
        d->when_discardable([self] { if (auto p = self.lock()) p->close_now(); });
        return false;
    };
    win->set_focus(d->area.get());
    if (!dos_path.empty()) d->load(dos_path);
    d->show_caret();
    return win;
}

void add_notepad(shell::Shell& s) {
    s.add_app({"notepad", "Notepad", "notepad", "Accessories", "Edit plain text files",
               [&s] { open_notepad(s); }, {"text", "editor", "txt"}});
}

}  // namespace apps
