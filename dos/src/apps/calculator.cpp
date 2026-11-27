// Calculator: a display above a 6x4 keypad, driven by CalcEngine. Typing works too (digits,
// operators, Enter, Backspace, Escape).
#include <memory>

#include "apps.hpp"
#include "calc_engine.hpp"

namespace apps {

namespace {

const char* const kKeys[6][4] = {
    {"MC", "MR", "M+", "M-"},
    {"%", "sqrt", "1/x", "/"},
    {"7", "8", "9", "*"},
    {"4", "5", "6", "-"},
    {"1", "2", "3", "+"},
    {"+-", "0", ".", "="},
};

// Button captions: the engine's key names are ASCII, the faces use the usual symbols.
std::string face(const std::string& k) {
    if (k == "sqrt") return "√";
    if (k == "/") return "÷";
    if (k == "*") return "×";
    if (k == "-") return "−";
    if (k == "+-") return "±";
    return k;
}

}  // namespace

void add_calculator(shell::Shell& s) {
    s.add_app({"calc", "Calculator", "calc", "Accessories", "Basic calculator with memory",
               [&s] {
                   auto eng = std::make_shared<CalcEngine>();
                   auto root = std::make_shared<ui::Box>(true, 6, 10);
                   auto memo = root->add<ui::Label>();
                   memo->dim = true;
                   memo->align = dge::Align::Right;
                   auto disp = root->add<ui::Label>("0", true);
                   disp->align = dge::Align::Right;
                   disp->pref_h = 34;
                   std::weak_ptr<ui::Label> wd = disp, wm_ = memo;
                   auto press = [eng, wd, wm_](const std::string& k) {
                       eng->key(k);
                       auto d = wd.lock();
                       auto m = wm_.lock();
                       if (!d || !m) return;
                       d->text = eng->display();
                       char op = eng->pending_op();
                       m->text = std::string(eng->has_memory() ? "M  " : "") + (op ? face(std::string(1, op)) : "");
                       d->invalidate();
                       m->invalidate();
                   };
                   auto top = root->add<ui::Box>(false, 4, 0);
                   for (const char* k : {"BS", "CE", "C"}) {
                       auto b = top->add<ui::Button>(k == std::string("BS") ? "←" : k, [press, k] { press(k); });
                       b->stretch = 1;
                       b->focusable = false;  // keep Enter meaning "=" after a click
                   }
                   for (auto& row : kKeys) {
                       auto r = root->add<ui::Box>(false, 4, 0);
                       r->stretch = 1;
                       for (const char* k : row) {
                           auto b = r->add<ui::Button>(face(k), [press, k] { press(k); });
                           b->stretch = 1;
                           b->focusable = false;
                       }
                   }
                   root->keys = [press](const dge::Event& e) {
                       if (e.type != dge::Event::Type::KeyDown || (e.mods & (dge::ModCtrl | dge::ModAlt))) return false;
                       switch (e.key) {
                           case dge::Key::Enter: press("="); return true;
                           case dge::Key::Backspace: press("BS"); return true;
                           case dge::Key::Escape: press("C"); return true;
                           case dge::Key::Delete: press("CE"); return true;
                           case dge::Key::Char: break;
                           default: return false;
                       }
                       char c = e.ch < 128 ? char(e.ch) : 0;
                       if ((e.mods & dge::ModShift) && c == '8') c = '*';  // US layout: Shift+8 / Shift+= / Shift+5
                       if ((e.mods & dge::ModShift) && c == '=') c = '+';
                       if ((e.mods & dge::ModShift) && c == '5') c = '%';
                       if (!c || std::string("0123456789.+-*/=%").find(c) == std::string::npos) return false;
                       press(std::string(1, c));
                       return true;
                   };
                   wm::Window* win = open_window(s, "calc", "Calculator", root, 260, 340);
                   win->resizable = win->maximizable = false;
               },
               {"math", "calculator", "arithmetic"}});
}

}  // namespace apps
