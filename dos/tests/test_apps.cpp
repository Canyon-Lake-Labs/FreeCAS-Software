#include <filesystem>
// App tests: the calculator engine, windows tied to task-table entries, dialogs closing from
// their own buttons, and Notepad's unsaved-changes veto.
#include "apps.hpp"
#include "calc_engine.hpp"
#include "core.hpp"
#include "lists.hpp"
#include "textarea.hpp"
#include "t.hpp"

using T = dge::Event::Type;

std::string test_root();  // test_core.cpp

namespace {
std::string calc(std::initializer_list<const char*> keys) {
    apps::CalcEngine e;
    for (const char* k : keys) e.key(k);
    return e.display();
}
void settle(wm::WindowManager& m) {
    static double t = 1000;
    for (int i = 0; i < 30; i++) m.tick(t += 50);
}
wm::Window* by_app(wm::WindowManager& m, const std::string& app) {
    for (auto& w : m.windows())
        if (w->app == app) return w.get();
    return nullptr;
}
int count_app(wm::WindowManager& m, const std::string& app) {
    int n = 0;
    for (auto& w : m.windows()) n += w->app == app;
    return n;
}
template <class W> W* find_widget(ui::Widget* w, const std::function<bool(W&)>& ok) {
    if (auto* x = dynamic_cast<W*>(w))
        if (ok(*x)) return x;
    for (auto& c : w->children())
        if (W* r = find_widget<W>(c.get(), ok)) return r;
    return nullptr;
}
ui::Button* button(wm::Window* w, const std::string& text) {
    return find_widget<ui::Button>(w->root().get(), [&](ui::Button& b) { return b.text == text; });
}
bool has_pid_named(const std::string& name) {
    for (const dos::Proc& p : dos::Processes::get().list())
        if (p.name == name) return true;
    return false;
}
}  // namespace

TEST(calc_engine_sequences) {
    CHECK_EQ(calc({"2", "+", "3", "*", "4", "="}), std::string("20"));  // immediate execution
    CHECK_EQ(calc({"2", "+", "*", "3", "="}), std::string("6"));        // second operator replaces
    CHECK_EQ(calc({"1", "/", "0", "="}), std::string("Cannot divide by zero"));
    CHECK_EQ(calc({"1", "/", "0", "=", "5"}), std::string("Cannot divide by zero"));  // locked until C
    CHECK_EQ(calc({"1", "/", "0", "=", "C", "5"}), std::string("5"));
    CHECK_EQ(calc({"9", "sqrt"}), std::string("3"));
    CHECK_EQ(calc({"4", "1/x"}), std::string("0.25"));
    CHECK_EQ(calc({"2", "0", "0", "+", "1", "0", "%"}), std::string("20"));
    CHECK_EQ(calc({"1", "2", "3", "BS"}), std::string("12"));
    CHECK_EQ(calc({".", "5", ".", "1"}), std::string("0.51"));
    CHECK_EQ(calc({"7", "+-"}), std::string("-7"));
    CHECK_EQ(calc({"0", "+-"}), std::string("0"));
    CHECK_EQ(calc({"5", "M+", "C", "MR", "+", "1", "="}), std::string("6"));  // memory survives C
}

TEST(app_window_is_a_task_and_kill_closes_it) {
    test_root();
    wm::WindowManager m(1024, 768);
    shell::Shell s(m);
    apps::register_apps(s);
    CHECK(s.launch("calc"));
    wm::Window* w = by_app(m, "calc");
    CHECK(w != nullptr);
    CHECK(has_pid_named("Calculator"));
    // Keys reach the root shortcut handler even though nothing has focus.
    dge::Event e;
    e.type = T::KeyDown; e.key = dge::Key::Char; e.ch = U'7';
    m.dispatch(e);
    auto* disp = find_widget<ui::Label>(w->root().get(), [](ui::Label& l) { return l.text == "7"; });
    CHECK(disp != nullptr);
    std::string err;
    CHECK(dos::Processes::get().kill("Calculator", &err) > 0);
    CHECK(by_app(m, "calc") == nullptr);
    CHECK(!has_pid_named("Calculator"));
    // Closing normally also ends the task.
    s.launch("calc");
    m.close(by_app(m, "calc"));
    settle(m);
    CHECK(!has_pid_named("Calculator"));
}

TEST(dialog_button_closes_dialog) {
    test_root();
    wm::WindowManager m(1024, 768);
    shell::Shell s(m);
    bool done = false;
    apps::message_box(s, "T", "hello", [&] { done = true; });
    wm::Window* d = by_app(m, "dialog");
    CHECK(d != nullptr);
    button(d, "OK")->on_click();
    settle(m);
    CHECK(done);
    CHECK_EQ(count_app(m, "dialog"), 0);
}

TEST(notepad_asks_before_discarding) {
    test_root();
    wm::WindowManager m(1024, 768);
    shell::Shell s(m);
    apps::register_apps(s);
    wm::Window* w = apps::open_notepad(s);
    auto* area = dynamic_cast<ui::TextArea*>(w->focus());
    CHECK(area != nullptr);
    area->insert("draft");
    CHECK(area->modified);
    CHECK(w->title.find('*') == 0);
    m.close(w);
    settle(m);
    CHECK(by_app(m, "notepad") != nullptr);  // vetoed
    wm::Window* q = by_app(m, "dialog");
    CHECK(q != nullptr);
    button(q, "No")->on_click();  // discard
    settle(m);
    CHECK(by_app(m, "notepad") == nullptr);
    CHECK_EQ(count_app(m, "dialog"), 0);
}

TEST(system_tools_open) {
    test_root();
    wm::WindowManager m(1024, 768);
    shell::Shell s(m);
    apps::register_apps(s);
    for (const char* id : {"sysinfo", "settings", "control"}) {
        CHECK(s.launch(id));
        settle(m);
        CHECK(by_app(m, id) != nullptr);
    }
    CHECK(has_pid_named("System Information"));
    // The sysinfo detail pane is filled for the first section on open.
    wm::Window* si = by_app(m, "sysinfo");
    auto* os = find_widget<ui::ListView>(si->root().get(), [](ui::ListView& l) {
        return !l.rows().empty() && l.rows()[0].key == "Operating system";
    });
    CHECK(os != nullptr);
}

TEST(settings_theme_applies_and_persists) {
    test_root();
    wm::WindowManager m(1024, 768);
    shell::Shell s(m);
    apps::register_apps(s);
    CHECK(s.launch("settings"));
    settle(m);
    wm::Window* w = by_app(m, "settings");
    auto* themes = find_widget<ui::ListView>(w->root().get(), [](ui::ListView& l) {
        return !l.rows().empty() && l.rows()[0].key == "aero";
    });
    CHECK(themes != nullptr);
    themes->select(2);  // dark
    CHECK_EQ(ui::theme().id, std::string("dark"));
    CHECK_EQ(dos::Registry::get().str("Desktop\\Theme"), std::string("dark"));
    themes->select(0);
    CHECK_EQ(ui::theme().id, std::string("aero"));
}

TEST(control_panel_skips_missing_apps) {
    test_root();
    wm::WindowManager m(1024, 768);
    shell::Shell s(m);
    apps::register_apps(s);
    CHECK(s.launch("control"));
    settle(m);
    wm::Window* w = by_app(m, "control");
    auto* list = find_widget<ui::ListView>(w->root().get(), [](ui::ListView&) { return true; });
    CHECK(list != nullptr);
    for (const auto& r : list->rows()) CHECK(r.key != "Help and Support" || s.app("help"));
    int before = count_app(m, "settings");
    list->on_activate(0);  // Appearance -> settings
    settle(m);
    CHECK_EQ(count_app(m, "settings"), before + 1);
}

TEST(help_opens_with_first_topic_and_is_in_control_panel) {
    test_root();
    wm::WindowManager m(1024, 768);
    shell::Shell s(m);
    apps::register_apps(s);
    CHECK(s.launch("help"));
    settle(m);
    wm::Window* w = by_app(m, "help");
    CHECK(w != nullptr);
    auto* page = find_widget<ui::TextArea>(w->root().get(), [](ui::TextArea&) { return true; });
    CHECK(page != nullptr && page->read_only);
    CHECK(page->text().rfind("Getting started", 0) == 0);
    CHECK(s.launch("control"));
    settle(m);
    auto* list = find_widget<ui::ListView>(by_app(m, "control")->root().get(), [](ui::ListView&) { return true; });
    bool listed = false;
    for (const auto& r : list->rows()) listed = listed || r.key == "Help and Support";
    CHECK(listed);
}

TEST(explorer_lists_navigates_and_opens_text) {
    std::string root = test_root();
    wm::WindowManager m(1024, 768);
    shell::Shell s(m);
    apps::register_apps(s);
    std::filesystem::create_directories(root + "/drive/XPL");
    CHECK(apps::save_dos_file("C:\\XPL\\NOTE.TXT", "hi"));
    wm::Window* w = apps::open_explorer(s, "C:\\XPL");
    CHECK(w != nullptr);
    auto* list = find_widget<ui::ListView>(w->root().get(), [](ui::ListView& l) { return l.columns.size() == 4; });
    CHECK(list != nullptr);
    CHECK_EQ(int(list->rows().size()), 1);
    CHECK_EQ(list->rows()[0].key, std::string("NOTE.TXT"));
    list->on_activate(0);
    settle(m);
    CHECK(by_app(m, "notepad") != nullptr);
    CHECK(!apps::open_file(s, "C:\\XPL\\X.UNKNOWNEXT"));
}
