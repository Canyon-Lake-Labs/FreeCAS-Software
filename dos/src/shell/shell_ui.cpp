// Shell surfaces: building the taskbar window, the start menu popup, auto-hide and toast expiry.
#include <algorithm>

#include "shell.hpp"

namespace shell {

namespace {
const double kHideDelay = 600;  // ms the pointer must be away before an auto-hide bar slides down
const int kHiddenStrip = 2;     // px of a hidden bar left on screen as the reveal target
}  // namespace

void Shell::build() {
    if (taskbar_) return;
    bar_ = make_taskbar(*this);
    int th = ui::theme().taskbar_h;
    taskbar_ = wm_.create_surface(bar_, {0, wm_.height() - th, wm_.width(), th}, wm::Layer::Top);
    taskbar_->no_activate = true;
    taskbar_->skip_taskbar = true;
    prev_hotkey_ = wm_.on_hotkey;
    wm_.on_hotkey = [this](const dge::Event& e) { return hotkey(e) || (prev_hotkey_ && prev_hotkey_(e)); };
    place_taskbar(auto_hide());
}

void Shell::rebuild() {
    if (!taskbar_) return;
    place_taskbar(hidden_);
    bar_->invalidate();
}

void Shell::place_taskbar(bool hidden) {
    int th = ui::theme().taskbar_h, w = wm_.width(), h = wm_.height();
    hidden_ = hidden && auto_hide();
    wm_.set_frame(taskbar_, {0, hidden_ ? h - kHiddenStrip : h - th, w, th});
    wm_.reserved_bottom = auto_hide() ? 0 : th;
    pointer_low_since_ = -1;
    layout_toasts();
}

void Shell::toggle_start() {
    if (!start_.expired()) { wm_.close_popups(); return; }
    if (!taskbar_) return;
    if (hidden_) place_taskbar(false);
    auto m = make_start_menu(*this);
    wm_.popup(m, 0, taskbar_->frame.y - m->rect.h, taskbar_, false);
    start_ = m;
    focus_start_search(*m);
    set_start_open(*bar_, true);
}

void Shell::tick(double now) {
    now_ = now;
    if (bar_) set_start_open(*bar_, !start_.expired());

    bool changed = false;
    for (size_t i = 0; i < toasts_.size();) {
        if (toasts_[i].born < 0) toasts_[i].born = now;
        if (now - toasts_[i].born < toasts_[i].ms) { i++; continue; }
        wm_.close(toasts_[i].win);  // animates out, then the wm destroys it
        toasts_.erase(toasts_.begin() + long(i));
        changed = true;
    }
    if (changed) layout_toasts();

    if (!taskbar_ || !auto_hide()) return;
    int py = wm_.pointer_y;
    if (hidden_) {
        if (py >= wm_.height() - kHiddenStrip) place_taskbar(false);
        return;
    }
    bool keep = py >= taskbar_->frame.y || wm_.has_popup();
    if (keep) pointer_low_since_ = -1;
    else if (pointer_low_since_ < 0) pointer_low_since_ = now;
    else if (now - pointer_low_since_ >= kHideDelay) place_taskbar(true);
}

}  // namespace shell
