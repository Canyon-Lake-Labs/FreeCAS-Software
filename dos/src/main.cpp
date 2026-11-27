// DOS: Modern Edition — the desktop host. Boots the FreeCAS++ core, starts the autostart services,
// builds the shell and runs the frame loop: input -> services -> shell -> window manager ->
// compositor -> presenter. Everything renders on the CPU (DGE's software path).
//
//   dos [--size WxH] [--display :0] [--headless] [--frames N] [--screenshot FILE.png]
//
// --headless renders without an X server (for screenshots and smoke tests); it stops after
// --frames frames (default 60). Exit code 3 asks the container supervisor for a restart.
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "apps.hpp"
#include "core.hpp"
#include "present.hpp"
#include "shell.hpp"
#include "theme.hpp"
#include "wm.hpp"

namespace {

double now_ms() {
    using namespace std::chrono;
    return duration<double, std::milli>(steady_clock::now().time_since_epoch()).count();
}

bool parse_size(const char* s, int& w, int& h) {
    return s && std::sscanf(s, "%dx%d", &w, &h) == 2 && w >= 640 && h >= 400 && w <= 7680 && h <= 4320;
}

void load_wallpaper(wm::WindowManager& m) {
    std::string p = dos::Registry::get().str("Desktop\\Wallpaper");
    if (p.find(':') == std::string::npos) return;  // empty, or a classic-shell colour name such as "teal"
    auto real = dos::Drives::get().resolve(p);
    dge::Image img;
    std::string err;
    if (real && dge::load_image(*real, img, &err)) m.set_wallpaper(std::move(img));
    else std::fprintf(stderr, "wallpaper %s: %s\n", p.c_str(), real ? err.c_str() : "bad path");
}

}  // namespace

int main(int argc, char** argv) {
    int w = 1280, h = 800, frames = 60;
    bool headless = false;
    std::string display, shot;
    parse_size(std::getenv("DOS_SIZE"), w, h);
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        const char* v = i + 1 < argc ? argv[i + 1] : nullptr;
        if (a == "--size" && v) { if (!parse_size(v, w, h)) { std::fprintf(stderr, "bad --size %s\n", v); return 2; } ++i; }
        else if (a == "--display" && v) { display = v; ++i; }
        else if (a == "--frames" && v) { frames = std::atoi(v); ++i; }
        else if (a == "--screenshot" && v) { shot = v; ++i; }
        else if (a == "--headless") headless = true;
        else { std::fprintf(stderr, "usage: dos [--size WxH] [--display D] [--headless] [--frames N] [--screenshot F]\n"); return 2; }
    }

    for (const std::string& line : dos::boot_core()) std::printf("%s\n", line.c_str());
    if (!ui::set_theme(dos::Registry::get().str("Desktop\\Theme", "aero"))) ui::set_theme("aero");

    std::unique_ptr<dge::Presenter> out;
    if (!headless) {
        std::string err;
        out = dge::make_x11_presenter(w, h, "DOS: Modern Edition", display, &err);
        if (!out) { std::fprintf(stderr, "no display (%s); use --headless\n", err.c_str()); return 1; }
    } else {
        out = std::make_unique<dge::HeadlessPresenter>(w, h);
    }
    std::printf("presenter: %s %dx%d (software rendering)\n", out->name().c_str(), out->width(), out->height());

    wm::WindowManager m(out->width(), out->height());
    load_wallpaper(m);
    shell::Shell s(m);
    apps::register_apps(s);
    s.build();
    std::vector<std::string> report;
    dos::ServiceManager::get().start_auto(&report);
    for (const std::string& line : report) std::printf("%s\n", line.c_str());

    int exit_code = 0;
    bool running = true;
    s.on_power = [&](shell::Power p) {
        switch (p) {
            case shell::Power::ShutDown: running = false; break;
            case shell::Power::Restart: exit_code = 3; running = false; break;
            case shell::Power::LogOff:  // close every app window; vetoes (unsaved files) still apply
                for (auto& win : m.windows())
                    if (win->layer == wm::Layer::Normal) m.close(win.get());
                break;
            case shell::Power::Lock:
                s.notify("Lock", "There is no lock screen yet; see KNOWN_LIMITATIONS.md.", 2);
                break;
        }
    };
    s.notify("Welcome", "DOS: Modern Edition is running. Press Super or click Start.", 0, 6000);

    dge::Image frame;
    std::vector<dge::Rect> damage;
    int presented = 0;
    double sim_t = now_ms();
    while (running) {
        dge::Event e;
        while (out->poll(e)) {
            if (e.type == dge::Event::Type::Close) running = false;
            else if (e.type == dge::Event::Type::Resize) { m.resize(e.x, e.y); s.rebuild(); }
            else m.dispatch(e);
        }
        double t = headless ? (sim_t += 16) : now_ms();  // headless: a steady 60 fps clock
        dos::ServiceManager::get().tick();
        s.tick(t);
        bool animating = m.tick(t);
        damage.clear();
        if (m.composite(frame, &damage)) { out->present(frame, damage); presented++; }
        if (headless) {
            if (--frames <= 0) break;
            continue;
        }
        out->wait(animating ? 8 : 33);
    }
    if (!shot.empty()) {
        std::string err;
        if (!dge::save_png(shot, frame, &err)) { std::fprintf(stderr, "screenshot: %s\n", err.c_str()); return 1; }
        std::printf("screenshot: %s (%d frames presented)\n", shot.c_str(), presented);
    }
    dos::Registry::get().save();
    return exit_code;
}
