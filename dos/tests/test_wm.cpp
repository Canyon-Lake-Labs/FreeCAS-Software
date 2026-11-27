#include "t.hpp"
#include "controls.hpp"
#include "wm.hpp"

using namespace wm;
using T = dge::Event::Type;

namespace {
dge::Event mouse(T t, int x, int y, int button = 1, int clicks = 1) {
    dge::Event e;
    e.type = t; e.x = x; e.y = y; e.button = button; e.clicks = clicks;
    return e;
}
dge::Event key(dge::Key k, int mods = 0) {
    dge::Event e;
    e.type = T::KeyDown; e.key = k; e.mods = mods;
    return e;
}
void click(WindowManager& m, int x, int y, int clicks = 1) {
    m.dispatch(mouse(T::MouseMove, x, y));
    m.dispatch(mouse(T::MouseDown, x, y, 1, clicks));
    m.dispatch(mouse(T::MouseUp, x, y, 1, clicks));
}
void settle(WindowManager& m) {
    static double t = 1000;
    for (int i = 0; i < 30; i++) m.tick(t += 50);
}
WidgetPtr box() { return std::make_shared<ui::Box>(); }
Rect center(Rect r) { return {r.x + r.w / 2, r.y + r.h / 2, 0, 0}; }
}  // namespace

TEST(wm_create_activate_and_z_order) {
    ui::set_theme("classic");
    WindowManager m(800, 600);
    Window* a = m.create("A", box(), 300, 200, 10, 10);
    Window* b = m.create("B", box(), 300, 200, 50, 50);
    CHECK(m.active() == b);
    CHECK(m.windows().back().get() == b);
    CHECK_EQ(a->client().w, 300);
    CHECK_EQ(a->client().h, 200);
    // Clicking A's client area (not covered by B) raises and activates it.
    click(m, a->frame.x + 20, a->frame.b() - 20);
    CHECK(m.active() == a);
    CHECK(m.windows().back().get() == a);
    CHECK(m.find(b->id) == b);
}

TEST(wm_minimize_restore_moves_activation) {
    ui::set_theme("classic");
    WindowManager m(800, 600);
    Window* a = m.create("A", box(), 300, 200, 10, 10);
    Window* b = m.create("B", box(), 300, 200, 50, 50);
    m.minimize(b);
    CHECK(b->state == State::Minimized);
    CHECK(m.active() == a);
    m.restore(b);
    CHECK(b->state == State::Normal);
    CHECK(m.active() == b);
    m.dispatch(key(dge::Key::Down, dge::ModSuper));  // Super+Down minimizes a normal window
    CHECK(b->state == State::Minimized);
}

TEST(wm_snap_and_maximize_use_work_area) {
    ui::set_theme("classic");
    WindowManager m(800, 600);
    m.reserved_bottom = 40;
    Window* a = m.create("A", box(), 300, 200, 100, 100);
    Rect before = a->frame;
    m.dispatch(key(dge::Key::Left, dge::ModSuper));
    CHECK(a->state == State::SnapLeft);
    CHECK_EQ(a->frame.x, 0);
    CHECK_EQ(a->frame.w, 400);
    CHECK_EQ(a->frame.h, 560);
    m.toggle_maximize(a);
    CHECK(a->state == State::Maximized);
    CHECK_EQ(a->frame.w, 800);
    m.toggle_maximize(a);
    CHECK(a->state == State::Normal);
    CHECK(a->frame == before);
}

TEST(wm_title_drag_moves_and_snaps) {
    ui::set_theme("classic");
    WindowManager m(800, 600);
    Window* a = m.create("A", box(), 300, 200, 100, 100);
    int tx = a->frame.x + 60, ty = a->frame.y + 10;
    CHECK(a->part_at(tx, ty) == Part::Title);
    m.dispatch(mouse(T::MouseDown, tx, ty));
    m.dispatch(mouse(T::MouseMove, tx + 120, ty + 30));
    m.dispatch(mouse(T::MouseUp, tx + 120, ty + 30));
    CHECK_EQ(a->frame.x, 220);
    CHECK_EQ(a->frame.y, 130);
    // Dragging to the left screen edge snaps on release.
    tx = a->frame.x + 60; ty = a->frame.y + 10;
    m.dispatch(mouse(T::MouseDown, tx, ty));
    m.dispatch(mouse(T::MouseMove, 0, 300));
    m.dispatch(mouse(T::MouseUp, 0, 300));
    CHECK(a->state == State::SnapLeft);
}

TEST(wm_resize_border_respects_min_size) {
    ui::set_theme("classic");
    WindowManager m(800, 600);
    Window* a = m.create("A", box(), 300, 200, 100, 100);
    int x = a->frame.r() - 2, y = a->frame.y + a->frame.h / 2;
    CHECK(a->part_at(x, y) == Part::Right);
    m.dispatch(mouse(T::MouseDown, x, y));
    m.dispatch(mouse(T::MouseMove, x - 500, y));
    m.dispatch(mouse(T::MouseUp, x - 500, y));
    CHECK_EQ(a->frame.w, a->min_w);
    CHECK_EQ(a->frame.x, 100);
}

TEST(wm_caption_buttons_and_close_veto) {
    ui::set_theme("classic");
    WindowManager m(800, 600);
    Window* a = m.create("A", box(), 300, 200, 100, 100);
    bool allow = false;
    a->on_close = [&] { return allow; };
    Rect c = center(caption_rect(*a, Part::Close));
    click(m, c.x, c.y);
    CHECK_EQ(int(m.windows().size()), 1);  // vetoed
    allow = true;
    m.dispatch(key(dge::Key::F4, dge::ModAlt));
    CHECK_EQ(int(m.windows().size()), 0);
    Window* b = m.create("B", box(), 300, 200, 100, 100);
    Rect mx = center(caption_rect(*b, Part::Max));
    click(m, mx.x, mx.y);
    CHECK(b->state == State::Maximized);
    // Releasing away from the button cancels the press.
    Rect mn = center(caption_rect(*b, Part::Min));
    m.dispatch(mouse(T::MouseDown, mn.x, mn.y));
    m.dispatch(mouse(T::MouseUp, mn.x - 200, mn.y + 200));
    CHECK(b->state == State::Maximized);
}

TEST(wm_close_animates_then_destroys) {
    ui::set_theme("aero");
    WindowManager m(800, 600);
    Window* a = m.create("A", box(), 300, 200, 100, 100);
    CHECK(a->anim < 1.0f);
    settle(m);
    CHECK_NEAR(a->anim, 1.0f, 1e-6);
    m.close(a);
    CHECK_EQ(int(m.windows().size()), 1);
    settle(m);
    CHECK_EQ(int(m.windows().size()), 0);
}

TEST(wm_composite_only_when_damaged) {
    for (const char* id : {"classic", "aero"}) {
        ui::set_theme(id);
        WindowManager m(320, 240);
        auto btn = std::make_shared<ui::Button>("Hi");
        m.create("A", btn, 160, 100, 20, 20);
        settle(m);
        dge::Image frame;
        std::vector<Rect> dmg;
        CHECK(m.composite(frame, &dmg));
        CHECK_EQ(frame.w(), 320);
        CHECK(!m.composite(frame));  // nothing changed
        m.damage({5, 5, 10, 10});
        dmg.clear();
        CHECK(m.composite(frame, &dmg));
        CHECK_EQ(int(dmg.size()), 1);
        CHECK(dmg[0].contains(5, 5));
    }
}

TEST(wm_popup_closes_on_outside_click) {
    ui::set_theme("classic");
    WindowManager m(800, 600);
    Window* a = m.create("A", box(), 300, 200, 100, 100);
    auto p = std::make_shared<ui::Box>();
    p->rect = {0, 0, 120, 80};
    m.popup(p, 780, 590, a, false);
    CHECK(m.has_popup());
    CHECK_EQ(p->rect.x, 680);  // shifted to stay on screen
    CHECK_EQ(p->rect.y, 520);
    click(m, 10, 10);
    CHECK(!m.has_popup());
    ui::set_theme("aero");
}
