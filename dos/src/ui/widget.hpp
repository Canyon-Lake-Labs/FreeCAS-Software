// Retained widget tree. Each widget has a rect relative to its parent, paints itself with a Canvas
// whose offset is already its own origin, and receives events in local coordinates.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "present.hpp"
#include "theme.hpp"

namespace ui {

using dge::Canvas;
using dge::Event;
using dge::Key;
using dge::Rect;

class Widget;
using WidgetPtr = std::shared_ptr<Widget>;

// Implemented by the window that hosts a widget tree (wm::Window); lets widgets ask for repaints,
// grab focus or the pointer, and open popups without knowing about the compositor.
class Host {
public:
    virtual ~Host() = default;
    virtual void invalidate() = 0;
    virtual void set_focus(Widget* w) = 0;
    virtual Widget* focus() const = 0;
    virtual void capture(Widget* w) = 0;  // nullptr releases
    virtual void popup(WidgetPtr w, int screen_x, int screen_y) = 0;
    virtual void close_popup() = 0;
    virtual void clipboard_set(const std::string& s) = 0;
    virtual std::string clipboard_get() = 0;
    virtual int screen_x() const = 0;  // host content origin on screen
    virtual int screen_y() const = 0;
};

class Widget : public std::enable_shared_from_this<Widget> {
public:
    virtual ~Widget() = default;

    Rect rect;            // relative to parent
    bool visible = true, enabled = true, focusable = false;
    int stretch = 0;      // share of leftover space in Box layouts (0 = fixed preferred size)
    int pref_w = 0, pref_h = 0;  // 0 = use size_hint()
    std::string tooltip;

    Widget* parent() const { return parent_; }
    const std::vector<WidgetPtr>& children() const { return children_; }
    template <class T, class... A> std::shared_ptr<T> add(A&&... a) {
        auto w = std::make_shared<T>(std::forward<A>(a)...);
        add_child(w);
        return w;
    }
    void add_child(WidgetPtr w);
    void remove_child(Widget* w);
    void clear_children();

    Host* host() const;
    void set_host(Host* h) { host_ = h; }
    void invalidate() { if (Host* h = host()) h->invalidate(); }
    bool has_focus() const { Host* h = host(); return h && h->focus() == this; }
    void take_focus() { if (Host* h = host()) h->set_focus(this); }
    bool hovered() const { return hover_; }
    Rect screen_rect() const;  // rect in screen coordinates

    // Overridables
    virtual void size_hint(int& w, int& h) const { w = pref_w; h = pref_h; }
    virtual void layout() {}  // position children inside rect.w x rect.h
    virtual void paint(Canvas& c) { (void)c; }
    virtual void paint_over(Canvas& c) { (void)c; }  // after children (focus rings, overlays)
    virtual bool on_mouse(const Event& e) { (void)e; return false; }  // local coords; true = handled
    virtual bool on_key(const Event& e) { (void)e; return false; }
    virtual bool on_text(const Event& e) { (void)e; return false; }
    virtual void on_hover(bool in) { hover_ = in; invalidate(); }
    virtual void on_focus(bool in) { (void)in; invalidate(); }
    virtual void tick(double now_ms) { (void)now_ms; }  // animation hook, called every frame

    // Tree operations used by the host
    void paint_tree(Canvas& c);
    void layout_tree();
    Widget* hit(int x, int y);  // deepest visible, enabled child under local point
    void tick_tree(double now_ms);
    void preferred(int& w, int& h) const;
    Widget* next_focusable(Widget* from, bool backward);

protected:
    Widget* parent_ = nullptr;
    Host* host_ = nullptr;
    std::vector<WidgetPtr> children_;
    bool hover_ = false;
};

// Vertical or horizontal box layout with spacing and margins; children with stretch share space.
class Box : public Widget {
public:
    explicit Box(bool vertical = true, int spacing = 6, int margin = 0) : vertical_(vertical), spacing_(spacing), margin_(margin) {}
    void layout() override;
    void size_hint(int& w, int& h) const override;
    void set_margin(int m) { margin_ = m; }
    void set_spacing(int s) { spacing_ = s; }
    std::function<void(Canvas&, Rect)> background;  // optional painter
    std::function<bool(const Event&)> keys;         // optional: keys bubbling up from children (app shortcuts)

    void paint(Canvas& c) override { if (background) background(c, {0, 0, rect.w, rect.h}); }
    bool on_key(const Event& e) override { return keys && keys(e); }

private:
    bool vertical_;
    int spacing_, margin_;
};

class Spacer : public Widget {
public:
    explicit Spacer(int stretch_ = 1) { stretch = stretch_; }
};

// Paints a callback: the escape hatch for app-specific drawing (charts, canvases, previews).
class Custom : public Widget {
public:
    std::function<void(Canvas&, Rect)> on_paint;
    std::function<bool(const Event&)> on_mouse_fn, on_key_fn;
    void paint(Canvas& c) override { if (on_paint) on_paint(c, {0, 0, rect.w, rect.h}); }
    bool on_mouse(const Event& e) override { return on_mouse_fn && on_mouse_fn(e); }
    bool on_key(const Event& e) override { return on_key_fn && on_key_fn(e); }
};

dge::Font& ui_font();
dge::Font& ui_bold();
dge::Font& mono_font();

}  // namespace ui
