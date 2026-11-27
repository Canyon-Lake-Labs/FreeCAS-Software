// The desktop shell: the app registry, taskbar (task buttons, live previews, tray, clock), start
// menu (search, pinned, recent, all apps, power), notification toasts and procedural icons. Shell
// surfaces are frameless wm windows on their own layers, so they composite like everything else.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "wm.hpp"

namespace shell {

using dge::Canvas;
using dge::Color;
using dge::Rect;

struct AppInfo {
    std::string id, name, icon, category, description;
    std::function<void()> launch;
    std::vector<std::string> keywords;  // extra search terms
    bool hidden = false;                // registered but not listed in the start menu
};

// A notification area entry. `paint` draws a 16x16 glyph; `click` gets the icon's screen rect.
struct TrayItem {
    std::string id, tip;
    std::function<void(Canvas&, Rect)> paint;
    std::function<void(Rect)> click;
};

enum class Power { LogOff, Restart, ShutDown, Lock };

class Shell {
public:
    explicit Shell(wm::WindowManager& m);
    ~Shell();
    static Shell* instance();  // the live shell, or nullptr
    wm::WindowManager& wm() { return wm_; }

    // App registry. launch() records the app in the recent list (registry: Shell\Recent).
    void add_app(AppInfo a);
    const std::vector<AppInfo>& apps() const { return apps_; }
    const AppInfo* app(const std::string& id) const;
    bool launch(const std::string& id);
    std::vector<std::string> recent() const;  // most recent first, at most 8
    std::vector<std::string> pinned() const;  // registry: Shell\Pinned (array of app ids)
    void set_pinned(const std::string& id, bool on);
    // Case-insensitive match on name, id, category and keywords; prefix matches rank first.
    std::vector<const AppInfo*> search(const std::string& q) const;

    // Creates the taskbar surface and reserves its height. Call once, after the apps are added.
    void build();
    void rebuild();  // after a theme change or resize
    void toggle_start();
    void add_tray(TrayItem t);
    const std::vector<TrayItem>& tray() const { return tray_; }

    // Toasts stack above the tray and fade out after `ms`. kind: 0 info, 1 ok, 2 warning, 3 error.
    void notify(const std::string& title, const std::string& body, int kind = 0, double ms = 5000);
    int toast_count() const { return int(toasts_.size()); }

    // Global keys (Super opens start, Super+D shows the desktop). Returns true if consumed.
    bool hotkey(const dge::Event& e);
    void tick(double now_ms);
    void show_desktop();  // minimizes everything, or restores what it minimized

    bool auto_hide() const;
    void set_auto_hide(bool on);
    bool taskbar_hidden() const { return hidden_; }
    wm::Window* taskbar() const { return taskbar_; }

    std::function<void(Power)> on_power;
    std::string user = "user";

private:
    struct Toast { std::string title, body; int kind; double ms, born; wm::Window* win; };
    void layout_toasts();
    void place_taskbar(bool hidden);

    wm::WindowManager& wm_;
    std::vector<AppInfo> apps_;
    std::vector<TrayItem> tray_;
    std::vector<Toast> toasts_;
    std::vector<int> desktop_minimized_;  // window ids minimized by show_desktop()
    wm::Window* taskbar_ = nullptr;
    std::shared_ptr<ui::Widget> bar_;
    std::weak_ptr<ui::Widget> start_;  // the open start menu; the popup stack owns it
    bool hidden_ = false;
    double now_ = 0, pointer_low_since_ = -1;
    int watch_ = 0;
    std::function<bool(const dge::Event&)> prev_hotkey_;
};

// Shell widgets, defined in taskbar.cpp and startmenu.cpp.
std::shared_ptr<ui::Widget> make_taskbar(Shell& s);
std::shared_ptr<ui::Widget> make_start_menu(Shell& s);
void set_start_open(ui::Widget& taskbar, bool open);  // orb highlight while the menu is up
void focus_start_search(ui::Widget& menu);
std::shared_ptr<ui::Widget> make_toast(const std::string& title, const std::string& body, int kind,
                                       std::function<void()> on_click);

// Procedural icons (icons.cpp): crisp vector glyphs at any size, so no image assets are needed.
// Unknown ids get a generic application icon.
void draw_icon(Canvas& c, const std::string& id, Rect r);
void draw_start_orb(Canvas& c, Rect r, bool hover, bool open);

}  // namespace shell
