// TextArea: a multi-line plain-text editor in the monospace font. Positions are (line, byte column).
// Used by Notepad, Terminal output and the log/report viewers. No word wrap; one level of undo.
#pragma once

#include "controls.hpp"

namespace ui {

struct TextPos {
    int line = 0;
    size_t col = 0;
    bool operator==(const TextPos& o) const { return line == o.line && col == o.col; }
    bool operator!=(const TextPos& o) const { return !(*this == o); }
    bool operator<(const TextPos& o) const { return line < o.line || (line == o.line && col < o.col); }
};

class TextArea : public Widget {
public:
    TextArea() { focusable = true; lines_.push_back({}); }
    std::string text() const;
    void set_text(const std::string& t);   // resets caret, undo and the modified flag
    void append(const std::string& t);     // at the end, then scrolls to it (for logs and terminals)
    int line_count() const { return int(lines_.size()); }
    const std::string& line(int i) const { return lines_.at(i); }
    TextPos caret() const { return caret_; }
    void set_caret(TextPos p, bool extend = false);
    std::string selected_text() const;
    void select_all();
    void insert(const std::string& s);     // replaces the selection
    bool find(const std::string& needle, bool match_case = false);  // next match after the caret, wraps
    int replace_all(const std::string& needle, const std::string& with, bool match_case = false);
    void undo();

    bool read_only = false, modified = false, line_numbers = false;
    std::function<void()> on_change;

    void size_hint(int& w, int& h) const override { w = 320; h = 200; }
    void paint(Canvas& c) override;
    bool on_mouse(const Event& e) override;
    bool on_key(const Event& e) override;
    bool on_text(const Event& e) override;
    void on_focus(bool in) override;
    void tick(double now_ms) override;

private:
    TextPos clamp(TextPos p) const;
    TextPos pos_at(int x, int y) const;
    bool erase_selection();
    void changed();
    void ensure_visible();
    int gutter() const;
    int visible_lines() const;
    std::vector<std::string> lines_, undo_;
    TextPos caret_, anchor_;
    int scroll_y_ = 0, scroll_x_ = 0;
    int want_x_ = -1;  // remembered pixel column for Up/Down
    bool blink_on_ = true, dragging_ = false;
    double blink_t_ = 0;
};

}  // namespace ui
