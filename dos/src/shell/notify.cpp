// Notification toasts: small no-activate surfaces stacked above the notification area. Each one
// animates out when it expires; clicking dismisses it. At most four are shown.
#include <algorithm>

#include "shell.hpp"

namespace shell {

using dge::Corners;
using dge::RectF;

namespace {
const int kToastW = 300, kToastH = 78, kGap = 8, kMax = 4;
}  // namespace

std::shared_ptr<ui::Widget> make_toast(const std::string& title, const std::string& body, int kind,
                                       std::function<void()> on_click) {
    auto w = std::make_shared<ui::Custom>();
    w->on_paint = [title, body, kind](Canvas& c, Rect r) {
        const ui::Theme& t = ui::theme();
        Color stripe = kind == 1 ? t.ok : kind == 2 ? t.warn : kind == 3 ? t.error : t.info;
        c.fill_round_rect(RectF(r), Corners(float(t.radius)), t.panel_bg);
        c.stroke_round_rect(RectF(r.x + 0.5f, r.y + 0.5f, r.w - 1.0f, r.h - 1.0f), Corners(float(t.radius)), 1, t.separator);
        c.fill_round_rect(RectF(r.x + 6, r.y + 10, 4, r.h - 20), Corners(2), stripe);
        c.text_in(title, {r.x + 20, r.y + 8, r.w - 30, 20}, t.text, ui::ui_bold());
        c.text_wrapped(body, {r.x + 20, r.y + 30, r.w - 30, r.h - 36}, t.text_dim, ui::ui_font());
    };
    w->on_mouse_fn = [on_click](const dge::Event& e) {
        if (e.type == dge::Event::Type::MouseDown && on_click) on_click();
        return true;
    };
    return w;
}

void Shell::notify(const std::string& title, const std::string& body, int kind, double ms) {
    while (int(toasts_.size()) >= kMax) {  // drop the oldest
        wm_.destroy(toasts_.front().win);
        toasts_.erase(toasts_.begin());
    }
    // Before the first tick there is no clock yet: the toast is born on that tick instead.
    Toast t{title, body, kind, ms, now_ > 0 ? now_ : -1, nullptr};
    auto* self = this;
    // The click handler looks the toast up by window, since the vector may move it.
    auto holder = std::make_shared<wm::Window*>(nullptr);
    auto v = make_toast(title, body, kind, [self, holder] {
        for (auto& x : self->toasts_)
            if (x.win == *holder) x.ms = x.born < 0 ? 0 : std::min(x.ms, self->now_ - x.born);  // expire on the next tick
    });
    t.win = wm_.create_surface(v, {0, 0, kToastW, kToastH}, wm::Layer::Top);
    t.win->no_activate = true;
    t.win->skip_taskbar = true;
    *holder = t.win;
    toasts_.push_back(t);
    layout_toasts();
}

void Shell::layout_toasts() {
    int th = taskbar_ ? taskbar_->frame.h : 0;
    int y = wm_.height() - (hidden_ ? 0 : th) - kGap;
    for (int i = int(toasts_.size()) - 1; i >= 0; i--) {  // newest at the bottom
        y -= kToastH;
        wm_.set_frame(toasts_[i].win, {wm_.width() - kToastW - kGap, y, kToastW, kToastH});
        y -= kGap;
    }
}

}  // namespace shell
