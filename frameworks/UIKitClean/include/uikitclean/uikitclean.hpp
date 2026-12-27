// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace uikitclean {

class View {
public:
    explicit View(std::string title = "") : title_(std::move(title)) {}
    virtual ~View() = default;

    const std::string& title() const noexcept { return title_; }
    void set_title(std::string title) { title_ = std::move(title); }

    virtual void render(float width, float height) = 0;

private:
    std::string title_;
};

struct TableRow {
    std::string primary_text;
    std::string secondary_text;
    bool is_directory = false;
    std::function<void()> on_select;
};

class TableView final : public View {
public:
    explicit TableView(std::string title = "") : View(std::move(title)) {}

    void set_rows(std::vector<TableRow> rows) { rows_ = std::move(rows); }
    const std::vector<TableRow>& rows() const noexcept { return rows_; }

    void render(float width, float height) override;

private:
    std::vector<TableRow> rows_;
};

class NavigationController {
public:
    void push(std::shared_ptr<View> view);
    void pop();
    void pop_to_root();
    bool can_pop() const noexcept { return stack_.size() > 1; }
    std::shared_ptr<View> top() const noexcept { return stack_.empty() ? nullptr : stack_.back(); }

    void render(float width, float height);

private:
    std::vector<std::shared_ptr<View>> stack_;
};

} // namespace uikitclean
