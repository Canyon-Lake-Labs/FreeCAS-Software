// Shell tests: app search and recents, the taskbar reservation, start menu keys, toasts, auto-hide.
#include "core.hpp"
#include "shell.hpp"
#include "t.hpp"

using T = dge::Event::Type;

std::string test_root();  // test_core.cpp: isolates the registry in a temp drive

namespace {
dge::Event ev(T t, int x = 0, int y = 0) {
    dge::Event e;
    e.type = t; e.x = x; e.y = y; e.button = 1; e.clicks = 1;
    return e;
}
dge::Event key(dge::Key k, int mods = 0) {
    dge::Event e = ev(T::KeyDown);
    e.key = k; e.mods = mods;
    return e;
}
void add_apps(shell::Shell& s, int& launched) {
    for (const char* id : {"notepad", "paint", "calc", "terminal"}) {
        shell::AppInfo a;
        a.id = id; a.name = id; a.name[0] = char(a.name[0] - 32);
        a.launch = [&launched] { launched++; };
        if (a.id == "calc") a.keywords = {"math"};
        s.add_app(a);
    }
}
}  // namespace

TEST(shell_search_and_recent) {
    test_root();
    wm::WindowManager m(800, 600);
    shell::Shell s(m);
    int launched = 0;
    add_apps(s, launched);
    auto hits = s.search("pa");
    CHECK(!hits.empty());
    CHECK_EQ(hits[0]->id, std::string("paint"));
    hits = s.search("math");
    CHECK(hits.size() == 1 && hits[0]->id == "calc");
    CHECK(s.launch("calc"));
    CHECK(!s.launch("nope"));
    CHECK_EQ(launched, 1);
    CHECK_EQ(s.recent().at(0), std::string("calc"));
}

TEST(shell_build_reserves_taskbar_and_toggles_start) {
    test_root();
    dos::Registry::get().set("Shell\\AutoHide", false);
    wm::WindowManager m(800, 600);
    shell::Shell s(m);
    int launched = 0;
    add_apps(s, launched);
    s.build();
    int th = ui::theme().taskbar_h;
    CHECK_EQ(m.reserved_bottom, th);
    CHECK_EQ(s.taskbar()->frame.y, 600 - th);
    m.dispatch(key(dge::Key::Super));
    CHECK(m.has_popup());
    m.dispatch(key(dge::Key::Super));
    CHECK(!m.has_popup());
    // Orb click opens; a second click on the orb closes rather than reopening.
    int oy = 600 - th / 2;
    m.dispatch(ev(T::MouseDown, 20, oy)); m.dispatch(ev(T::MouseUp, 20, oy));
    CHECK(m.has_popup());
    m.dispatch(ev(T::MouseDown, 20, oy)); m.dispatch(ev(T::MouseUp, 20, oy));
    CHECK(!m.has_popup());
}

TEST(shell_start_search_enter_launches) {
    test_root();
    wm::WindowManager m(800, 600);
    shell::Shell s(m);
    int launched = 0;
    add_apps(s, launched);
    s.build();
    s.toggle_start();
    dge::Event t = ev(T::Text);
    t.text = "term";
    m.dispatch(t);
    m.dispatch(key(dge::Key::Enter));
    CHECK_EQ(launched, 1);
    CHECK_EQ(s.recent().at(0), std::string("terminal"));
    CHECK(!m.has_popup());
}

TEST(shell_toasts_expire_and_cap) {
    test_root();
    wm::WindowManager m(800, 600);
    shell::Shell s(m);
    s.build();
    s.tick(1000);
    for (int i = 0; i < 6; i++) s.notify("Title", "Body", i % 4, 3000);
    CHECK_EQ(s.toast_count(), 4);
    s.tick(2000);
    CHECK_EQ(s.toast_count(), 4);
    s.tick(4100);
    CHECK_EQ(s.toast_count(), 0);
}

TEST(shell_auto_hide) {
    test_root();
    wm::WindowManager m(800, 600);
    shell::Shell s(m);
    s.build();
    s.set_auto_hide(true);
    CHECK_EQ(m.reserved_bottom, 0);
    m.dispatch(ev(T::MouseMove, 400, 300));
    for (double t = 0; t < 1000; t += 100) s.tick(t);
    CHECK(s.taskbar_hidden());
    m.dispatch(ev(T::MouseMove, 400, 599));
    s.tick(1100);
    CHECK(!s.taskbar_hidden());
    s.set_auto_hide(false);
    CHECK(!s.taskbar_hidden());
    CHECK_EQ(m.reserved_bottom, ui::theme().taskbar_h);
}
