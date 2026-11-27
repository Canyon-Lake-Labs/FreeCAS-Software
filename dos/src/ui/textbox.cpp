#include "controls.hpp"

#include <cctype>

namespace ui {

using T = Event::Type;

namespace {
bool is_word(uint32_t cp) { return cp >= 0x80 || std::isalnum(int(cp)) || cp == '_'; }

// Ctrl+Left/Right: skip spaces, then a run of word characters.
size_t word_left(const std::string& s, size_t i) {
    while (i > 0) { size_t p = dge::utf8_prev(s, i), q = p; if (is_word(dge::utf8_next(s, q))) break; i = p; }
    while (i > 0) { size_t p = dge::utf8_prev(s, i), q = p; if (!is_word(dge::utf8_next(s, q))) break; i = p; }
    return i;
}
size_t word_right(const std::string& s, size_t i) {
    while (i < s.size()) { size_t q = i; if (is_word(dge::utf8_next(s, q))) break; i = q; }
    while (i < s.size()) { size_t q = i; if (!is_word(dge::utf8_next(s, q))) break; i = q; }
    return i;
}
}  // namespace

void TextBox::set_text(const std::string& t) {
    text_ = t;
    caret_ = anchor_ = text_.size();
    invalidate();
}

// Masked text uses one bullet per code point, so byte offsets are mapped through code-point counts.
std::string TextBox::shown() const {
    if (!password) return text_;
    std::string out;
    for (size_t i = 0; i < text_.size();) { dge::utf8_next(text_, i); out += "\xE2\x80\xA2"; }
    return out;
}

namespace {
size_t to_shown(const std::string& s, size_t byte, bool pw) {
    if (!pw) return byte;
    size_t n = 0;
    for (size_t i = 0; i < byte && i < s.size(); n++) dge::utf8_next(s, i);
    return n * 3;
}
size_t from_shown(const std::string& s, size_t shown_byte, bool pw) {
    if (!pw) return shown_byte;
    size_t i = 0;
    for (size_t n = 0; n < shown_byte / 3 && i < s.size(); n++) dge::utf8_next(s, i);
    return i;
}
}  // namespace

void TextBox::size_hint(int& w, int& h) const {
    w = 160;
    h = theme().button_h;
}

void TextBox::paint(Canvas& c) {
    const Theme& t = theme();
    dge::Font& f = ui_font();
    draw_input_face(c, {0, 0, rect.w, rect.h}, has_focus(), enabled && !read_only);
    std::string s = shown();
    const int pad = 6, inner = rect.w - 2 * pad, ty = (rect.h - f.line_height()) / 2;
    int cx = f.offset_of(s, to_shown(text_, caret_, password));
    if (cx - scroll_ > inner) scroll_ = cx - inner;
    if (cx - scroll_ < 0) scroll_ = cx;
    c.push_clip({pad - 1, 0, inner + 2, rect.h});
    if (anchor_ != caret_ && has_focus()) {
        size_t a = std::min(anchor_, caret_), b = std::max(anchor_, caret_);
        int x0 = f.offset_of(s, to_shown(text_, a, password)), x1 = f.offset_of(s, to_shown(text_, b, password));
        c.fill_rect({pad + x0 - scroll_, ty, x1 - x0, f.line_height()}, t.selection);
    }
    if (s.empty() && !has_focus()) c.text(placeholder, pad, ty, t.text_disabled, f);
    else c.text(s, pad - scroll_, ty, enabled ? t.text : t.text_disabled, f);
    if (has_focus() && blink_on_ && !read_only) c.vline(pad + cx - scroll_, ty, ty + f.line_height(), t.text);
    c.pop_clip();
}

bool TextBox::on_mouse(const Event& e) {
    auto pos_at = [&](int x) { return from_shown(text_, ui_font().hit(shown(), x - 6 + scroll_), password); };
    if (e.type == T::MouseDown && e.button == 1) {
        take_focus();
        if (e.clicks >= 2) { select_all(); return true; }
        caret_ = pos_at(e.x);
        if (!(e.mods & dge::ModShift)) anchor_ = caret_;
        dragging_ = true;
        if (Host* h = host()) h->capture(this);
        blink_on_ = true;
        invalidate();
        return true;
    }
    if (e.type == T::MouseMove && dragging_) { caret_ = pos_at(e.x); invalidate(); return true; }
    if (e.type == T::MouseUp && dragging_) {
        dragging_ = false;
        if (Host* h = host()) h->capture(nullptr);
        return true;
    }
    return false;
}

bool TextBox::erase_selection() {
    if (anchor_ == caret_) return false;
    size_t a = std::min(anchor_, caret_), b = std::max(anchor_, caret_);
    text_.erase(a, b - a);
    caret_ = anchor_ = a;
    return true;
}

void TextBox::insert(const std::string& s) {
    if (read_only) return;
    undo_ = text_;
    erase_selection();
    std::string clean;
    for (char ch : s) if (ch != '\n' && ch != '\r') clean += ch;  // single line
    text_.insert(caret_, clean);
    caret_ = anchor_ = caret_ + clean.size();
    changed();
}

void TextBox::changed() {
    blink_on_ = true;
    invalidate();
    if (on_change) on_change(text_);
}

bool TextBox::on_text(const Event& e) {
    if (e.text.empty()) return false;
    insert(e.text);
    return true;
}

bool TextBox::on_key(const Event& e) {
    if (e.type != T::KeyDown) return false;
    const bool shift = e.mods & dge::ModShift, ctrl = e.mods & dge::ModCtrl;
    auto move = [&](size_t to) { caret_ = to; if (!shift) anchor_ = caret_; blink_on_ = true; invalidate(); return true; };
    Host* h = host();
    switch (e.key) {
        case Key::Left:
            if (!shift && anchor_ != caret_) return move(std::min(anchor_, caret_));
            return move(ctrl ? word_left(text_, caret_) : (caret_ ? dge::utf8_prev(text_, caret_) : 0));
        case Key::Right: {
            if (!shift && anchor_ != caret_) return move(std::max(anchor_, caret_));
            size_t i = caret_;
            if (ctrl) i = word_right(text_, i);
            else if (i < text_.size()) dge::utf8_next(text_, i);
            return move(i);
        }
        case Key::Home: return move(0);
        case Key::End: return move(text_.size());
        case Key::Backspace:
            if (read_only) return true;
            undo_ = text_;
            if (!erase_selection() && caret_ > 0) {
                size_t p = ctrl ? word_left(text_, caret_) : dge::utf8_prev(text_, caret_);
                text_.erase(p, caret_ - p);
                caret_ = anchor_ = p;
            }
            changed();
            return true;
        case Key::Delete:
            if (read_only) return true;
            undo_ = text_;
            if (!erase_selection() && caret_ < text_.size()) {
                size_t q = caret_;
                if (ctrl) q = word_right(text_, q); else dge::utf8_next(text_, q);
                text_.erase(caret_, q - caret_);
            }
            changed();
            return true;
        case Key::Enter:
            if (on_enter) on_enter(text_);
            return bool(on_enter);
        case Key::Char:
            if (!ctrl) return false;  // printable input arrives as a Text event
            switch (e.ch) {
                case 'a': select_all(); return true;
                case 'c': case 'x':
                    if (anchor_ != caret_ && h && !password) {
                        size_t a = std::min(anchor_, caret_);
                        h->clipboard_set(text_.substr(a, std::max(anchor_, caret_) - a));
                        if (e.ch == 'x' && !read_only) { undo_ = text_; erase_selection(); changed(); }
                    }
                    return true;
                case 'v': if (h) insert(h->clipboard_get()); return true;
                case 'z':
                    if (!read_only) { std::swap(text_, undo_); caret_ = anchor_ = text_.size(); changed(); }
                    return true;
                default: return false;
            }
        default: return false;
    }
}

void TextBox::on_focus(bool in) {
    if (in) blink_on_ = true;
    else { anchor_ = caret_; dragging_ = false; }
    invalidate();
}

void TextBox::tick(double now_ms) {
    if (!has_focus()) return;
    if (now_ms - blink_t_ >= 530) {
        blink_t_ = now_ms;
        blink_on_ = !blink_on_;
        invalidate();
    }
}

}  // namespace ui
