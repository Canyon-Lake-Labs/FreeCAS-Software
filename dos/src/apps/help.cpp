// Help and Support: a topic list and a read-only page. The text describes what the desktop
// actually does, including the shortcuts implemented in wm_input.cpp and shell.cpp, and ends with
// what it cannot do (the same list as docs/known-limitations.md, in short form).
#include <memory>

#include "apps.hpp"
#include "lists.hpp"
#include "textarea.hpp"

namespace apps {

namespace {

struct Topic { const char* title; const char* body; };
const Topic kTopics[] = {
    {"Getting started",
     "DOS: Modern Edition is a desktop that runs on FreeCAS++ and is drawn by the DGE software renderer.\n\n"
     "Open the Start menu with the orb at the bottom left or the Super (Windows) key. Type to search for a "
     "program, or choose All apps. Running programs appear on the taskbar; click one to switch to it or to "
     "minimise it.\n\nYour files live on drives C:, D: and E:. Your home folder is C:\\USERS\\<your name>."},
    {"Keyboard shortcuts",
     "Super            Open or close the Start menu\n"
     "Super+D          Show the desktop (minimise everything)\n"
     "Super+Up         Maximise the active window\n"
     "Super+Down       Restore, or minimise a normal window\n"
     "Super+Left/Right Snap the window to half the screen\n"
     "Alt+F4           Close the active window\n"
     "Tab / Shift+Tab  Move between controls\n"
     "Esc              Close a menu or popup\n\n"
     "Menu items may show other shortcuts (such as Ctrl+S) as labels only; they are not wired to the keyboard yet."},
    {"Windows and snapping",
     "Drag a title bar to move a window. Drag it to the top edge to maximise, or to the left or right edge "
     "to fill that half of the screen. Double-click a title bar to maximise or restore it. Drag any edge or "
     "corner to resize.\n\nHover over a taskbar button to see a preview. The preview is a snapshot taken when "
     "you hover; it does not update live."},
    {"Files",
     "Explorer shows your home folder and each drive in the tree on the left. Double-click a folder to open "
     "it, or a file to open it in the program registered for its type (text files open in Notepad).\n\n"
     "Delete is permanent: there is no Recycle Bin. Folders under C:\\FREECAS belong to the system and only "
     "administrators can change them."},
    {"Themes and settings",
     "Settings > Appearance offers five themes: Aero (glass), Light, Dark, Classic (no effects, fastest) and "
     "High Contrast. You can also choose any PNG, JPEG or BMP image on your drives as wallpaper.\n\n"
     "Settings > Taskbar controls auto-hide and which programs are pinned in the Start menu. Choices are "
     "saved in the registry and survive a restart."},
    {"Tasks and services",
     "Task Manager lists the desktop's own tasks, its services, and the host processes visible from inside "
     "the container, with CPU and memory figures read from /proc.\n\nServices have IDs and dependencies: "
     "starting one starts what it needs first, and stopping one stops what depends on it. A service that "
     "cannot run here (for example AUDIOSVC, with no sound device) shows Failed with the reason."},
    {"What this system cannot do",
     "Honest limits of this release:\n\n"
     "- No GPU: all drawing is done in software on the CPU.\n"
     "- No sound output: there is no audio device in the container.\n"
     "- Programs share one process and one thread. A crash in one program closes the desktop.\n"
     "- Dialogs are not modal; the window behind them still works.\n"
     "- The clipboard is not shared with your own computer.\n"
     "- Undo is one level.\n"
     "- Search matches file names, not file contents.\n"
     "- Lock and Log off do not end a VNC session; anyone with the link can still see the screen.\n\n"
     "The full list is in docs/known-limitations.md."},
};

// TextArea has no word wrap, so paragraphs are wrapped here. Lines containing a double space
// (the shortcut table) are kept verbatim so their columns stay aligned.
std::string wrap(const std::string& text, size_t width) {
    std::string out;
    size_t start = 0;
    while (start <= text.size()) {
        size_t nl = text.find('\n', start);
        std::string src = text.substr(start, nl == std::string::npos ? std::string::npos : nl - start);
        if (src.find("  ") != std::string::npos) {
            out += src;
        } else {
            std::string line;
            size_t p = 0;
            while (p < src.size()) {
                size_t sp = src.find(' ', p);
                std::string word = src.substr(p, sp == std::string::npos ? std::string::npos : sp - p);
                if (!line.empty() && line.size() + 1 + word.size() > width) { out += line + "\n"; line.clear(); }
                line += (line.empty() ? "" : " ") + word;
                p = sp == std::string::npos ? src.size() : sp + 1;
            }
            out += line;
        }
        if (nl == std::string::npos) break;
        out += "\n";
        start = nl + 1;
    }
    return out;
}

}  // namespace

void add_help(shell::Shell& s) {
    s.add_app({"help", "Help and Support", "help", "System Tools", "How the desktop works and what it cannot do",
               [&s] {
                   auto nav = std::make_shared<ui::ListView>();
                   nav->columns = {{"Topic", 190}};
                   nav->header = false;
                   std::vector<ui::ListView::Row> rows;
                   for (const Topic& t : kTopics) rows.push_back({{t.title}, {}, t.title});
                   nav->set_rows(rows);
                   auto page = std::make_shared<ui::TextArea>();
                   page->read_only = true;
                   auto split = std::make_shared<ui::Splitter>(nav, page, false, 200);
                   nav->on_select = [page](int i) {
                       if (i < 0) return;
                       page->set_text(std::string(kTopics[i].title) + "\n\n" + wrap(kTopics[i].body, 60));
                   };
                   open_window(s, "help", "Help and Support", split, 680, 440);
                   nav->select(0);
               },
               {"help", "support", "how to", "shortcuts", "keyboard", "manual", "limitations"}});
}

}  // namespace apps
