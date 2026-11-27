#include "shell.hpp"

#include <algorithm>

#include "core.hpp"

namespace shell {

namespace {
Shell* g_shell = nullptr;

std::vector<std::string> reg_list(const std::string& path) {
    std::vector<std::string> out;
    dos::Json list = dos::Registry::get().value(path);  // value() deep-copies; keep it alive
    for (auto& v : list.arr())
        if (v.is_string()) out.push_back(v.as_str());
    return out;
}

void reg_set_list(const std::string& path, const std::vector<std::string>& ids) {
    dos::Json a = dos::Json::array();
    for (auto& s : ids) a.push(s);
    dos::Registry::get().set(path, a);
}
}  // namespace

Shell::Shell(wm::WindowManager& m) : wm_(m) {
    g_shell = this;
    watch_ = dos::Registry::get().watch("Shell\\AutoHide", [this](const std::string&) {
        if (taskbar_) place_taskbar(auto_hide());
    });
}

Shell::~Shell() {
    dos::Registry::get().unwatch(watch_);
    if (g_shell == this) g_shell = nullptr;
}

Shell* Shell::instance() { return g_shell; }

void Shell::add_app(AppInfo a) {
    for (auto& e : apps_)
        if (e.id == a.id) { e = std::move(a); return; }
    apps_.push_back(std::move(a));
}

const AppInfo* Shell::app(const std::string& id) const {
    for (auto& a : apps_) if (a.id == id) return &a;
    return nullptr;
}

bool Shell::launch(const std::string& id) {
    const AppInfo* a = app(id);
    if (!a || !a->launch) return false;
    auto r = recent();
    r.erase(std::remove(r.begin(), r.end(), id), r.end());
    r.insert(r.begin(), id);
    if (r.size() > 8) r.resize(8);
    reg_set_list("Shell\\Recent", r);
    a->launch();
    return true;
}

std::vector<std::string> Shell::recent() const { return reg_list("Shell\\Recent"); }

std::vector<std::string> Shell::pinned() const {
    if (dos::Registry::get().value("Shell\\Pinned").is_null())
        return {"explorer", "terminal", "notepad", "settings"};  // first-boot defaults
    return reg_list("Shell\\Pinned");
}

void Shell::set_pinned(const std::string& id, bool on) {
    auto p = pinned();
    bool has = std::find(p.begin(), p.end(), id) != p.end();
    if (on == has) return;
    if (on) p.push_back(id);
    else p.erase(std::remove(p.begin(), p.end(), id), p.end());
    reg_set_list("Shell\\Pinned", p);
    if (bar_) bar_->invalidate();
}

std::vector<const AppInfo*> Shell::search(const std::string& q) const {
    std::string n = dos::lower(dos::trim(q));
    std::vector<std::pair<int, const AppInfo*>> hits;  // rank: 0 name prefix, 1 word prefix, 2 substring
    for (auto& a : apps_) {
        if (a.hidden) continue;
        if (n.empty()) { hits.push_back({0, &a}); continue; }
        std::string name = dos::lower(a.name);
        int rank = -1;
        if (name.rfind(n, 0) == 0) rank = 0;
        else if (name.find(" " + n) != std::string::npos) rank = 1;
        else {
            std::string hay = name + " " + dos::lower(a.id) + " " + dos::lower(a.category) + " " + dos::lower(a.description);
            for (auto& k : a.keywords) hay += " " + dos::lower(k);
            if (hay.find(n) != std::string::npos) rank = 2;
        }
        if (rank >= 0) hits.push_back({rank, &a});
    }
    std::stable_sort(hits.begin(), hits.end(), [](auto& x, auto& y) {
        return x.first != y.first ? x.first < y.first : x.second->name < y.second->name;
    });
    std::vector<const AppInfo*> out;
    for (auto& h : hits) out.push_back(h.second);
    return out;
}

void Shell::add_tray(TrayItem t) {
    tray_.push_back(std::move(t));
    if (bar_) bar_->invalidate();
}

bool Shell::auto_hide() const { return dos::Registry::get().flag("Shell\\AutoHide", false); }
void Shell::set_auto_hide(bool on) { dos::Registry::get().set("Shell\\AutoHide", on); }

bool Shell::hotkey(const dge::Event& e) {
    if (e.type != dge::Event::Type::KeyDown) return false;
    if (e.key == dge::Key::Super && !(e.mods & ~dge::ModSuper)) { toggle_start(); return true; }
    if ((e.mods & dge::ModSuper) && e.key == dge::Key::Char && e.ch == U'd') { show_desktop(); return true; }
    return false;
}

void Shell::show_desktop() {
    if (!desktop_minimized_.empty()) {  // second press: bring back what we hid
        for (int id : desktop_minimized_)
            if (auto* w = wm_.find(id)) wm_.restore(w);
        desktop_minimized_.clear();
        return;
    }
    for (auto& w : wm_.windows())
        if (w->layer == wm::Layer::Normal && !w->skip_taskbar && w->state != wm::State::Minimized && !w->closing) {
            desktop_minimized_.push_back(w->id);
        }
    for (int id : desktop_minimized_)
        if (auto* w = wm_.find(id)) wm_.minimize(w);
}

}  // namespace shell
