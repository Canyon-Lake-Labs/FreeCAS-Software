// TextArea editing model: text in and out, selection, insert/erase, find and replace, undo.
// Painting and input handling are in textarea_view.cpp.
#include "textarea.hpp"

#include <algorithm>

namespace ui {

std::string TextArea::text() const {
    std::string out;
    for (size_t i = 0; i < lines_.size(); i++) {
        if (i) out += '\n';
        out += lines_[i];
    }
    return out;
}

void TextArea::set_text(const std::string& t) {
    lines_.clear();
    std::string cur;
    for (char ch : t) {
        if (ch == '\r') continue;
        if (ch == '\n') { lines_.push_back(cur); cur.clear(); }
        else cur += ch;
    }
    lines_.push_back(cur);
    caret_ = anchor_ = {};
    undo_.clear();
    scroll_y_ = scroll_x_ = 0;
    modified = false;
    invalidate();
}

void TextArea::append(const std::string& t) {
    caret_ = anchor_ = {int(lines_.size()) - 1, lines_.back().size()};
    bool ro = read_only;
    read_only = false;
    insert(t);
    read_only = ro;
}

TextPos TextArea::clamp(TextPos p) const {
    p.line = std::clamp(p.line, 0, int(lines_.size()) - 1);
    p.col = std::min(p.col, lines_[p.line].size());
    return p;
}

void TextArea::set_caret(TextPos p, bool extend) {
    caret_ = clamp(p);
    if (!extend) anchor_ = caret_;
    blink_on_ = true;
    ensure_visible();
    invalidate();
}

std::string TextArea::selected_text() const {
    TextPos a = std::min(anchor_, caret_), b = std::max(anchor_, caret_);
    if (a == b) return {};
    if (a.line == b.line) return lines_[a.line].substr(a.col, b.col - a.col);
    std::string out = lines_[a.line].substr(a.col);
    for (int l = a.line + 1; l < b.line; l++) out += "\n" + lines_[l];
    return out + "\n" + lines_[b.line].substr(0, b.col);
}

void TextArea::select_all() {
    anchor_ = {};
    caret_ = {int(lines_.size()) - 1, lines_.back().size()};
    invalidate();
}

bool TextArea::erase_selection() {
    if (anchor_ == caret_) return false;
    TextPos a = std::min(anchor_, caret_), b = std::max(anchor_, caret_);
    lines_[a.line] = lines_[a.line].substr(0, a.col) + lines_[b.line].substr(b.col);
    lines_.erase(lines_.begin() + a.line + 1, lines_.begin() + b.line + 1);
    caret_ = anchor_ = a;
    return true;
}

void TextArea::insert(const std::string& s) {
    if (read_only) return;
    undo_ = lines_;
    erase_selection();
    std::string tail = lines_[caret_.line].substr(caret_.col);
    lines_[caret_.line].erase(caret_.col);
    for (char ch : s) {
        if (ch == '\r') continue;
        if (ch == '\n') {
            lines_.insert(lines_.begin() + caret_.line + 1, std::string());
            caret_ = {caret_.line + 1, 0};
        } else {
            lines_[caret_.line] += ch;
            caret_.col++;
        }
    }
    lines_[caret_.line] += tail;
    anchor_ = caret_;
    changed();
}

void TextArea::changed() {
    modified = true;
    blink_on_ = true;
    want_x_ = -1;
    ensure_visible();
    invalidate();
    if (on_change) on_change();
}

void TextArea::undo() {
    if (read_only || undo_.empty()) return;
    std::swap(lines_, undo_);
    caret_ = anchor_ = clamp(caret_);
    changed();
}

namespace {
// ASCII-only case folding keeps byte offsets identical between the folded and original line.
std::string fold(std::string s, bool match_case) {
    if (!match_case)
        for (char& ch : s) if (ch >= 'A' && ch <= 'Z') ch = char(ch - 'A' + 'a');
    return s;
}
}  // namespace

bool TextArea::find(const std::string& needle, bool match_case) {
    if (needle.empty() || needle.find('\n') != std::string::npos) return false;
    std::string n = fold(needle, match_case);
    TextPos from = std::max(anchor_, caret_);
    const int count = int(lines_.size());
    for (int k = 0; k <= count; k++) {  // one extra pass covers the caret line's head after wrapping
        int l = (from.line + k) % count;
        size_t start = k == 0 ? from.col : 0;
        size_t hit = fold(lines_[l], match_case).find(n, start);
        if (hit == std::string::npos || (k == count && !(TextPos{l, hit} < from))) continue;
        anchor_ = {l, hit};
        caret_ = {l, hit + needle.size()};
        ensure_visible();
        invalidate();
        return true;
    }
    return false;
}

int TextArea::replace_all(const std::string& needle, const std::string& with, bool match_case) {
    if (read_only || needle.empty() || needle.find('\n') != std::string::npos ||
        with.find('\n') != std::string::npos)
        return 0;  // replacements stay within a line
    std::string n = fold(needle, match_case);
    int hits = 0;
    std::vector<std::string> before = lines_;
    for (auto& line : lines_) {
        std::string out, f = fold(line, match_case);
        size_t i = 0;
        for (size_t p; (p = f.find(n, i)) != std::string::npos; i = p + needle.size(), hits++)
            out += line.substr(i, p - i) + with;
        line = out + line.substr(i);
    }
    if (!hits) return 0;
    undo_ = before;
    caret_ = anchor_ = clamp(caret_);
    changed();
    return hits;
}

}  // namespace ui
