#include "menu.hpp"

#include <algorithm>

namespace ui {

using T = Event::Type;

namespace {
constexpr int kSepH = 9, kPad = 4;
}

MenuItem item(std::string text, std::function<void()> action, std::string shortcut) {
    MenuItem m;
    m.text = std::move(text);
    m.action = std::move(action);
    m.shortcut = std::move(shortcut);
    return m;
}

// ---- Menu ---------------------------------------------------------------------------------------

Menu::Menu(std::vector<MenuItem> items) : items(std::move(items)) { focusable = true; }

int Menu::item_y(int i) const {
    int y = kPad;
    for (int k = 0; k < i; k++) y += items[k].separator ? kSepH : theme().row_h + 2;
    return y;
}

int Menu::item_at(int y) const {
    for (int i = 0; i < int(items.size()); i++) {
        int y0 = item_y(i), h = items[i].separator ? kSepH : theme().row_h + 2;
        if (y >= y0 && y < y0 + h) return items[i].separator ? -1 : i;
    }
    return -1;
}

void Menu::size_hint(int& w, int& h) const {
    int tw = 0, sw = 0;
    for (auto& m : items) {
        tw = std::max(tw, ui_font().measure(m.text));
        sw = std::max(sw, ui_font().measure(m.shortcut));
    }
    w = std::max(160, 28 + tw + (sw ? sw + 24 : 0) + 24);
    h = item_y(int(items.size())) + kPad;
}

void Menu::paint(Canvas& c) {
    const Theme& t = theme();
    dge::RectF r(0.5f, 0.5f, rect.w - 1.0f, rect.h - 1.0f);
    c.fill_round_rect(r, 4, t.menu_bg);
    c.stroke_round_rect(r, 4, 1, t.separator);
    for (int i = 0; i < int(items.size()); i++) {
        const MenuItem& m = items[i];
        int y = item_y(i);
        if (m.separator) { c.hline(8, rect.w - 8, y + kSepH / 2, t.separator); continue; }
        int h = t.row_h + 2;
        bool hot = i == current && m.enabled;
        if (hot) c.fill_round_rect(dge::RectF(3, float(y), rect.w - 6.0f, float(h)), 3, t.selection);
        Color fg = !m.enabled ? t.text_disabled : hot ? t.selection_text : t.text;
        if (m.checked) {
            float cx = 13, cy = y + h / 2.0f;
            c.polyline({{cx - 4, cy}, {cx - 1, cy + 3}, {cx + 4, cy - 3}}, 1.6f, fg);
        }
        c.text_in(m.text, {26, y, rect.w - 50, h}, fg, ui_font());
        if (!m.shortcut.empty())
            c.text_in(m.shortcut, {26, y, rect.w - 42, h}, hot ? fg : t.text_dim, ui_font(), dge::Align::Right);
        if (!m.submenu.empty()) {
            float ax = rect.w - 14.0f, ay = y + h / 2.0f;
            c.polyline({{ax - 2, ay - 4}, {ax + 2, ay}, {ax - 2, ay + 4}}, 1.4f, fg);
        }
    }
}

void Menu::activate(int i) {
    if (i < 0 || i >= int(items.size()) || items[i].separator || !items[i].enabled) return;
    current = i;
    invalidate();
    if (!items[i].submenu.empty()) {
        Rect sr = screen_rect();
        show(*this, items[i].submenu, sr.x + rect.w - 4, sr.y + item_y(i) - kPad);
        return;
    }
    auto action = items[i].action;  // closing the popup may destroy this menu
    if (Host* h = host()) h->close_popup();
    if (action) action();
}

void Menu::move(int dir) {
    int n = int(items.size());
    for (int k = 1; k <= n; k++) {
        int i = ((current < 0 ? (dir > 0 ? -1 : n) : current) + dir * k % n + n) % n;
        if (!items[i].separator && items[i].enabled) { current = i; invalidate(); return; }
    }
}

bool Menu::on_mouse(const Event& e) {
    int i = item_at(e.y);
    if (e.type == T::MouseMove) {
        if (i != current) { current = i; invalidate(); }
        return true;
    }
    if (e.type == T::MouseUp && e.button == 1) { activate(i); return true; }
    return e.type == T::MouseDown;
}

bool Menu::on_key(const Event& e) {
    if (e.type != T::KeyDown) return false;
    switch (e.key) {
        case Key::Up: move(-1); return true;
        case Key::Down: move(1); return true;
        case Key::Enter: case Key::Space: activate(current); return true;
        case Key::Right:
            if (current >= 0 && !items[current].submenu.empty()) activate(current);
            return true;
        case Key::Escape: case Key::Left:
            if (Host* h = host()) h->close_popup();
            return true;
        default: return false;
    }
}

std::shared_ptr<Menu> Menu::show(Widget& from, std::vector<MenuItem> items, int sx, int sy) {
    auto m = std::make_shared<Menu>(std::move(items));
    int w, h;
    m->size_hint(w, h);
    m->rect = {0, 0, w, h};
    if (Host* host = from.host()) host->popup(m, sx, sy);
    return m;
}

// ---- MenuBar ------------------------------------------------------------------------------------

int MenuBar::entry_w(int i) const { return ui_font().measure(menus[i].title) + 18; }

int MenuBar::entry_x(int i) const {
    int x = 2;
    for (int k = 0; k < i; k++) x += entry_w(k);
    return x;
}

void MenuBar::paint(Canvas& c) {
    const Theme& t = theme();
    c.fill_rect({0, 0, rect.w, rect.h}, t.panel_bg);
    c.hline(0, rect.w, rect.h - 1, t.separator);
    for (int i = 0; i < int(menus.size()); i++) {
        Rect r{entry_x(i), 1, entry_w(i), rect.h - 3};
        if (i == open_ || i == hot_) c.fill_round_rect(dge::RectF(r), 3, i == open_ ? t.selection : t.button_hover_top);
        c.text_in(menus[i].title, r, i == open_ ? t.selection_text : t.text, ui_font(), dge::Align::Center);
    }
}

void MenuBar::open(int i) {
    if (i < 0 || i >= int(menus.size())) return;
    open_ = i;
    invalidate();
    Rect sr = screen_rect();
    auto m = Menu::show(*this, menus[i].items, sr.x + entry_x(i), sr.y + rect.h - 1);
    m->on_closed = [this] { open_ = -1; invalidate(); };  // the wm closes popups before their owner window
}

bool MenuBar::on_mouse(const Event& e) {
    int over = -1;
    for (int i = 0; i < int(menus.size()); i++)
        if (e.x >= entry_x(i) && e.x < entry_x(i) + entry_w(i)) over = i;
    if (e.type == T::MouseMove && over != hot_) { hot_ = over; invalidate(); return true; }
    if (e.type == T::MouseDown && e.button == 1 && over >= 0) { open(over); return true; }
    return false;
}

}  // namespace ui
