// The taskbar: start orb, pinned launchers, one button per open window (click to activate or
// minimize, hover for a live thumbnail), the notification area and the clock.
#include <algorithm>
#include <ctime>

#include "menu.hpp"
#include "shell.hpp"

namespace shell {

using dge::Corners;
using dge::Gradient;
using dge::RectF;

namespace {

const int kOrb = 52, kLauncher = 44, kTask = 168, kTray = 24, kClock = 76, kPeek = 10;
const double kPreviewDelay = 550;

struct Slot { Rect r; std::string app; wm::Window* win; };  // win == nullptr: pinned launcher

class Taskbar : public ui::Widget {
public:
    explicit Taskbar(Shell& s) : s_(s) {}

    std::vector<Slot> slots() const {
        std::vector<Slot> out;
        std::vector<wm::Window*> wins;
        for (auto& w : s_.wm().windows())
            if (w->layer == wm::Layer::Normal && !w->skip_taskbar && !w->closing) wins.push_back(w.get());
        int x = kOrb + 6, h = rect.h;
        for (auto& id : s_.pinned()) {
            bool running = false;
            for (auto* w : wins) running |= w->app == id;
            if (!running && s_.app(id)) { out.push_back({{x, 2, kLauncher, h - 4}, id, nullptr}); x += kLauncher + 2; }
        }
        int room = tray_x() - x - 8;
        int tw = wins.empty() ? kTask : std::max(kLauncher, std::min(kTask, room / int(wins.size()) - 2));
        for (auto* w : wins) { out.push_back({{x, 2, tw, h - 4}, w->app, w}); x += tw + 2; }
        return out;
    }
    int tray_x() const { return rect.w - kPeek - kClock - int(s_.tray().size()) * kTray - 6; }

    void paint(Canvas& c) override {
        const ui::Theme& t = ui::theme();
        Rect r{0, 0, rect.w, rect.h};
        c.fill_rect(r, Gradient::vertical(t.taskbar.lighten(0.08f), t.taskbar));
        c.hline(0, rect.w, 0, Color(255, 255, 255, t.glass ? 70 : 40));
        draw_start_orb(c, {8, (rect.h - 36) / 2, 36, 36}, hover_x_ >= 0 && hover_x_ < kOrb, start_open);
        for (auto& sl : slots()) paint_slot(c, sl, t);
        int x = tray_x();
        for (auto& it : s_.tray()) {
            if (it.paint) it.paint(c, {x + 4, (rect.h - 16) / 2, 16, 16});
            x += kTray;
        }
        std::time_t now = std::time(nullptr);
        char hm[16], md[16];
        std::strftime(hm, sizeof hm, "%H:%M", std::localtime(&now));
        std::strftime(md, sizeof md, "%Y-%m-%d", std::localtime(&now));
        c.text_in(hm, {x, 3, kClock, rect.h / 2 - 2}, t.taskbar_text, ui::ui_font(), dge::Align::Center);
        c.text_in(md, {x, rect.h / 2, kClock, rect.h / 2 - 3}, t.taskbar_text, ui::ui_font(), dge::Align::Center);
        c.vline(rect.w - kPeek, 4, rect.h - 4, Color(255, 255, 255, 60));  // show-desktop strip
    }

    void paint_slot(Canvas& c, const Slot& sl, const ui::Theme& t) {
        bool hot = hover_x_ >= sl.r.x && hover_x_ < sl.r.x + sl.r.w;
        bool act = sl.win && s_.wm().active() == sl.win && sl.win->state != wm::State::Minimized;
        if (sl.win || hot) {
            Color base = act ? Color(255, 255, 255, 70) : hot ? Color(255, 255, 255, 45) : Color(255, 255, 255, 18);
            c.fill_round_rect(RectF(sl.r), Corners(4), Gradient::vertical(base, base.with_alpha(base.a / 3)));
            c.stroke_round_rect(RectF(sl.r), Corners(4), 1, Color(255, 255, 255, act ? 110 : 50));
        }
        const AppInfo* a = s_.app(sl.app);
        std::string icon = sl.win && !sl.win->icon.empty() ? sl.win->icon : a ? a->icon : sl.app;
        int iy = sl.r.y + (sl.r.h - 24) / 2;
        if (!sl.win || sl.r.w <= kLauncher) { draw_icon(c, icon, {sl.r.x + (sl.r.w - 24) / 2, iy, 24, 24}); return; }
        draw_icon(c, icon, {sl.r.x + 8, iy, 24, 24});
        c.text_in(sl.win->title, {sl.r.x + 38, sl.r.y, sl.r.w - 44, sl.r.h}, t.taskbar_text, ui::ui_font());
    }

    bool on_mouse(const dge::Event& e) override {
        using T = dge::Event::Type;
        if (e.type == T::MouseMove) {
            if (e.x != hover_x_) { hover_x_ = e.x; hover_since_ = now_; invalidate(); }
            if (preview_ && (e.x < preview_x0_ || e.x >= preview_x1_)) hide_preview();
            return true;
        }
        if (e.type != T::MouseDown) return false;
        hide_preview();
        if (e.x < kOrb) { s_.toggle_start(); return true; }
        if (e.x >= rect.w - kPeek) { s_.show_desktop(); return true; }
        int x = tray_x();
        for (auto& it : s_.tray()) {
            if (e.x >= x && e.x < x + kTray) { if (it.click) it.click({screen_rect().x + x, screen_rect().y, kTray, rect.h}); return true; }
            x += kTray;
        }
        for (auto& sl : slots()) {
            if (e.x < sl.r.x || e.x >= sl.r.x + sl.r.w) continue;
            if (e.button == 3) context(sl, e);
            else if (!sl.win) s_.launch(sl.app);
            else if (sl.win->state == wm::State::Minimized) { s_.wm().restore(sl.win); s_.wm().activate(sl.win); }
            else if (s_.wm().active() == sl.win) s_.wm().minimize(sl.win);
            else s_.wm().activate(sl.win);
            invalidate();
            return true;
        }
        return true;
    }
    void on_hover(bool in) override { if (!in) { hover_x_ = -1; hide_preview(); } Widget::on_hover(in); }

    void context(const Slot& sl, const dge::Event& e) {
        std::string id = sl.app;
        auto p = s_.pinned();
        bool pinned = std::find(p.begin(), p.end(), id) != p.end();
        std::vector<ui::MenuItem> items;
        if (s_.app(id)) {
            items.push_back(ui::item(s_.app(id)->name, [this, id] { s_.launch(id); }));
            items.push_back(ui::item(pinned ? "Unpin from taskbar" : "Pin to taskbar", [this, id, pinned] { s_.set_pinned(id, !pinned); }));
        }
        if (int wid = sl.win ? sl.win->id : 0) {
            if (!items.empty()) items.push_back(ui::MenuItem::sep());
            items.push_back(ui::item("Close window", [this, wid] { if (auto* w = s_.wm().find(wid)) s_.wm().close(w); }));
        }
        if (!items.empty()) ui::Menu::show(*this, items, screen_rect().x + e.x, screen_rect().y - 4 - int(items.size()) * ui::theme().row_h);
    }

    // Live preview: a no-activate surface on the top layer that scales the window's own surface.
    void tick(double now) override {
        now_ = now;
        std::time_t t = std::time(nullptr);
        if (t / 60 != minute_) { minute_ = t / 60; invalidate(); }
        if (hover_x_ < 0 || preview_ || now - hover_since_ < kPreviewDelay || s_.wm().has_popup()) return;
        for (auto& sl : slots())
            if (sl.win && hover_x_ >= sl.r.x && hover_x_ < sl.r.x + sl.r.w && sl.win->state != wm::State::Minimized) show_preview(sl);
    }
    void show_preview(const Slot& sl) {
        int wid = sl.win->id;
        auto v = std::make_shared<ui::Custom>();
        v->on_paint = [this, wid](Canvas& c, Rect r) {
            const ui::Theme& t = ui::theme();
            c.fill_round_rect(RectF(r), Corners(6), t.tooltip_bg.with_alpha(235));
            wm::Window* w = s_.wm().find(wid);
            if (!w) return;
            c.text_in(w->title, {r.x + 8, r.y + 4, r.w - 16, 18}, t.tooltip_text, ui::ui_font());
            const dge::Image& img = w->surface();
            if (img.w() <= 0) return;
            float k = std::min(float(r.w - 16) / img.w(), float(r.h - 32) / img.h());
            int iw = int(img.w() * k), ih = int(img.h() * k);
            c.blit_scaled(img, {r.x + (r.w - iw) / 2, r.y + 26 + (r.h - 32 - ih) / 2, iw, ih}, 255, true);
        };
        Rect sr = screen_rect();
        int pw = 220, ph = 150;
        Rect f{std::max(0, std::min(sr.x + sl.r.x + sl.r.w / 2 - pw / 2, s_.wm().width() - pw)), sr.y - ph - 6, pw, ph};
        preview_x0_ = sl.r.x; preview_x1_ = sl.r.x + sl.r.w;
        preview_ = s_.wm().create_surface(v, f, wm::Layer::Top);
        preview_->no_activate = true;
    }
    void hide_preview() {
        if (preview_) s_.wm().destroy(preview_);
        preview_ = nullptr;
    }

    bool start_open = false;

private:
    Shell& s_;
    int hover_x_ = -1, preview_x0_ = 0, preview_x1_ = 0;
    double hover_since_ = 0, now_ = 0;
    std::time_t minute_ = 0;
    wm::Window* preview_ = nullptr;
};

}  // namespace

std::shared_ptr<ui::Widget> make_taskbar(Shell& s) { return std::make_shared<Taskbar>(s); }

void set_start_open(ui::Widget& bar, bool open) {
    auto& t = static_cast<Taskbar&>(bar);
    if (t.start_open != open) { t.start_open = open; t.invalidate(); }
}

}  // namespace shell
