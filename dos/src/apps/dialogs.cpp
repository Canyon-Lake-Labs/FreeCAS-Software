// Message, confirm and input dialogs: small fixed-size windows with a button row. Not modal: the
// owner window keeps receiving input while a dialog is open.
#include <memory>

#include "apps.hpp"

namespace apps {

namespace {

struct Choice {
    std::string text;
    std::function<void()> fn;
};

// Builds and opens the dialog. `body` sits above a right-aligned button row. Every way out (a
// button, the close box) runs exactly one callback; the close box runs `cancel`.
wm::Window* dialog(shell::Shell& s, const std::string& title, WidgetPtr body, std::vector<Choice> choices,
                   std::function<void()> cancel, int w, int h) {
    wm::WindowManager& m = s.wm();
    auto done = std::make_shared<bool>(false);
    auto root = std::make_shared<ui::Box>(true, 10, 12);
    body->stretch = 1;
    root->add_child(body);
    auto row = root->add<ui::Box>(false, 8, 0);
    row->add<ui::Spacer>();
    auto win_id = std::make_shared<int>(0);
    for (auto& c : choices) {
        auto fn = c.fn;
        auto b = row->add<ui::Button>(c.text, [&m, done, win_id, fn] {
            if (*done) return;
            *done = true;
            m.post([&m, win_id, fn] {  // close after the click handler has returned
                if (wm::Window* x = m.find(*win_id)) m.close(x);
                if (fn) fn();
            });
        });
        b->pref_w = 84;
    }
    wm::Window* win = m.create(title, root, w, h);
    *win_id = win->id;
    win->app = "dialog";
    win->icon = "info";
    win->resizable = win->maximizable = win->minimizable = false;
    win->on_close = [done, cancel] {
        if (!*done) { *done = true; if (cancel) cancel(); }
        return true;
    };
    return win;
}

std::shared_ptr<ui::Label> wrapped(const std::string& text) {
    auto l = std::make_shared<ui::Label>(text);
    l->wrap = true;
    return l;
}

}  // namespace

void message_box(shell::Shell& s, const std::string& title, const std::string& text, std::function<void()> done) {
    dialog(s, title, wrapped(text), {{"OK", done}}, done, 360, 130);
}

void confirm_box(shell::Shell& s, const std::string& title, const std::string& text, std::function<void(bool)> done) {
    auto yes = [done] { if (done) done(true); };
    auto no = [done] { if (done) done(false); };
    dialog(s, title, wrapped(text), {{"Yes", yes}, {"No", no}}, no, 360, 130);
}

void input_box(shell::Shell& s, const std::string& title, const std::string& prompt, const std::string& initial,
               std::function<void(const std::string&)> ok, bool password) {
    auto body = std::make_shared<ui::Box>(true, 6, 0);
    body->add<ui::Label>(prompt);
    auto box = body->add<ui::TextBox>(initial);
    box->password = password;
    box->select_all();
    body->add<ui::Spacer>();
    std::weak_ptr<ui::TextBox> wb = box;
    auto accept = [wb, ok] { if (auto b = wb.lock(); b && ok) ok(b->text()); };
    wm::Window* win = dialog(s, title, body, {{"OK", accept}, {"Cancel", nullptr}}, nullptr, 360, 120);
    // Enter in the field presses OK: find that button (first in the row) and click it.
    auto& row = win->root()->children().back();
    std::weak_ptr<ui::Widget> okw = row->children()[1];
    box->on_enter = [okw](const std::string&) {
        if (auto b = std::dynamic_pointer_cast<ui::Button>(okw.lock()); b && b->on_click) b->on_click();
    };
    win->set_focus(box.get());
}

}  // namespace apps
