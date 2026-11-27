// Native desktop apps and the small framework they share: windows tied to Processes entries, and
// non-modal dialogs (message, input, file open/save). Apps run in-process on the UI thread; a
// crash in one takes the desktop down, which docs/known-limitations.md records.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "controls.hpp"
#include "shell.hpp"

namespace apps {

using ui::WidgetPtr;

// Registers every app with the shell (start menu, search, launch by id).
void register_apps(shell::Shell& s);

// Opens a window for `app_id`, registers a process for it (visible in Task Manager), and ends the
// process when the window goes away by any path. Killing the process closes the window.
wm::Window* open_window(shell::Shell& s, const std::string& app_id, const std::string& title, WidgetPtr root,
                        int w, int h);

// A titled toolbar-less column: optional menu bar on top, `body` stretched, optional status line.
struct Frame {
    std::shared_ptr<ui::Box> root;
    std::shared_ptr<ui::Label> status;  // null if not requested
};
Frame make_frame(WidgetPtr menubar, WidgetPtr body, bool status_line);

// Dialogs. They are ordinary windows that stay on top of nothing in particular: the owner keeps
// working while they are open (no modality). Callbacks run at most once.
void message_box(shell::Shell& s, const std::string& title, const std::string& text,
                 std::function<void()> done = {});
void confirm_box(shell::Shell& s, const std::string& title, const std::string& text,
                 std::function<void(bool)> done);
void input_box(shell::Shell& s, const std::string& title, const std::string& prompt, const std::string& initial,
               std::function<void(const std::string&)> ok, bool password = false);

// File chooser over the DOS drives. `path` is a DOS path (C:\DOCS\A.TXT); `save` lets the user
// type a name that does not exist yet. Calls `ok` with the chosen DOS path.
void file_dialog(shell::Shell& s, bool save, const std::string& start_dir,
                 std::function<void(const std::string&)> ok);

// DOS-path file helpers: resolve through Drives, honour Users::can_write. `err` gets a message.
bool load_dos_file(const std::string& dos, std::string& out, std::string* err = nullptr);
bool save_dos_file(const std::string& dos, const std::string& data, std::string* err = nullptr);
std::string dos_basename(const std::string& dos);
std::string dos_dirname(const std::string& dos);

// Per-app registration, one function per source file.
void add_notepad(shell::Shell& s);
void add_calculator(shell::Shell& s);
void add_taskmgr(shell::Shell& s);
void add_sysinfo(shell::Shell& s);
void add_settings(shell::Shell& s);
void add_explorer(shell::Shell& s);
void add_help(shell::Shell& s);
void add_control(shell::Shell& s);  // register last: it lists the apps registered before it

// Entry points other apps use to open a document (empty path = new document).
// Opening a file by extension: apps register the extensions they handle (upper case, no dot);
// Explorer and Search call open_file. Returns false when nothing handles the extension.
using Opener = std::function<void(shell::Shell&, const std::string& dos_path)>;
void register_opener(const std::vector<std::string>& exts, Opener fn);
bool open_file(shell::Shell& s, const std::string& dos_path);
wm::Window* open_explorer(shell::Shell& s, const std::string& start_dir = {});
wm::Window* open_notepad(shell::Shell& s, const std::string& dos_path = {});

}  // namespace apps
