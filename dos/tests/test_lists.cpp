#include "t.hpp"
#include "lists.hpp"
#include "menu.hpp"

using namespace ui;
using T = Event::Type;

namespace {
struct Host2 : Host {
    Widget* f = nullptr;
    Widget* cap = nullptr;
    std::string clip;
    std::vector<WidgetPtr> popups;
    void invalidate() override {}
    void set_focus(Widget* w) override {
        if (f == w) return;
        if (f) f->on_focus(false);
        f = w;
        if (f) f->on_focus(true);
    }
    Widget* focus() const override { return f; }
    void capture(Widget* w) override { cap = w; }
    void popup(WidgetPtr w, int, int) override { w->set_host(this); popups.push_back(w); }
    void close_popup() override { popups.clear(); }
    void clipboard_set(const std::string& s) override { clip = s; }
    std::string clipboard_get() override { return clip; }
    int screen_x() const override { return 0; }
    int screen_y() const override { return 0; }
};

Event mouse(T t, int x, int y, int clicks = 1) {
    Event e;
    e.type = t; e.x = x; e.y = y; e.button = 1; e.clicks = clicks;
    return e;
}
Event key(Key k, int mods = 0, char ch = 0) {
    Event e;
    e.type = T::KeyDown; e.key = k; e.mods = mods; e.ch = ch;
    return e;
}
ListView::Row row(std::string a, std::string b) { return {{a, b}, nullptr, a}; }
}  // namespace

TEST(ui_listview_numeric_sort_and_keyed_selection) {
    Host2 h;
    ListView lv;
    lv.set_host(&h);
    lv.rect = {0, 0, 300, 200};
    lv.columns = {{"Name"}, {"Size"}};
    lv.set_rows({row("a", "10 KB"), row("b", "9 KB"), row("c", "100 KB")});
    lv.sort_by(1, false);
    CHECK(lv.rows()[0].key == "b");
    CHECK(lv.rows()[2].key == "c");
    lv.select(2);  // "c"
    lv.set_rows({row("c", "100 KB"), row("d", "1 KB"), row("a", "10 KB")});  // re-sorted on refresh
    CHECK(lv.rows()[lv.current()].key == "c");
    CHECK_EQ(int(lv.selected().size()), 1);
    lv.sort_by(0, true);
    CHECK(lv.rows()[0].key == "d");
}

TEST(ui_listview_multi_select) {
    Host2 h;
    ListView lv;
    lv.set_host(&h);
    lv.rect = {0, 0, 300, 200};
    lv.multi = true;
    lv.set_rows({row("a", ""), row("b", ""), row("c", ""), row("d", "")});
    const int rh = theme().row_h, hh = rh + 2;
    lv.on_mouse(mouse(T::MouseDown, 20, hh + rh / 2));  // row 0
    Event sh = mouse(T::MouseDown, 20, hh + 2 * rh + rh / 2);
    sh.mods = dge::ModShift;
    lv.on_mouse(sh);  // rows 0..2
    CHECK_EQ(int(lv.selected().size()), 3);
    lv.on_key(key(Key::Char, dge::ModCtrl, 'a'));
    CHECK_EQ(int(lv.selected().size()), 4);
    int activated = -1;
    lv.on_activate = [&](int r) { activated = r; };
    lv.on_mouse(mouse(T::MouseDown, 20, hh + rh + rh / 2, 2));
    CHECK_EQ(activated, 1);
}

TEST(ui_treeview_lazy_load_and_parent_jump) {
    Host2 h;
    TreeView tv;
    tv.set_host(&h);
    tv.rect = {0, 0, 200, 300};
    auto root = std::make_shared<TreeNode>();
    root->text = "C:";
    int loads = 0;
    root->load = [&](TreeNode& n) {
        loads++;
        for (const char* s : {"DOCS", "FREECAS"}) {
            auto c = std::make_shared<TreeNode>();
            c->text = s;
            n.children.push_back(c);
        }
    };
    tv.roots = {root};
    tv.refresh();
    CHECK(root->has_children());
    tv.on_key(key(Key::Down));  // selects first row
    CHECK(tv.current() == root.get());
    tv.on_key(key(Key::Right));  // expands, loading once
    CHECK(root->expanded);
    tv.on_key(key(Key::Right));  // moves to first child
    CHECK(tv.current() == root->children[0].get());
    tv.on_key(key(Key::Down));
    CHECK(tv.current()->text == "FREECAS");
    tv.on_key(key(Key::Left));  // jump to parent
    CHECK(tv.current() == root.get());
    tv.on_key(key(Key::Left));  // collapse
    CHECK(!root->expanded);
    tv.toggle(*root);
    CHECK_EQ(loads, 1);
}

TEST(ui_tabbar_change_and_close) {
    TabBar tb;
    tb.rect = {0, 0, 400, 30};
    tb.tabs = {"One", "Two"};
    tb.closable = true;
    int changed = -1, closed = -1;
    tb.on_change = [&](int i) { changed = i; };
    tb.on_close = [&](int i) { closed = i; };
    int x2 = 4 + ui_font().measure("One") + 28 + 18 + 2;  // second tab's left edge
    tb.on_mouse(mouse(T::MouseDown, x2 + 6, 15));
    CHECK_EQ(changed, 1);
    CHECK_EQ(tb.current, 1);
    Event mid = mouse(T::MouseDown, 10, 15);
    mid.button = 2;
    tb.on_mouse(mid);
    CHECK_EQ(closed, 0);
}

TEST(ui_splitter_clamps_and_drags) {
    Host2 h;
    auto a = std::make_shared<Spacer>(), b = std::make_shared<Spacer>();
    Splitter sp(a, b, false, 10);
    sp.set_host(&h);
    sp.rect = {0, 0, 400, 100};
    sp.layout();
    CHECK_EQ(sp.pos, 60);  // min_size
    CHECK_EQ(b->rect.x, 65);
    sp.on_mouse(mouse(T::MouseDown, 62, 50));
    sp.on_mouse(mouse(T::MouseMove, 152, 50));
    CHECK_EQ(sp.pos, 150);
    CHECK_EQ(a->rect.w, 150);
    sp.on_mouse(mouse(T::MouseUp, 152, 50));
    CHECK(h.cap == nullptr);
}

TEST(ui_scrollview_offsets_content) {
    auto content = std::make_shared<Custom>();
    content->pref_h = 1000;
    ScrollView sv(content);
    sv.rect = {0, 0, 200, 100};
    sv.layout();
    CHECK_EQ(content->rect.w, 188);  // bar visible
    sv.scroll_to(300);
    CHECK_EQ(content->rect.y, -300);
    sv.scroll_to(5000);
    CHECK_EQ(content->rect.y, -900);  // clamped to total - page
}

TEST(ui_menu_keyboard_and_submenu) {
    Host2 h;
    Box root;
    root.set_host(&h);
    int ran = 0;
    std::vector<MenuItem> items{item("Open", [&] { ran = 1; }, "Ctrl+O"), MenuItem::sep(),
                                MenuItem::sub("Recent", {item("a.txt", [&] { ran = 2; })}), item("Off", nullptr)};
    items[3].enabled = false;
    auto m = Menu::show(root, items, 10, 10);
    CHECK_EQ(int(h.popups.size()), 1);
    m->on_key(key(Key::Down));
    CHECK_EQ(m->current, 0);
    m->on_key(key(Key::Down));  // skips separator
    CHECK_EQ(m->current, 2);
    m->on_key(key(Key::Down));  // skips disabled, wraps
    CHECK_EQ(m->current, 0);
    m->on_key(key(Key::Up));
    m->on_key(key(Key::Right));  // opens submenu
    CHECK_EQ(int(h.popups.size()), 2);
    auto sub = std::static_pointer_cast<Menu>(h.popups[1]);
    sub->on_key(key(Key::Down));
    sub->on_key(key(Key::Enter));
    CHECK_EQ(ran, 2);
    CHECK(h.popups.empty());
}
