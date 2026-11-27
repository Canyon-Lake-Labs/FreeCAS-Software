// The start menu: a two-column popup. Left: pinned and recent apps, or "All apps", or live search
// results as you type. Right: the user, places, settings and the power options.
#include "controls.hpp"
#include "shell.hpp"

namespace shell {

using dge::Corners;
using dge::Gradient;
using dge::RectF;
using T = dge::Event::Type;

namespace {

const int kW = 440, kH = 500, kLeft = 280, kRow = 34, kSearchH = 30, kTop = 10;

struct Row { std::string app, header; };  // header rows have an empty app id

struct Link { const char* text; const char* app; };
const Link kLinks[] = {{"Documents", "explorer"}, {"Computer", "explorer"}, {"Control Panel", "control"},
                       {"Settings", "settings"}, {"System Info", "sysinfo"}, {"Help", "help"}};
const struct { const char* text; Power p; } kPower[] = {
    {"Lock", Power::Lock}, {"Log off", Power::LogOff}, {"Restart", Power::Restart}, {"Shut down", Power::ShutDown}};

class StartMenu : public ui::Widget {
public:
    explicit StartMenu(Shell& s) : s_(s) {
        rect = {0, 0, kW, kH};
        search_ = add<ui::TextBox>();
        search_->placeholder = "Search programs";
        search_->on_change = [this](const std::string&) { all_ = false; sel_ = -1; rebuild(); };
        search_->on_enter = [this](const std::string&) { launch(sel_ >= 0 ? sel_ : first_app()); };
        rebuild();
    }
    ui::TextBox& search() { return *search_; }

    void layout() override { search_->rect = {12, kH - kSearchH - 12, kLeft - 24, kSearchH}; }

    void rebuild() {
        rows_.clear();
        std::string q = search_->text();
        if (!q.empty()) {
            auto hits = s_.search(q);
            rows_.push_back({"", hits.empty() ? "No matches" : "Programs"});
            for (auto* a : hits) rows_.push_back({a->id, ""});
        } else if (all_) {
            rows_.push_back({"", "All apps"});
            for (auto* a : s_.search("")) rows_.push_back({a->id, ""});
        } else {
            rows_.push_back({"", "Pinned"});
            for (auto& id : s_.pinned()) if (s_.app(id)) rows_.push_back({id, ""});
            rows_.push_back({"", "Recent"});
            for (auto& id : s_.recent()) if (s_.app(id)) rows_.push_back({id, ""});
        }
        scroll_ = 0;
        invalidate();
    }
    int first_app() const {
        for (int i = 0; i < int(rows_.size()); i++) if (!rows_[i].app.empty()) return i;
        return -1;
    }
    int list_h() const { return kH - kSearchH - 24 - kTop - 30; }  // minus the "All apps" toggle
    int row_at(int x, int y) const {
        if (x < 0 || x >= kLeft || y < kTop || y >= kTop + list_h()) return -1;
        int i = (y - kTop) / kRow + scroll_;
        return i < int(rows_.size()) ? i : -1;
    }

    void paint(Canvas& c) override {
        const ui::Theme& t = ui::theme();
        c.fill_round_rect(RectF(0, 0, kW, kH), Corners(t.radius), t.menu_right);
        c.fill_round_rect(RectF(4, 4, kLeft - 4, kH - 8), Corners(t.radius - 2), t.menu_left);
        c.stroke_round_rect(RectF(0.5f, 0.5f, kW - 1, kH - 1), Corners(t.radius), 1, Color(0, 0, 0, 110));
        c.push_clip({0, kTop, kLeft, list_h()});
        for (int i = scroll_; i < int(rows_.size()); i++) {
            int y = kTop + (i - scroll_) * kRow;
            if (y > kTop + list_h()) break;
            const Row& r = rows_[i];
            if (r.app.empty()) {
                c.text_in(r.header, {16, y + 8, kLeft - 32, kRow - 8}, t.text_dim, ui::ui_bold());
                c.hline(16 + ui::ui_bold().measure(r.header) + 8, kLeft - 16, y + kRow / 2 + 4, t.separator);
                continue;
            }
            const AppInfo* a = s_.app(r.app);
            if (i == sel_ || i == hot_)
                c.fill_round_rect(RectF(10, y + 1, kLeft - 20, kRow - 2), Corners(4), i == sel_ ? t.selection : t.button_hover_top);
            draw_icon(c, a->icon.empty() ? a->id : a->icon, {18, y + 5, 24, 24});
            c.text_in(a->name, {50, y, kLeft - 64, kRow}, i == sel_ ? t.selection_text : t.text, ui::ui_font());
        }
        c.pop_clip();
        Rect tog{12, kTop + list_h() + 2, kLeft - 24, 26};
        c.text_in(all_ ? "< Back" : "All apps >", tog, hot_ == -2 ? t.accent : t.text, ui::ui_bold());
        // Right column. It sits on the same glass as the taskbar in every theme, so it uses the taskbar's text colour.
        Color rt = t.taskbar_text;
        c.fill_circle({kLeft + 80.0f, 44.0f}, 26, t.accent);
        c.text_in(std::string(1, char(std::toupper(s_.user.empty() ? 'U' : s_.user[0]))), {kLeft + 54, 18, 52, 52},
                  t.text_on_accent, ui::ui_bold(), dge::Align::Center);
        c.text_in(s_.user, {kLeft + 8, 74, kW - kLeft - 16, 22}, rt, ui::ui_bold(), dge::Align::Center);
        for (int i = 0; i < 6; i++) {
            Rect r{kLeft + 8, 106 + i * 32, kW - kLeft - 16, 30};
            if (hot_ == 100 + i) c.fill_round_rect(RectF(r), Corners(4), rt.with_alpha(40));
            c.text_in(kLinks[i].text, {r.x + 8, r.y, r.w - 16, r.h}, rt, ui::ui_font());
        }
        for (int i = 0; i < 4; i++) {
            Rect r{kLeft + 8, kH - 12 - (4 - i) * 30, kW - kLeft - 16, 28};
            ui::draw_button_face(c, r, hot_ == 200 + i, false, false);
            c.text_in(kPower[i].text, r, t.text, ui::ui_font(), dge::Align::Center);
        }
    }

    int part_at(int x, int y) const {
        if (int i = row_at(x, y); i >= 0) return rows_[i].app.empty() ? -1 : i;
        if (x < kLeft && y >= kTop + list_h() && y < kTop + list_h() + 28) return -2;
        if (x >= kLeft + 8 && x < kW - 8) {
            if (y >= 106 && y < 106 + 6 * 32) return 100 + (y - 106) / 32;
            if (y >= kH - 12 - 120 && y < kH - 12) return 200 + (y - (kH - 132)) / 30;
        }
        return -1;
    }

    bool on_mouse(const dge::Event& e) override {
        int p = part_at(e.x, e.y);
        if (e.type == T::MouseMove) { if (p != hot_) { hot_ = p; invalidate(); } return true; }
        if (e.type == T::Wheel) {
            int max = std::max(0, int(rows_.size()) - list_h() / kRow);
            scroll_ = std::clamp(scroll_ - e.wheel * 3, 0, max);
            invalidate();
            return true;
        }
        if (e.type != T::MouseUp || e.button != 1) return true;
        if (p == -2) { all_ = !all_; search_->set_text(""); rebuild(); }
        else if (p >= 200) { auto pw = kPower[p - 200].p; close(); if (s_.on_power) s_.on_power(pw); }
        else if (p >= 100) { std::string id = kLinks[p - 100].app; close(); s_.launch(id); }
        else if (p >= 0) launch(p);
        return true;
    }

    bool on_key(const dge::Event& e) override {
        if (e.type != T::KeyDown) return false;
        int dir = e.key == dge::Key::Down ? 1 : e.key == dge::Key::Up ? -1 : 0;
        if (!dir) return false;
        int i = sel_;
        do i += dir; while (i >= 0 && i < int(rows_.size()) && rows_[i].app.empty());
        if (i >= 0 && i < int(rows_.size())) sel_ = i;
        int vis = list_h() / kRow;
        if (sel_ < scroll_) scroll_ = sel_;
        if (sel_ >= scroll_ + vis) scroll_ = sel_ - vis + 1;
        invalidate();
        return true;
    }

    void launch(int i) {
        if (i < 0 || i >= int(rows_.size()) || rows_[i].app.empty()) return;
        std::string id = rows_[i].app;
        close();
        s_.launch(id);
    }
    void close() { if (auto* h = host()) h->close_popup(); }

private:
    Shell& s_;
    std::shared_ptr<ui::TextBox> search_;
    std::vector<Row> rows_;
    bool all_ = false;
    int sel_ = -1, hot_ = -1, scroll_ = 0;
};

}  // namespace

std::shared_ptr<ui::Widget> make_start_menu(Shell& s) { return std::make_shared<StartMenu>(s); }

void focus_start_search(ui::Widget& menu) { static_cast<StartMenu&>(menu).search().take_focus(); }

}  // namespace shell
