// TextArea painting and input. The scroll thumb on the right is an indicator only; scroll with the
// wheel, the keyboard or by dragging a selection past the edge.
#include <algorithm>
#include <cctype>

#include "textarea.hpp"

namespace ui {

using T = Event::Type;

namespace {
const int kPad = 4;
}  // namespace

int TextArea::gutter() const {
    if (!line_numbers) return 0;
    return mono_font().measure(std::to_string(lines_.size())) + 12;
}

int TextArea::visible_lines() const { return std::max(1, (rect.h - 2 * kPad) / mono_font().line_height()); }

void TextArea::ensure_visible() {
    int vis = visible_lines();
    if (caret_.line < scroll_y_) scroll_y_ = caret_.line;
    if (caret_.line >= scroll_y_ + vis) scroll_y_ = caret_.line - vis + 1;
    int inner = rect.w - gutter() - 2 * kPad - 8;
    if (inner <= 0) return;
    int cx = mono_font().offset_of(lines_[caret_.line], caret_.col);
    if (cx - scroll_x_ > inner) scroll_x_ = cx - inner + 40;
    if (cx < scroll_x_) scroll_x_ = std::max(0, cx - 40);
}

TextPos TextArea::pos_at(int x, int y) const {
    int lh = mono_font().line_height();
    int l = std::clamp(scroll_y_ + (y - kPad) / lh, 0, int(lines_.size()) - 1);
    if (y < kPad) l = std::max(0, scroll_y_ - 1);
    int px = x - gutter() - kPad + scroll_x_;
    return {l, px <= 0 ? 0 : mono_font().hit(lines_[l], px)};
}

void TextArea::paint(Canvas& c) {
    const Theme& t = theme();
    dge::Font& f = mono_font();
    const int lh = f.line_height(), g = gutter(), vis = visible_lines();
    draw_input_face(c, {0, 0, rect.w, rect.h}, has_focus(), enabled);
    if (g) {
        c.fill_rect({1, 1, g - 4, rect.h - 2}, t.panel_bg);
        c.vline(g - 4, 1, rect.h - 1, t.separator);
    }
    TextPos a = std::min(anchor_, caret_), b = std::max(anchor_, caret_);
    c.push_clip({1, 1, rect.w - 2, rect.h - 2});
    for (int l = scroll_y_; l < int(lines_.size()) && l < scroll_y_ + vis + 1; l++) {
        int y = kPad + (l - scroll_y_) * lh;
        if (g) c.text(std::to_string(l + 1), g - 8 - f.measure(std::to_string(l + 1)), y, t.text_dim, f);
        c.push_clip({g + 1, 1, rect.w - g - 2, rect.h - 2});
        int x0 = g + kPad - scroll_x_;
        const std::string& s = lines_[l];
        if (a != b && l >= a.line && l <= b.line) {
            int sx = l == a.line ? f.offset_of(s, a.col) : 0;
            int ex = l == b.line ? f.offset_of(s, b.col) : f.measure(s) + f.measure(" ");
            c.fill_rect({x0 + sx, y, std::max(1, ex - sx), lh}, t.selection);
        }
        c.text(s, x0, y, enabled ? t.text : t.text_disabled, f);
        if (l == caret_.line && has_focus() && blink_on_ && !read_only)
            c.vline(x0 + f.offset_of(s, caret_.col), y, y + lh, t.text);
        c.pop_clip();
    }
    c.pop_clip();
    if (int(lines_.size()) > vis) {  // scroll position indicator
        int track = rect.h - 8, thumb = std::max(16, track * vis / int(lines_.size()));
        int ty = 4 + (track - thumb) * scroll_y_ / std::max(1, int(lines_.size()) - vis);
        c.fill_rect({rect.w - 6, ty, 3, thumb}, t.text_disabled);
    }
}

bool TextArea::on_mouse(const Event& e) {
    if (e.type == T::Wheel) {
        scroll_y_ = std::clamp(scroll_y_ - e.wheel * 3, 0, std::max(0, int(lines_.size()) - visible_lines()));
        invalidate();
        return true;
    }
    if (e.type == T::MouseDown && e.button == 1) {
        take_focus();
        TextPos p = pos_at(e.x, e.y);
        if (e.clicks >= 2) {  // select the line's word under the pointer
            const std::string& s = lines_[p.line];
            size_t i = p.col, j = p.col;
            auto word = [](char ch) { return std::isalnum((unsigned char)ch) || ch == '_' || (ch & 0x80); };
            while (i > 0 && word(s[i - 1])) i--;
            while (j < s.size() && word(s[j])) j++;
            anchor_ = {p.line, i};
            caret_ = {p.line, j};
            invalidate();
            return true;
        }
        set_caret(p, e.mods & dge::ModShift);
        want_x_ = -1;
        dragging_ = true;
        if (Host* h = host()) h->capture(this);
        return true;
    }
    if (e.type == T::MouseMove && dragging_) { set_caret(pos_at(e.x, e.y), true); return true; }
    if (e.type == T::MouseUp && dragging_) {
        dragging_ = false;
        if (Host* h = host()) h->capture(nullptr);
        return true;
    }
    return false;
}

bool TextArea::on_text(const Event& e) {
    if (e.text.empty() || read_only) return false;
    insert(e.text);
    return true;
}

bool TextArea::on_key(const Event& e) {
    if (e.type != T::KeyDown) return false;
    const bool shift = e.mods & dge::ModShift, ctrl = e.mods & dge::ModCtrl;
    dge::Font& f = mono_font();
    auto vertical = [&](int dl) {
        if (want_x_ < 0) want_x_ = f.offset_of(lines_[caret_.line], caret_.col);
        int l = std::clamp(caret_.line + dl, 0, int(lines_.size()) - 1);
        int keep = want_x_;
        set_caret({l, f.hit(lines_[l], keep)}, shift);
        want_x_ = keep;
        return true;
    };
    auto move = [&](TextPos p) { set_caret(p, shift); want_x_ = -1; return true; };
    const std::string& s = lines_[caret_.line];
    Host* h = host();
    switch (e.key) {
        case Key::Up: return vertical(-1);
        case Key::Down: return vertical(1);
        case Key::PageUp: return vertical(-visible_lines());
        case Key::PageDown: return vertical(visible_lines());
        case Key::Left:
            if (!shift && anchor_ != caret_) return move(std::min(anchor_, caret_));
            if (caret_.col) return move({caret_.line, dge::utf8_prev(s, caret_.col)});
            return move(caret_.line ? TextPos{caret_.line - 1, lines_[caret_.line - 1].size()} : caret_);
        case Key::Right: {
            if (!shift && anchor_ != caret_) return move(std::max(anchor_, caret_));
            if (caret_.col < s.size()) { size_t i = caret_.col; dge::utf8_next(s, i); return move({caret_.line, i}); }
            return move(caret_.line + 1 < int(lines_.size()) ? TextPos{caret_.line + 1, 0} : caret_);
        }
        case Key::Home: return move(ctrl ? TextPos{} : TextPos{caret_.line, 0});
        case Key::End:
            return move(ctrl ? TextPos{int(lines_.size()) - 1, lines_.back().size()} : TextPos{caret_.line, s.size()});
        case Key::Enter: if (read_only) return false; insert("\n"); return true;
        case Key::Tab: if (read_only || ctrl) return false; insert("    "); return true;
        case Key::Backspace:
        case Key::Delete: {
            if (read_only) return true;
            if (anchor_ == caret_) {  // select one character, then erase it through insert()
                Event step = e;
                step.key = e.key == Key::Backspace ? Key::Left : Key::Right;
                step.mods = dge::ModShift;
                on_key(step);
                if (anchor_ == caret_) return true;  // at the very start or end
            }
            insert("");
            return true;
        }
        case Key::Char:
            if (!ctrl) return false;
            switch (e.ch) {
                case 'a': select_all(); return true;
                case 'c': case 'x':
                    if (anchor_ != caret_ && h) {
                        h->clipboard_set(selected_text());
                        if (e.ch == 'x' && !read_only) insert("");
                    }
                    return true;
                case 'v': if (h && !read_only) insert(h->clipboard_get()); return true;
                case 'z': undo(); return true;
                default: return false;
            }
        default: return false;
    }
}

void TextArea::on_focus(bool in) {
    if (in) blink_on_ = true;
    else dragging_ = false;
    invalidate();
}

void TextArea::tick(double now_ms) {
    if (!has_focus() || now_ms - blink_t_ < 530) return;
    blink_t_ = now_ms;
    blink_on_ = !blink_on_;
    invalidate();
}

}  // namespace ui
