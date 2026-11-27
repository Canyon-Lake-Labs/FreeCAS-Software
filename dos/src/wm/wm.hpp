// The window manager and compositor. Windows live in one list in z-order (back to front, grouped
// by Layer). Each frame, damaged screen areas are recomposited: wallpaper, then every visible
// window's shadow, glass frame (live blur of what is beneath it) and cached client surface, then
// the popup stack. Everything is CPU rendering through dge::Canvas; there is no GPU path.
#pragma once
#include <functional>
#include <memory>
#include <vector>

#include "window.hpp"

namespace wm {

struct Popup {
    WidgetPtr w;
    Window* owner;
    std::unique_ptr<ui::Host> host;  // per-popup host (screen-space coordinates)
    std::weak_ptr<Widget> hover;
};

class WindowManager {
public:
    WindowManager(int w, int h);
    ~WindowManager();

    int width() const { return w_; }
    int height() const { return h_; }
    void resize(int w, int h);
    int reserved_bottom = 0;  // taskbar height, excluded from the work area
    Rect work_area() const { return {0, 0, w_, h_ - reserved_bottom}; }

    // Creates a window with a client area of cw x ch. x/y < 0 = cascade from the last window.
    Window* create(std::string title, WidgetPtr root, int cw, int ch, int x = -1, int y = -1);
    // A frameless shell surface (taskbar, desktop, toast) at an exact screen rect. Never activated
    // by clicks and never shown on the taskbar.
    Window* create_surface(WidgetPtr root, Rect frame, Layer layer);
    void close(Window* w);    // asks on_close, then animates out and destroys
    void destroy(Window* w);  // immediate, no veto
    void activate(Window* w);
    Window* active() const { return active_; }
    Window* find(int id) const;
    const std::vector<std::unique_ptr<Window>>& windows() const { return wins_; }

    void minimize(Window* w);
    void restore(Window* w);
    void toggle_maximize(Window* w);
    void snap(Window* w, State s);  // SnapLeft / SnapRight / Maximized
    void set_frame(Window* w, Rect frame);

    // Popup stack. Opening a popup from a non-popup widget replaces the stack.
    void popup(WidgetPtr w, int sx, int sy, Window* owner, bool from_popup);
    void close_popups();
    void close_popups_of(Window* owner);
    bool has_popup() const { return !popups_.empty(); }

    // Input from the presenter, in screen coordinates.
    void dispatch(const dge::Event& e);
    std::function<bool(const dge::Event&)> on_hotkey;  // global keys, seen before windows
    std::function<void()> on_windows_changed;           // taskbar refresh hook
    std::function<void(Window*, int, int)> on_title_menu;  // right-click on a title bar (screen x/y)
    // Pointer shape the presenter should show: 0 arrow, 1 move, 2 h-resize, 3 v-resize,
    // 4 nw-se resize, 5 ne-sw resize.
    int cursor = 0;
    int pointer_x = -1, pointer_y = -1;  // last pointer position seen by dispatch()
    Part hover_part() const { return hover_part_; }
    Window* hover_window() const { return hover_win_; }

    // Runs `fn` at the start of the next tick. Use it to close a window from inside one of its own
    // widget callbacks, where destroying the tree immediately would free the running handler.
    void post(std::function<void()> fn) { posted_.push_back(std::move(fn)); }
    // Advances animations and runs posted calls; returns true while anything is moving.
    bool tick(double now_ms);
    // Recomposites damaged areas into `frame` (resized to the screen). Returns false if nothing
    // was damaged. `damage` receives the rects that changed, for the presenter.
    bool composite(Image& frame, std::vector<Rect>* damage = nullptr);
    void damage(Rect r);
    void damage_all() { damage({0, 0, w_, h_}); }

    void set_wallpaper(Image img);
    std::string clipboard;
    dge::DrawStats last_stats;  // from the most recent composite, for diagnostics
    int composites = 0;

    // Geometry helpers shared with Window.
    Rect client_of(const Window& w) const;
    Rect visual_frame(const Window& w) const;  // frame scaled by the open/minimize animation

private:
    friend class Window;
    int w_, h_;
    std::vector<std::unique_ptr<Window>> wins_;
    std::vector<Popup> popups_;
    Window* active_ = nullptr;
    Window* hover_win_ = nullptr;
    int next_id_ = 1, cascade_ = 0;
    Rect damage_;
    Image wallpaper_;
    unsigned theme_gen_ = 0;
    double now_ = 0;
    std::vector<std::function<void()>> posted_;

    // Frame drag/resize state.
    Window* drag_ = nullptr;
    Part drag_part_ = Part::None;
    int drag_x_ = 0, drag_y_ = 0;
    Rect drag_start_;
    State snap_preview_ = State::Normal;
    Part hover_part_ = Part::None;  // caption button under the pointer, for hover highlight
    Window* hover_frame_ = nullptr;  // window whose caption button is hovered
    bool drag_moved_ = false;

    Window* window_at(int x, int y) const;
    void raise(Window* w);
    void frame_mouse(Window* w, Part p, const dge::Event& e);
    void drag_move(const dge::Event& e);
    bool popup_mouse(const dge::Event& e);
    void popup_key(const dge::Event& e);
    void paint_window(dge::Canvas& c, Window& w);
    void paint_frame(dge::Canvas& c, Window& w, Rect vf);
    Rect snap_rect(State s) const;
    void changed();
};

}  // namespace wm
