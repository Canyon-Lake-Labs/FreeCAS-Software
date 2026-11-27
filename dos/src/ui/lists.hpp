// Collection and container widgets: list/details view, tree, tab bar, splitter, scroll view.
// Lists and trees are virtual: they only paint the rows that are on screen.
#pragma once
#include <set>

#include "controls.hpp"

namespace ui {

using IconFn = std::function<void(Canvas&, Rect)>;

// Multi-column details list with sortable headers and single/multi selection.
class ListView : public Widget {
public:
    struct Column {
        std::string title;
        int width = 120;
        dge::Align align = dge::Align::Left;
    };
    struct Row {
        std::vector<std::string> cells;
        IconFn icon;
        std::string key;  // caller's id (path, pid, ...)
    };
    ListView();
    std::vector<Column> columns;
    bool multi = false, header = true;
    std::function<void(int)> on_select, on_activate;       // row index into rows()
    std::function<void(int, int, int)> on_context;         // row (-1 = background), screen x, y

    void set_rows(std::vector<Row> rows);  // keeps selection by key where possible
    const std::vector<Row>& rows() const { return rows_; }
    int current() const { return cur_; }
    std::vector<int> selected() const { return {sel_.begin(), sel_.end()}; }
    void select(int row, bool add = false);
    void sort_by(int col, bool desc);
    void ensure_visible(int row);

    void size_hint(int& w, int& h) const override { w = 300; h = 200; }
    void layout() override;
    void paint(Canvas& c) override;
    bool on_mouse(const Event& e) override;
    bool on_key(const Event& e) override;

private:
    int row_at(int y) const;
    int header_h() const;
    std::vector<Row> rows_;
    std::set<int> sel_;
    int cur_ = -1, sort_col_ = -1;
    bool sort_desc_ = false;
    std::shared_ptr<ScrollBar> vbar_;
};

struct TreeNode {
    std::string text;
    IconFn icon;
    std::string key;
    bool expanded = false;
    std::vector<std::shared_ptr<TreeNode>> children;
    std::function<void(TreeNode&)> load;  // lazy children, called once on first expand
    bool loaded = false;
    bool has_children() const { return !children.empty() || (load && !loaded); }
};
using TreeNodePtr = std::shared_ptr<TreeNode>;

class TreeView : public Widget {
public:
    TreeView();
    std::vector<TreeNodePtr> roots;
    std::function<void(TreeNode&)> on_select, on_activate;
    TreeNode* current() const { return cur_; }
    void select(TreeNode* n);
    void toggle(TreeNode& n);
    void refresh();  // call after changing nodes

    void size_hint(int& w, int& h) const override { w = 200; h = 200; }
    void layout() override;
    void paint(Canvas& c) override;
    bool on_mouse(const Event& e) override;
    bool on_key(const Event& e) override;

private:
    struct Flat { TreeNode* n; int depth; };
    std::vector<Flat> flat_;
    TreeNode* cur_ = nullptr;
    std::shared_ptr<ScrollBar> vbar_;
    int index_of(TreeNode* n) const;
};

class TabBar : public Widget {
public:
    std::vector<std::string> tabs;
    int current = 0;
    bool closable = false;
    std::function<void(int)> on_change, on_close;
    void size_hint(int& w, int& h) const override { w = 200; h = theme().row_h + 8; }
    void paint(Canvas& c) override;
    bool on_mouse(const Event& e) override;

private:
    int tab_x(int i) const;
    int tab_w(int i) const;
    int hover_tab_ = -1;
};

// Two panes separated by a draggable bar; `pos` is the first pane's size in px.
class Splitter : public Widget {
public:
    Splitter(WidgetPtr a, WidgetPtr b, bool vertical = false, int pos = 200);
    bool vertical;
    int pos, min_size = 60;
    void layout() override;
    void paint(Canvas& c) override;
    bool on_mouse(const Event& e) override;

private:
    bool drag_ = false;
};

// Scrolls a single content widget vertically; the content is laid out at its preferred height.
class ScrollView : public Widget {
public:
    explicit ScrollView(WidgetPtr content);
    WidgetPtr content() const { return content_; }
    void scroll_to(int y);
    void layout() override;
    bool on_mouse(const Event& e) override;

private:
    WidgetPtr content_;
    std::shared_ptr<ScrollBar> vbar_;
};

}  // namespace ui
