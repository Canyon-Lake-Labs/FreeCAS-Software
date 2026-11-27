#include "lists.hpp"

#include <algorithm>
#include <cstdlib>

namespace ui {

using T = Event::Type;

namespace {
// Numbers compare numerically ("9 KB" < "10 KB"), everything else case-insensitively.
bool cell_less(const std::string& a, const std::string& b) {
    char *ea = nullptr, *eb = nullptr;
    double x = std::strtod(a.c_str(), &ea), y = std::strtod(b.c_str(), &eb);
    if (ea != a.c_str() && eb != b.c_str() && x != y) return x < y;
    return std::lexicographical_compare(a.begin(), a.end(), b.begin(), b.end(),
                                        [](char p, char q) { return std::tolower((unsigned char)p) < std::tolower((unsigned char)q); });
}
}  // namespace

ListView::ListView() {
    focusable = true;
    vbar_ = add<ScrollBar>(true);
    vbar_->on_scroll = [this](int) { invalidate(); };
}

int ListView::header_h() const { return header ? theme().row_h + 2 : 0; }

void ListView::layout() {
    const int rh = theme().row_h, hh = header_h();
    vbar_->total = int(rows_.size()) * rh;
    vbar_->page = rect.h - hh;
    vbar_->line = rh;
    vbar_->rect = {rect.w - 12, hh, 12, rect.h - hh};
    vbar_->visible = vbar_->needed();
    vbar_->set_pos(vbar_->pos);
}

void ListView::set_rows(std::vector<Row> rows) {
    std::set<std::string> keys;
    for (int i : sel_) if (i < int(rows_.size())) keys.insert(rows_[i].key);
    std::string cur_key = cur_ >= 0 && cur_ < int(rows_.size()) ? rows_[cur_].key : std::string();
    rows_ = std::move(rows);
    if (sort_col_ >= 0) sort_by(sort_col_, sort_desc_);
    sel_.clear();
    cur_ = -1;
    for (int i = 0; i < int(rows_.size()); i++) {
        if (!rows_[i].key.empty() && keys.count(rows_[i].key)) sel_.insert(i);
        if (!cur_key.empty() && rows_[i].key == cur_key) cur_ = i;
    }
    layout();
    invalidate();
}

void ListView::sort_by(int col, bool desc) {
    sort_col_ = col;
    sort_desc_ = desc;
    std::string cur_key = cur_ >= 0 ? rows_[cur_].key : std::string();
    auto cell = [col](const Row& r) -> const std::string& { static const std::string e; return col < int(r.cells.size()) ? r.cells[col] : e; };
    std::stable_sort(rows_.begin(), rows_.end(), [&](const Row& a, const Row& b) {
        return desc ? cell_less(cell(b), cell(a)) : cell_less(cell(a), cell(b));
    });
    sel_.clear();
    cur_ = -1;
    for (int i = 0; i < int(rows_.size()); i++)
        if (!cur_key.empty() && rows_[i].key == cur_key) { cur_ = i; sel_.insert(i); }
    invalidate();
}

void ListView::select(int row, bool add) {
    if (rows_.empty()) { cur_ = -1; sel_.clear(); return; }
    row = std::clamp(row, 0, int(rows_.size()) - 1);
    if (!(add && multi)) sel_.clear();
    sel_.insert(row);
    cur_ = row;
    ensure_visible(row);
    invalidate();
    if (on_select) on_select(row);
}

void ListView::ensure_visible(int row) {
    const int rh = theme().row_h, top = row * rh, page = rect.h - header_h();
    if (top < vbar_->pos) vbar_->set_pos(top);
    else if (top + rh > vbar_->pos + page) vbar_->set_pos(top + rh - page);
}

int ListView::row_at(int y) const {
    int hh = header_h();
    if (y < hh) return -1;
    int r = (y - hh + vbar_->pos) / theme().row_h;
    return r < int(rows_.size()) ? r : -1;
}

void ListView::paint(Canvas& c) {
    const Theme& t = theme();
    const int rh = t.row_h, hh = header_h(), w = rect.w - (vbar_->visible ? 12 : 0);
    dge::Font& f = ui_font();
    c.fill_rect({0, 0, rect.w, rect.h}, t.input_bg);
    c.push_clip({0, hh, w, rect.h - hh});
    int first = vbar_->pos / rh, last = std::min(int(rows_.size()), (vbar_->pos + rect.h) / rh + 1);
    for (int i = first; i < last; i++) {
        int y = hh + i * rh - vbar_->pos;
        bool s = sel_.count(i) > 0;
        if (s) c.fill_rect({0, y, w, rh}, has_focus() ? t.selection : t.selection.with_alpha(110));
        if (i == cur_ && has_focus()) c.stroke_round_rect({0.5f, y + 0.5f, w - 1.0f, rh - 1.0f}, 2, 1, t.focus_ring);
        int x = 0;
        for (size_t k = 0; k < columns.size() || (k == 0 && columns.empty()); k++) {
            int cw = columns.empty() ? w : columns[k].width;
            Rect cell{x + 6, y, cw - 10, rh};
            if (k == 0 && rows_[i].icon) { rows_[i].icon(c, {cell.x, y + (rh - 16) / 2, 16, 16}); cell.x += 20; cell.w -= 20; }
            if (k < rows_[i].cells.size())
                c.text_in(rows_[i].cells[k], cell, s ? t.selection_text : t.text, f,
                          columns.empty() ? dge::Align::Left : columns[k].align, dge::VAlign::Middle, true);
            x += cw;
        }
    }
    c.pop_clip();
    if (!header) return;
    c.fill_rect({0, 0, rect.w, hh}, t.panel_bg);
    c.hline(0, rect.w, hh - 1, t.separator);
    int x = 0;
    for (size_t k = 0; k < columns.size(); k++) {
        c.text_in(columns[k].title, {x + 6, 0, columns[k].width - 18, hh}, t.text_dim, f, columns[k].align, dge::VAlign::Middle, true);
        if (int(k) == sort_col_) {  // sort arrow
            float ax = float(x + columns[k].width - 10), ay = hh / 2.0f;
            float d = sort_desc_ ? 2.0f : -2.0f;
            c.polyline({{ax - 3, ay - d}, {ax, ay + d}, {ax + 3, ay - d}}, 1.5f, t.text_dim);
        }
        x += columns[k].width;
        c.vline(x - 1, 4, hh - 4, t.separator);
    }
}

bool ListView::on_mouse(const Event& e) {
    if (e.type == T::Wheel) return vbar_->on_mouse(e);
    if (e.type != T::MouseDown) return false;
    take_focus();
    if (e.y < header_h()) {
        int x = 0;
        for (size_t k = 0; k < columns.size(); x += columns[k++].width)
            if (e.x >= x && e.x < x + columns[k].width) { sort_by(int(k), sort_col_ == int(k) ? !sort_desc_ : false); break; }
        return true;
    }
    int r = row_at(e.y);
    if (r < 0) { if (e.button == 1) { sel_.clear(); invalidate(); } }
    else if (multi && (e.mods & dge::ModShift) && cur_ >= 0) {
        sel_.clear();
        for (int i = std::min(cur_, r); i <= std::max(cur_, r); i++) sel_.insert(i);
        invalidate();
    } else if (multi && (e.mods & dge::ModCtrl) && sel_.count(r)) {
        sel_.erase(r);
        invalidate();
    } else if (!(e.button == 3 && sel_.count(r))) {
        select(r, multi && (e.mods & dge::ModCtrl));
    }
    if (e.button == 1 && e.clicks >= 2 && r >= 0 && on_activate) on_activate(r);
    if (e.button == 3 && on_context) on_context(r, screen_rect().x + e.x, screen_rect().y + e.y);
    return true;
}

bool ListView::on_key(const Event& e) {
    if (e.type != T::KeyDown || rows_.empty()) return false;
    const int page = std::max(1, (rect.h - header_h()) / theme().row_h - 1);
    const bool add = multi && (e.mods & dge::ModShift);
    switch (e.key) {
        case Key::Up: select(cur_ - 1, add); return true;
        case Key::Down: select(cur_ + 1, add); return true;
        case Key::PageUp: select(cur_ - page, add); return true;
        case Key::PageDown: select(cur_ + page, add); return true;
        case Key::Home: select(0, add); return true;
        case Key::End: select(int(rows_.size()) - 1, add); return true;
        case Key::Enter: if (cur_ >= 0 && on_activate) on_activate(cur_); return true;
        case Key::Char:
            if ((e.mods & dge::ModCtrl) && e.ch == 'a' && multi) {
                for (int i = 0; i < int(rows_.size()); i++) sel_.insert(i);
                invalidate();
                return true;
            }
            return false;
        default: return false;
    }
}

}  // namespace ui
