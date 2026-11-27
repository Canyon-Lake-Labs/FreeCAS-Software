#include "t.hpp"
#include "widget.hpp"

using namespace ui;

namespace {
struct FakeHost : Host {
    int invalidations = 0;
    Widget* f = nullptr;
    Widget* cap = nullptr;
    std::string clip;
    void invalidate() override { invalidations++; }
    void set_focus(Widget* w) override { f = w; }
    Widget* focus() const override { return f; }
    void capture(Widget* w) override { cap = w; }
    void popup(WidgetPtr, int, int) override {}
    void close_popup() override {}
    void clipboard_set(const std::string& s) override { clip = s; }
    std::string clipboard_get() override { return clip; }
    int screen_x() const override { return 100; }
    int screen_y() const override { return 50; }
};
}  // namespace

TEST(ui_box_layout_stretch) {
    Box root(true, 4, 10);
    root.rect = {0, 0, 200, 300};
    auto a = root.add<Widget>(); a->pref_h = 30;
    auto b = root.add<Spacer>(1);
    auto c = root.add<Widget>(); c->pref_h = 20;
    auto d = root.add<Spacer>(3);
    root.layout_tree();
    CHECK_EQ(a->rect.y, 10);
    CHECK_EQ(a->rect.w, 180);
    // 300 - 20 margin - 3*4 spacing - 50 fixed = 218 extra, split 1:3
    CHECK_EQ(b->rect.h + d->rect.h, 218);
    CHECK_EQ(b->rect.h, 54);
    CHECK_EQ(c->rect.y, b->rect.y + b->rect.h + 4);
    CHECK_EQ(d->rect.y + d->rect.h, 290);
}

TEST(ui_box_size_hint_and_hidden) {
    Box row(false, 5, 2);
    auto a = row.add<Widget>(); a->pref_w = 40; a->pref_h = 10;
    auto b = row.add<Widget>(); b->pref_w = 60; b->pref_h = 24;
    auto h = row.add<Widget>(); h->pref_w = 500; h->visible = false;
    int w, hh;
    row.preferred(w, hh);
    CHECK_EQ(w, 40 + 5 + 60 + 4);
    CHECK_EQ(hh, 28);
}

TEST(ui_hit_and_screen_rect) {
    FakeHost host;
    Box root;
    root.set_host(&host);
    root.rect = {0, 0, 100, 100};
    auto panel = root.add<Box>();
    panel->rect = {20, 20, 50, 50};
    auto btn = panel->add<Widget>();
    btn->rect = {5, 5, 10, 10};
    CHECK(root.hit(27, 27) == btn.get());
    CHECK(root.hit(21, 21) == panel.get());
    CHECK(root.hit(5, 5) == &root);
    CHECK(root.hit(150, 5) == nullptr);
    btn->enabled = false;
    CHECK(root.hit(27, 27) == panel.get());
    Rect s = btn->screen_rect();
    CHECK_EQ(s.x, 125);
    CHECK_EQ(s.y, 75);
}

TEST(ui_focus_order_and_removal) {
    FakeHost host;
    Box root;
    root.set_host(&host);
    auto a = root.add<Widget>(); a->focusable = true;
    auto inner = root.add<Box>();
    auto b = inner->add<Widget>(); b->focusable = true;
    auto c = root.add<Widget>(); c->focusable = true;
    CHECK(root.next_focusable(nullptr, false) == a.get());
    CHECK(root.next_focusable(a.get(), false) == b.get());
    CHECK(root.next_focusable(c.get(), false) == a.get());
    CHECK(root.next_focusable(a.get(), true) == c.get());
    b->take_focus();
    CHECK(b->has_focus());
    root.remove_child(inner.get());
    CHECK(host.f == nullptr);
    CHECK(inner->parent() == nullptr);
    CHECK(root.next_focusable(a.get(), false) == c.get());
}

TEST(ui_themes) {
    CHECK_EQ(int(builtin_themes().size()), 5);
    CHECK(find_theme("contrast") != nullptr);
    CHECK(find_theme("win95") == nullptr);
    unsigned g = theme_generation();
    CHECK(set_theme("dark"));
    CHECK(theme().id == "dark");
    CHECK(theme_generation() == g + 1);
    CHECK(!set_theme("nope"));
    CHECK(theme().id == "dark");
    CHECK(!find_theme("classic")->glass);
    CHECK(find_theme("aero")->glass);
    float big = ui_font().line_height();
    set_theme("contrast");
    CHECK(ui_font().line_height() > big);  // font cache follows theme font size
    set_theme("aero");
}
