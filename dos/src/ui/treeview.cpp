#include "lists.hpp"

#include <algorithm>

namespace ui {

using T = Event::Type;

namespace {
constexpr int kIndent = 16;
}

TreeView::TreeView() {
    focusable = true;
    vbar_ = add<ScrollBar>(true);
    vbar_->on_scroll = [this](int) { invalidate(); };
}

// Flattens the expanded part of the tree into visible rows.
void TreeView::refresh() {
    flat_.clear();
    std::function<void(TreeNode&, int)> walk = [&](TreeNode& n, int d) {
        flat_.push_back({&n, d});
        if (n.expanded)
            for (auto& c : n.children) walk(*c, d + 1);
    };
    for (auto& r : roots) walk(*r, 0);
    if (cur_ && index_of(cur_) < 0) cur_ = nullptr;
    layout();
    invalidate();
}

int TreeView::index_of(TreeNode* n) const {
    for (size_t i = 0; i < flat_.size(); i++)
        if (flat_[i].n == n) return int(i);
    return -1;
}

void TreeView::layout() {
    const int rh = theme().row_h;
    vbar_->total = int(flat_.size()) * rh;
    vbar_->page = rect.h;
    vbar_->line = rh;
    vbar_->rect = {rect.w - 12, 0, 12, rect.h};
    vbar_->visible = vbar_->needed();
    vbar_->set_pos(vbar_->pos);
}

void TreeView::toggle(TreeNode& n) {
    if (!n.expanded && n.load && !n.loaded) {
        n.loaded = true;
        n.load(n);
    }
    n.expanded = !n.expanded && !n.children.empty();
    refresh();
}

void TreeView::select(TreeNode* n) {
    cur_ = n;
    int i = index_of(n);
    if (i >= 0) {
        const int rh = theme().row_h;
        if (i * rh < vbar_->pos) vbar_->set_pos(i * rh);
        else if ((i + 1) * rh > vbar_->pos + rect.h) vbar_->set_pos((i + 1) * rh - rect.h);
    }
    invalidate();
    if (n && on_select) on_select(*n);
}

void TreeView::paint(Canvas& c) {
    const Theme& t = theme();
    const int rh = t.row_h, w = rect.w - (vbar_->visible ? 12 : 0);
    c.fill_rect({0, 0, rect.w, rect.h}, t.input_bg);
    int first = vbar_->pos / rh, last = std::min(int(flat_.size()), (vbar_->pos + rect.h) / rh + 1);
    for (int i = first; i < last; i++) {
        const Flat& fl = flat_[i];
        int y = i * rh - vbar_->pos, x = 4 + fl.depth * kIndent;
        bool s = fl.n == cur_;
        if (s) c.fill_rect({0, y, w, rh}, has_focus() ? t.selection : t.selection.with_alpha(110));
        if (fl.n->has_children()) {  // disclosure chevron
            float cx = x + 5.0f, cy = y + rh / 2.0f;
            if (fl.n->expanded) c.polyline({{cx - 3.5f, cy - 1.5f}, {cx, cy + 2}, {cx + 3.5f, cy - 1.5f}}, 1.5f, t.text_dim);
            else c.polyline({{cx - 1.5f, cy - 3.5f}, {cx + 2, cy}, {cx - 1.5f, cy + 3.5f}}, 1.5f, t.text_dim);
        }
        x += 14;
        if (fl.n->icon) { fl.n->icon(c, {x, y + (rh - 16) / 2, 16, 16}); x += 20; }
        c.text_in(fl.n->text, {x, y, w - x - 4, rh}, s ? t.selection_text : t.text, ui_font());
    }
}

bool TreeView::on_mouse(const Event& e) {
    if (e.type == T::Wheel) return vbar_->on_mouse(e);
    if (e.type != T::MouseDown) return false;
    take_focus();
    int i = (e.y + vbar_->pos) / theme().row_h;
    if (i < 0 || i >= int(flat_.size())) return true;
    TreeNode* n = flat_[i].n;
    int chevron_x = 4 + flat_[i].depth * kIndent;
    if (e.x >= chevron_x && e.x < chevron_x + 14 && n->has_children()) { toggle(*n); return true; }
    select(n);
    if (e.button == 1 && e.clicks >= 2) {
        if (n->has_children()) toggle(*n);
        if (on_activate) on_activate(*n);
    }
    return true;
}

bool TreeView::on_key(const Event& e) {
    if (e.type != T::KeyDown || flat_.empty()) return false;
    int i = cur_ ? index_of(cur_) : -1;
    auto go = [&](int k) { select(flat_[std::clamp(k, 0, int(flat_.size()) - 1)].n); return true; };
    switch (e.key) {
        case Key::Up: return go(i - 1);
        case Key::Down: return go(i + 1);
        case Key::Home: return go(0);
        case Key::End: return go(int(flat_.size()) - 1);
        case Key::Right:
            if (!cur_) return go(0);
            if (cur_->has_children() && !cur_->expanded) toggle(*cur_);
            else if (cur_->expanded) go(i + 1);
            return true;
        case Key::Left:
            if (!cur_) return go(0);
            if (cur_->expanded) { toggle(*cur_); return true; }
            for (int k = i - 1; k >= 0; k--)  // jump to parent
                if (flat_[k].depth < flat_[i].depth) return go(k);
            return true;
        case Key::Enter: if (cur_ && on_activate) on_activate(*cur_); return true;
        default: return false;
    }
}

}  // namespace ui
