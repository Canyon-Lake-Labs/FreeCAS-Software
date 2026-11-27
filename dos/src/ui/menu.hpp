// Popup menus, context menus and the menu bar. Menus are opened through Host::popup; the window
// manager keeps a popup stack, so a submenu opened from inside a popup stacks on top of it and
// Host::close_popup() dismisses the whole chain.
#pragma once
#include "controls.hpp"

namespace ui {

struct MenuItem {
    std::string text, shortcut;  // shortcut is display text only ("Ctrl+S"); apps bind keys themselves
    std::function<void()> action;
    bool enabled = true, checked = false, separator = false;
    std::vector<MenuItem> submenu;

    static MenuItem sep() { MenuItem m; m.separator = true; return m; }
    static MenuItem sub(std::string t, std::vector<MenuItem> items) {
        MenuItem m;
        m.text = std::move(t);
        m.submenu = std::move(items);
        return m;
    }
};

MenuItem item(std::string text, std::function<void()> action, std::string shortcut = {});

class Menu : public Widget {
public:
    explicit Menu(std::vector<MenuItem> items);
    ~Menu() override { if (on_closed) on_closed(); }
    std::function<void()> on_closed;  // fires when the host drops the popup
    std::vector<MenuItem> items;
    int current = -1;
    void size_hint(int& w, int& h) const override;
    void paint(Canvas& c) override;
    bool on_mouse(const Event& e) override;
    bool on_key(const Event& e) override;
    void activate(int i);  // run item i, or open its submenu

    // Opens `items` as a popup at screen coordinates from any widget that has a host.
    static std::shared_ptr<Menu> show(Widget& from, std::vector<MenuItem> items, int screen_x, int screen_y);

private:
    int item_at(int y) const;
    int item_y(int i) const;
    void move(int dir);
};

class MenuBar : public Widget {
public:
    struct Entry { std::string title; std::vector<MenuItem> items; };
    std::vector<Entry> menus;
    void size_hint(int& w, int& h) const override { w = 200; h = theme().row_h + 2; }
    void paint(Canvas& c) override;
    bool on_mouse(const Event& e) override;
    void open(int i);
    int open_index() const { return open_; }

private:
    int entry_x(int i) const;
    int entry_w(int i) const;
    int open_ = -1, hot_ = -1;
};

}  // namespace ui
