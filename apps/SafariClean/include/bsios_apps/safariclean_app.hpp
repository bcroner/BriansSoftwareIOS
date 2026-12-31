// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "foundationclean/foundationclean.hpp"
#include "http_fetch.hpp"
#include "uikitclean/app.hpp"
#include <filesystem>
#include <string>
#include <vector>

namespace bsios_apps {

struct PageLink {
    std::string text;
    std::string href;
};

struct PageText {
    std::string title;
    std::string text;
    std::vector<PageLink> links;
};

// Reader view: drops markup, scripts and styles, keeps text and links.
PageText html_to_text(const std::string& html);
// Resolves `href` against `base`; "" when it is not an http(s) link.
std::string resolve_link(const std::string& base, const std::string& href);

class SafariCleanApp final : public uikitclean::App {
public:
    explicit SafariCleanApp(std::filesystem::path container_dir);

    void navigate(const std::string& url, bool record_history = true);
    bool loading() const noexcept { return fetch_.running(); }
    const PageText& page() const noexcept { return page_; }
    void add_bookmark(const std::string& url);
    const std::vector<std::string>& bookmarks() const noexcept { return bookmarks_; }
    void update(double dt_seconds) override;
    void render(float width, float height) override;

private:
    void save_bookmarks();

    foundationclean::UserDefaultsClean prefs_;
    std::vector<std::string> bookmarks_, history_;
    std::string url_, current_;
    PageText page_;
    bsnet::HttpFetch fetch_;
    bool show_bookmarks_ = true;
    bool scroll_top_ = false;
};

} // namespace bsios_apps
