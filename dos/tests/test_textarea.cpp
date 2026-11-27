// TextArea: round-trips text, edits across lines, selection, find with wrap-around, replace, undo.
#include "t.hpp"
#include "textarea.hpp"

using T = dge::Event::Type;

namespace {
dge::Event key(dge::Key k, int mods = 0) {
    dge::Event e;
    e.type = T::KeyDown; e.key = k; e.mods = mods;
    return e;
}
dge::Event text(const std::string& s) {
    dge::Event e;
    e.type = T::Text; e.text = s;
    return e;
}
}  // namespace

TEST(textarea_roundtrip_and_typing) {
    ui::TextArea a;
    a.rect = {0, 0, 300, 200};
    a.set_text("one\r\ntwo\nthree");
    CHECK_EQ(a.line_count(), 3);
    CHECK_EQ(a.text(), std::string("one\ntwo\nthree"));
    CHECK(!a.modified);
    a.on_key(key(dge::Key::End));
    a.on_key(key(dge::Key::Enter));
    a.on_text(text("X"));
    CHECK_EQ(a.text(), std::string("one\nX\ntwo\nthree"));
    CHECK(a.modified);
    a.on_key(key(dge::Key::Home));
    a.on_key(key(dge::Key::Backspace));  // joins with the line above
    CHECK_EQ(a.text(), std::string("oneX\ntwo\nthree"));
    a.on_key(key(dge::Key::Down));
    CHECK(a.caret().line == 1 && a.caret().col == 3);  // keeps the pixel column
    a.on_key(key(dge::Key::Home));
    a.on_key(key(dge::Key::End, dge::ModShift));
    CHECK_EQ(a.selected_text(), std::string("two"));
    a.on_key(key(dge::Key::Delete));
    CHECK_EQ(a.text(), std::string("oneX\n\nthree"));
    a.undo();
    CHECK_EQ(a.text(), std::string("oneX\ntwo\nthree"));
}

TEST(textarea_find_replace) {
    ui::TextArea a;
    a.rect = {0, 0, 300, 200};
    a.set_text("Alpha beta\ngamma ALPHA\nend");
    CHECK(a.find("alpha"));
    CHECK(a.caret().line == 0 && a.caret().col == 5);
    CHECK(a.find("alpha"));
    CHECK_EQ(a.caret().line, 1);
    CHECK(a.find("alpha"));  // wraps to the top
    CHECK_EQ(a.caret().line, 0);
    CHECK(!a.find("alpha", true));
    CHECK(!a.find("zzz"));
    CHECK_EQ(a.replace_all("alpha", "omega"), 2);
    CHECK_EQ(a.text(), std::string("omega beta\ngamma omega\nend"));
    a.read_only = true;
    a.on_text(text("nope"));
    CHECK_EQ(a.replace_all("omega", "x"), 0);
    a.append("\nlog line");  // append works even when read-only
    CHECK_EQ(a.line(a.line_count() - 1), std::string("log line"));
}
