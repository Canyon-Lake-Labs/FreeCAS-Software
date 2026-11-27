// A top-level window: a frame (title bar, caption buttons, resize border) around a widget tree.
// The window implements ui::Host for its tree and owns an offscreen surface the compositor blits;
// the surface is only repainted when something in the tree invalidates.
#pragma once
#include <functional>
#include <memory>
#include <string>

#include "widget.hpp"

namespace wm {

using dge::Image;
using dge::Rect;
using ui::Widget;
using ui::WidgetPtr;

class WindowManager;

enum class State { Normal, Minimized, Maximized, SnapLeft, SnapRight };
enum class Layer { Desktop, Normal, Top };  // z-order bands; activation never crosses bands

// Which part of the frame a screen point is over.
enum class Part { None, Client, Title, Close, Max, Min, Left, Right, Top, Bottom, TopLeft, TopRight, BottomLeft, BottomRight };

class Window : public ui::Host {
public:
    Window(WindowManager& wm, int id, std::string title, WidgetPtr root, Rect frame);
    ~Window() override;

    const int id;
    std::string title, icon;  // icon: procedural icon id drawn by the shell
    std::string app;          // owning app id (for the task manager and taskbar grouping)
    Rect frame;               // outer frame in screen coordinates (excluding the shadow)
    Rect restore;             // frame to return to from maximized/snapped
    State state = State::Normal;
    State before_min = State::Normal;  // state to return to when un-minimized
    bool resizable = true, minimizable = true, maximizable = true, frameless = false;
    // Shell surfaces (desktop icons, taskbar) are frameless windows on their own layer.
    Layer layer = Layer::Normal;
    bool skip_taskbar = false, no_activate = false;
    bool glass_client = false;  // frameless only: blur what is behind the transparent client
    int min_w = 200, min_h = 120;
    std::function<bool()> on_close;   // return false to veto closing (unsaved changes)
    std::function<void()> on_resize;  // after the client area changed size
    std::function<void()> on_destroy; // once, after leaving the window list (any path: close, kill, destroy)

    // Animation: 0 = hidden (minimized/closing), 1 = fully shown. `anim_to` is the target.
    float anim = 0.0f, anim_to = 1.0f;
    bool closing = false;

    WidgetPtr root() const { return root_; }
    Rect client() const;          // client area in screen coordinates
    Part part_at(int x, int y) const;
    bool active() const;

    // Repaints the tree into the surface if dirty. Returns true if it painted.
    bool render();
    const Image& surface() const { return surface_; }
    bool dirty() const { return dirty_; }
    void relayout();  // after frame changes

    // Event entry points, called by the window manager in client-local coordinates.
    void mouse(const dge::Event& e);  // e.x/e.y are client-local
    void key(const dge::Event& e);
    void text(const dge::Event& e);
    void leave();  // pointer left the client area

    // ui::Host
    void invalidate() override;
    void set_focus(Widget* w) override;
    Widget* focus() const override { return focus_.lock().get(); }
    void capture(Widget* w) override;
    void popup(WidgetPtr w, int screen_x, int screen_y) override;
    void close_popup() override;
    void clipboard_set(const std::string& s) override;
    std::string clipboard_get() override;
    int screen_x() const override { return client().x; }
    int screen_y() const override { return client().y; }

    Widget* captured() const { return capture_.lock().get(); }

private:
    WindowManager& wm_;
    WidgetPtr root_;
    Image surface_;
    bool dirty_ = true;
    std::weak_ptr<Widget> focus_, capture_, hover_;
    void set_hover(Widget* w);
};

// Caption button rects (Close, Max, Min) in screen coordinates; empty if the button is hidden.
Rect caption_rect(const Window& w, Part p);

// Shared by windows and popups. Mouse coordinates are in the root's parent space (client-local
// for windows, screen for popups). Unhandled events bubble from the hit widget to its parents.
bool deliver_mouse(Widget& root, Widget* capture, std::weak_ptr<Widget>& hover, const dge::Event& e);
bool deliver_bubble(Widget* from, const dge::Event& e);  // key/text events up the parent chain

}  // namespace wm
