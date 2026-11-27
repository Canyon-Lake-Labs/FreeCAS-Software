#include "t.hpp"
#include "controls.hpp"

using namespace ui;
using T = Event::Type;

namespace {
struct Host2 : Host {
    Widget* f = nullptr;
    Widget* cap = nullptr;
    std::string clip;
    void invalidate() override {}
    void set_focus(Widget* w) override {
        if (f == w) return;
        if (f) f->on_focus(false);
        f = w;
        if (f) f->on_focus(true);
    }
    Widget* focus() const override { return f; }
    void capture(Widget* w) override { cap = w; }
    void popup(WidgetPtr, int, int) override {}
    void close_popup() override {}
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
Event text(const std::string& s) {
    Event e;
    e.type = T::Text; e.text = s;
    return e;
}
}  // namespace

TEST(ui_button_click_inside_only) {
    Host2 h;
    Box root;
    root.set_host(&h);
    int clicks = 0;
    auto b = root.add<Button>("OK", [&] { clicks++; });
    b->rect = {0, 0, 80, 24};
    b->on_mouse(mouse(T::MouseDown, 10, 10));
    CHECK(h.cap == b.get());
    b->on_mouse(mouse(T::MouseUp, 10, 10));
    CHECK_EQ(clicks, 1);
    CHECK(h.cap == nullptr);
    b->on_mouse(mouse(T::MouseDown, 10, 10));
    b->on_mouse(mouse(T::MouseUp, 200, 10));  // released outside: cancelled
    CHECK_EQ(clicks, 1);
    b->on_key(key(Key::Space));
    CHECK_EQ(clicks, 2);
}

TEST(ui_radio_group_exclusive) {
    Box root;
    auto a = root.add<CheckBox>("A", true, 1);
    auto b = root.add<CheckBox>("B", false, 1);
    auto c = root.add<CheckBox>("C", true, 0);
    b->set_checked(true);
    CHECK(!a->checked);
    CHECK(b->checked);
    CHECK(c->checked);  // plain check box is not in the group
    b->on_mouse(mouse(T::MouseDown, 2, 2));
    CHECK(b->checked);  // clicking a checked radio keeps it on
    c->on_key(key(Key::Space));
    CHECK(!c->checked);
}

TEST(ui_textbox_editing) {
    Host2 h;
    Box root;
    root.set_host(&h);
    auto tb = root.add<TextBox>();
    tb->rect = {0, 0, 160, 24};
    tb->take_focus();
    std::string last;
    tb->on_change = [&](const std::string& s) { last = s; };
    tb->on_text(text("hello world"));
    CHECK(tb->text() == "hello world");
    CHECK(last == "hello world");
    tb->on_key(key(Key::Backspace, dge::ModCtrl));
    CHECK(tb->text() == "hello ");
    tb->on_text(text("\xC3\xA9t\xC3\xA9"));  // UTF-8 "été"
    tb->on_key(key(Key::Left));
    tb->on_key(key(Key::Backspace));  // caret steps over the 2-byte é, then removes 't'
    CHECK(tb->text() == "hello \xC3\xA9\xC3\xA9");
    tb->on_key(key(Key::Home));
    tb->on_key(key(Key::Right, dge::ModShift));
    tb->on_key(key(Key::Char, dge::ModCtrl, 'x'));
    CHECK(h.clip == "h");
    CHECK(tb->text() == "ello \xC3\xA9\xC3\xA9");
    tb->on_key(key(Key::End));
    tb->on_key(key(Key::Char, dge::ModCtrl, 'v'));
    CHECK(tb->text() == "ello \xC3\xA9\xC3\xA9h");
    tb->on_key(key(Key::Char, dge::ModCtrl, 'z'));
    CHECK(tb->text() == "ello \xC3\xA9\xC3\xA9");
    tb->on_key(key(Key::Char, dge::ModCtrl, 'a'));
    tb->on_text(text("a\nb"));  // newlines stripped in single-line mode
    CHECK(tb->text() == "ab");
}

TEST(ui_textbox_password_and_readonly) {
    Host2 h;
    Box root;
    root.set_host(&h);
    auto pw = root.add<TextBox>("s3cret");
    pw->password = true;
    pw->select_all();
    pw->on_key(key(Key::Char, dge::ModCtrl, 'c'));
    CHECK(h.clip.empty());  // masked text is never copied
    auto ro = root.add<TextBox>("fixed");
    ro->read_only = true;
    ro->on_text(text("x"));
    ro->on_key(key(Key::Backspace));
    CHECK(ro->text() == "fixed");
    ro->select_all();
    ro->on_key(key(Key::Char, dge::ModCtrl, 'c'));
    CHECK(h.clip == "fixed");
}

TEST(ui_slider_and_scrollbar_clamp) {
    Slider s(0, 10, 5);
    s.step = 2;
    s.set_value(7.2);
    CHECK_NEAR(s.value, 8, 1e-9);
    s.set_value(99);
    CHECK_NEAR(s.value, 10, 1e-9);
    ScrollBar sb;
    sb.rect = {0, 0, 12, 100};
    sb.total = 1000; sb.page = 100;
    sb.set_pos(5000);
    CHECK_EQ(sb.pos, 900);
    sb.on_mouse(mouse(T::MouseDown, 5, 2));  // track above thumb: page up
    CHECK_EQ(sb.pos, 800);
}
