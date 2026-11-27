// Presenters: put a finished frame on screen and turn the platform's input into DGE events.
// X11Presenter talks to an X server (Xvfb + x11vnc in the container); HeadlessPresenter keeps
// frames in memory for tests and screenshots. Neither uses the GPU: frames are CPU images.
#pragma once
#include <deque>
#include <memory>
#include <string>
#include <vector>

#include "image.hpp"

namespace dge {

enum class Key {
    None, Escape, Enter, Tab, Backspace, Delete, Insert, Home, End, PageUp, PageDown,
    Left, Right, Up, Down, F1, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12,
    Shift, Ctrl, Alt, Super, Space, Char  // Char: printable key, see Event::ch
};

enum Mod : unsigned { ModShift = 1, ModCtrl = 2, ModAlt = 4, ModSuper = 8 };

struct Event {
    enum class Type { None, MouseMove, MouseDown, MouseUp, Wheel, KeyDown, KeyUp, Text, Resize, Close, Expose };
    Type type = Type::None;
    int x = 0, y = 0;     // pointer position (mouse events) or new size (Resize)
    int button = 0;       // 1 left, 2 middle, 3 right
    int wheel = 0;        // +1 up, -1 down
    int clicks = 1;       // 2 for a double click (within 400 ms and 4 px)
    Key key = Key::None;
    char32_t ch = 0;      // lower-case code point for Key::Char
    unsigned mods = 0;
    std::string text;     // UTF-8 for Type::Text
};

class Presenter {
public:
    virtual ~Presenter() = default;
    virtual int width() const = 0;
    virtual int height() const = 0;
    // Copy the given rectangles of `frame` to the screen (empty list = whole frame).
    virtual void present(const Image& frame, const std::vector<Rect>& damage = {}) = 0;
    // Non-blocking; returns false when the queue is empty.
    virtual bool poll(Event& e) = 0;
    // Block up to `ms` for input (0 = just check). Returns true if events may be waiting.
    virtual bool wait(int ms) = 0;
    virtual void set_title(const std::string&) {}
    virtual void set_cursor(int /*shape*/) {}
    virtual std::string clipboard_get() { return clip_; }
    virtual void clipboard_set(const std::string& s) { clip_ = s; }
    virtual std::string name() const = 0;

protected:
    std::string clip_;  // process-local clipboard; X11 selections are not bridged yet
};

class HeadlessPresenter : public Presenter {
public:
    HeadlessPresenter(int w, int h) : w_(w), h_(h) {}
    int width() const override { return w_; }
    int height() const override { return h_; }
    void present(const Image& frame, const std::vector<Rect>&) override { last = frame; frames++; }
    bool poll(Event& e) override {
        if (queue.empty()) return false;
        e = queue.front();
        queue.pop_front();
        return true;
    }
    bool wait(int) override { return !queue.empty(); }
    std::string name() const override { return "headless"; }

    Image last;
    int frames = 0;
    std::deque<Event> queue;  // tests push synthetic input here

private:
    int w_, h_;
};

// Opens `display` (empty = $DISPLAY). Returns null and sets `err` if no X server is reachable.
std::unique_ptr<Presenter> make_x11_presenter(int w, int h, const std::string& title,
                                              const std::string& display, std::string* err);

}  // namespace dge
