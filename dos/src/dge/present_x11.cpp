// X11 presenter: XPutImage of 32-bit frames, MIT-SHM when the server supports it, key/mouse translation.
#include "present.hpp"  // before Xlib, whose None/Expose macros would clobber our enum names

#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <X11/extensions/XShm.h>
#include <sys/ipc.h>
#include <sys/select.h>
#include <sys/shm.h>

#include <chrono>
#include <cstdlib>
#include <cstring>

static constexpr long kXNone = None;
static constexpr int kXExpose = Expose;
#undef None
#undef Expose

namespace dge {

namespace {

long long now_ms() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

Key map_key(KeySym k) {
    switch (k) {
        case XK_Escape: return Key::Escape;     case XK_Return: case XK_KP_Enter: return Key::Enter;
        case XK_Tab: case XK_ISO_Left_Tab: return Key::Tab;
        case XK_BackSpace: return Key::Backspace; case XK_Delete: return Key::Delete;
        case XK_Insert: return Key::Insert;     case XK_Home: return Key::Home;  case XK_End: return Key::End;
        case XK_Page_Up: return Key::PageUp;    case XK_Page_Down: return Key::PageDown;
        case XK_Left: return Key::Left;         case XK_Right: return Key::Right;
        case XK_Up: return Key::Up;             case XK_Down: return Key::Down;
        case XK_Shift_L: case XK_Shift_R: return Key::Shift;
        case XK_Control_L: case XK_Control_R: return Key::Ctrl;
        case XK_Alt_L: case XK_Alt_R: return Key::Alt;
        case XK_Super_L: case XK_Super_R: return Key::Super;
        case XK_space: return Key::Space;
        default: break;
    }
    if (k >= XK_F1 && k <= XK_F12) return Key(int(Key::F1) + int(k - XK_F1));
    if (k >= 0x20 && k < 0x7f) return Key::Char;
    return Key::None;
}

unsigned map_mods(unsigned s) {
    return (s & ShiftMask ? unsigned(ModShift) : 0u) | (s & ControlMask ? unsigned(ModCtrl) : 0u) | (s & Mod1Mask ? unsigned(ModAlt) : 0u) | (s & Mod4Mask ? unsigned(ModSuper) : 0u);
}

class X11Presenter : public Presenter {
public:
    ~X11Presenter() override {
        if (shm_) { XShmDetach(dpy_, &si_); shmdt(si_.shmaddr); }
        if (img_) { img_->data = nullptr; XDestroyImage(img_); }
        if (dpy_) XCloseDisplay(dpy_);
    }

    bool open(int w, int h, const std::string& title, const std::string& display, std::string* err) {
        dpy_ = XOpenDisplay(display.empty() ? nullptr : display.c_str());
        if (!dpy_) { if (err) *err = "cannot open X display '" + display + "'"; return false; }
        int scr = DefaultScreen(dpy_);
        vis_ = DefaultVisual(dpy_, scr);
        if (DefaultDepth(dpy_, scr) < 24) { if (err) *err = "X display depth below 24 bits"; return false; }
        w_ = w; h_ = h;
        win_ = XCreateSimpleWindow(dpy_, RootWindow(dpy_, scr), 0, 0, unsigned(w), unsigned(h), 0, 0, 0);
        XSelectInput(dpy_, win_, ExposureMask | KeyPressMask | KeyReleaseMask | ButtonPressMask | ButtonReleaseMask |
                                     PointerMotionMask | StructureNotifyMask);
        wm_delete_ = XInternAtom(dpy_, "WM_DELETE_WINDOW", False);
        XSetWMProtocols(dpy_, win_, &wm_delete_, 1);
        set_title(title);
        XMapWindow(dpy_, win_);
        gc_ = DefaultGC(dpy_, scr);
        xim_ = XOpenIM(dpy_, nullptr, nullptr, nullptr);
        if (xim_) xic_ = XCreateIC(xim_, XNInputStyle, XIMPreeditNothing | XIMStatusNothing, XNClientWindow, win_, nullptr);
        make_image();
        XFlush(dpy_);
        return true;
    }

    int width() const override { return w_; }
    int height() const override { return h_; }
    std::string name() const override { return shm_ ? "x11-shm" : "x11"; }
    void set_title(const std::string& t) override { XStoreName(dpy_, win_, t.c_str()); }

    void present(const Image& f, const std::vector<Rect>& damage) override {
        if (f.w() != iw_ || f.h() != ih_) { w_ = f.w(); h_ = f.h(); make_image(); }
        // Frames are opaque, so premultiplied ARGB is already the 0x00RRGGBB a 24/32-bit TrueColor visual wants.
        for (int y = 0; y < ih_; y++)
            std::memcpy(img_->data + size_t(y) * img_->bytes_per_line, f.row(y), size_t(iw_) * 4);
        std::vector<Rect> rs = damage;
        if (rs.empty()) rs.push_back({0, 0, iw_, ih_});
        for (Rect r : rs) {
            r = r.intersect({0, 0, iw_, ih_});
            if (r.empty()) continue;
            if (shm_) XShmPutImage(dpy_, win_, gc_, img_, r.x, r.y, r.x, r.y, unsigned(r.w), unsigned(r.h), False);
            else XPutImage(dpy_, win_, gc_, img_, r.x, r.y, r.x, r.y, unsigned(r.w), unsigned(r.h));
        }
        XSync(dpy_, False);  // keeps the SHM buffer from being rewritten while the server reads it
    }

    bool wait(int ms) override {
        if (XPending(dpy_)) return true;
        if (ms <= 0) return false;
        int fd = ConnectionNumber(dpy_);
        fd_set set;
        FD_ZERO(&set);
        FD_SET(fd, &set);
        timeval tv{ms / 1000, (ms % 1000) * 1000};
        return select(fd + 1, &set, nullptr, nullptr, &tv) > 0;
    }

    bool poll(Event& e) override {
        if (!pending_text_.empty()) {
            e = Event();
            e.type = Event::Type::Text;
            e.text.swap(pending_text_);
            return true;
        }
        while (XPending(dpy_)) {
            XEvent x;
            XNextEvent(dpy_, &x);
            if (XFilterEvent(&x, kXNone)) continue;
            if (translate(x, e)) return true;
        }
        return false;
    }

private:
    void make_image() {
        if (shm_) { XShmDetach(dpy_, &si_); shmdt(si_.shmaddr); shm_ = false; }
        if (img_) { img_->data = nullptr; XDestroyImage(img_); img_ = nullptr; }
        buf_.assign(size_t(w_) * h_, 0);
        iw_ = w_; ih_ = h_;
        int scr = DefaultScreen(dpy_), depth = DefaultDepth(dpy_, scr);
        if (XShmQueryExtension(dpy_) && !no_shm_) {
            img_ = XShmCreateImage(dpy_, vis_, unsigned(depth), ZPixmap, nullptr, &si_, unsigned(w_), unsigned(h_));
            si_.shmid = shmget(IPC_PRIVATE, size_t(img_->bytes_per_line) * h_, IPC_CREAT | 0600);
            si_.shmaddr = img_->data = si_.shmid >= 0 ? static_cast<char*>(shmat(si_.shmid, nullptr, 0)) : reinterpret_cast<char*>(-1);
            if (si_.shmaddr != reinterpret_cast<char*>(-1)) {
                si_.readOnly = False;
                shm_ = XShmAttach(dpy_, &si_);
                XSync(dpy_, False);
                shmctl(si_.shmid, IPC_RMID, nullptr);  // freed automatically once both sides detach
                if (shm_) return;
                shmdt(si_.shmaddr);
            }
            img_->data = nullptr;
            XDestroyImage(img_);
            no_shm_ = true;  // e.g. a remote display or a container without a shared IPC namespace
        }
        img_ = XCreateImage(dpy_, vis_, unsigned(depth), ZPixmap, 0, reinterpret_cast<char*>(buf_.data()),
                            unsigned(w_), unsigned(h_), 32, w_ * 4);
    }

    bool translate(XEvent& x, Event& e);

    Display* dpy_ = nullptr;
    Visual* vis_ = nullptr;
    Window win_ = 0;
    GC gc_ = nullptr;
    XIM xim_ = nullptr;
    XIC xic_ = nullptr;
    Atom wm_delete_ = 0;
    XImage* img_ = nullptr;
    XShmSegmentInfo si_{};
    bool shm_ = false, no_shm_ = false;
    std::vector<uint32_t> buf_;
    int w_ = 0, h_ = 0, iw_ = 0, ih_ = 0;
    long long last_click_ = 0;
    int last_x_ = -100, last_y_ = -100, last_btn_ = 0, clicks_ = 0;
    std::string pending_text_;
};

bool X11Presenter::translate(XEvent& x, Event& e) {
    e = Event();
    switch (x.type) {
        case kXExpose:
            if (x.xexpose.count != 0) return false;
            e.type = Event::Type::Expose;
            return true;
        case ConfigureNotify:
            if (x.xconfigure.width == w_ && x.xconfigure.height == h_) return false;
            w_ = x.xconfigure.width;
            h_ = x.xconfigure.height;
            e.type = Event::Type::Resize;
            e.x = w_;
            e.y = h_;
            return true;
        case ClientMessage:
            if (Atom(x.xclient.data.l[0]) != wm_delete_) return false;
            e.type = Event::Type::Close;
            return true;
        case MotionNotify:
            e.type = Event::Type::MouseMove;
            e.x = x.xmotion.x;
            e.y = x.xmotion.y;
            e.mods = map_mods(x.xmotion.state);
            return true;
        case ButtonPress:
        case ButtonRelease: {
            e.x = x.xbutton.x;
            e.y = x.xbutton.y;
            e.mods = map_mods(x.xbutton.state);
            unsigned b = x.xbutton.button;
            if (b == 4 || b == 5) {  // X reports the wheel as buttons 4/5
                if (x.type == ButtonRelease) return false;
                e.type = Event::Type::Wheel;
                e.wheel = b == 4 ? 1 : -1;
                return true;
            }
            if (b > 3) return false;
            e.button = int(b);
            if (x.type == ButtonPress) {
                long long t = now_ms();
                bool same = int(b) == last_btn_ && t - last_click_ < 400 && std::abs(e.x - last_x_) <= 4 && std::abs(e.y - last_y_) <= 4;
                clicks_ = same ? clicks_ + 1 : 1;
                last_click_ = t; last_x_ = e.x; last_y_ = e.y; last_btn_ = int(b);
                e.type = Event::Type::MouseDown;
            } else {
                e.type = Event::Type::MouseUp;
            }
            e.clicks = clicks_;
            return true;
        }
        case KeyPress:
        case KeyRelease: {
            char buf[64] = {0};
            KeySym ks = 0;
            int n = 0;
            if (x.type == KeyPress && xic_) {
                Status st;
                n = Xutf8LookupString(xic_, &x.xkey, buf, sizeof buf - 1, &ks, &st);
                if (st == XLookupChars) ks = 0;
                if (st != XLookupChars && st != XLookupBoth) n = 0;
            } else {
                n = XLookupString(&x.xkey, buf, sizeof buf - 1, &ks, nullptr);
            }
            // The key event uses the unshifted keysym so shortcuts (Ctrl+S) match regardless of Shift.
            KeySym base = XLookupKeysym(&x.xkey, 0);
            e.type = x.type == KeyPress ? Event::Type::KeyDown : Event::Type::KeyUp;
            e.key = map_key(base ? base : ks);
            e.mods = map_mods(x.xkey.state);
            if (e.key == Key::Char) e.ch = char32_t(base);
            // Printable input arrives as a separate Text event, delivered by the next poll().
            unsigned char c0 = static_cast<unsigned char>(buf[0]);
            if (x.type == KeyPress && n > 0 && c0 >= 0x20 && c0 != 0x7f && !(e.mods & (ModCtrl | ModAlt)))
                pending_text_.assign(buf, size_t(n));
            if (e.key != Key::None) return true;
            if (pending_text_.empty()) return false;
            e = Event();  // a key we have no Key for (e.g. a dead key's result): deliver only the text
            e.type = Event::Type::Text;
            e.text.swap(pending_text_);
            return true;
        }
        default:
            return false;
    }
}

}  // namespace

std::unique_ptr<Presenter> make_x11_presenter(int w, int h, const std::string& title, const std::string& display, std::string* err) {
    auto p = std::make_unique<X11Presenter>();
    if (!p->open(w, h, title, display, err)) return nullptr;
    return p;
}

}  // namespace dge
