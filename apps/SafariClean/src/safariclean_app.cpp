// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bsios_apps/safariclean_app.hpp"
#include "imgui.h"
#include "uikitclean/widgets.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <sstream>

namespace bsios_apps {

namespace {

const char* const kHome = "https://github.com/bcroner/BriansSoftwareiOS";

std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

void append_codepoint(std::string& out, unsigned long cp) {
    if (cp == 0xA0) cp = ' ';
    if (cp < 0x20 || cp > 0x10FFFF || (cp >= 0xD800 && cp < 0xE000)) return;
    if (cp < 0x80) {
        out += static_cast<char>(cp);
        return;
    }
    if (cp < 0x800) {
        out += static_cast<char>(0xC0 | (cp >> 6));
    } else {
        if (cp < 0x10000) {
            out += static_cast<char>(0xE0 | (cp >> 12));
        } else {
            out += static_cast<char>(0xF0 | (cp >> 18));
            out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
        }
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
    }
    out += static_cast<char>(0x80 | (cp & 0x3F));
}

std::string decode_entities(const std::string& s) {
    static const std::pair<const char*, unsigned long> kNamed[] = {
        {"amp", '&'}, {"lt", '<'}, {"gt", '>'}, {"quot", '"'}, {"apos", '\''}, {"nbsp", ' '}, {"copy", 0xA9}, {"reg", 0xAE},
        {"mdash", 0x2014}, {"ndash", 0x2013}, {"hellip", 0x2026}, {"lsquo", 0x2018}, {"rsquo", 0x2019}, {"ldquo", 0x201C}, {"rdquo", 0x201D}, {"bull", 0x2022}, {"middot", 0xB7}};
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        size_t semi = s[i] == '&' ? s.find(';', i) : std::string::npos;
        if (semi == std::string::npos || semi - i > 10 || semi == i + 1) {
            out += s[i];
            continue;
        }
        std::string name = s.substr(i + 1, semi - i - 1);
        if (name[0] == '#') {
            bool hex = name.size() > 1 && (name[1] == 'x' || name[1] == 'X');
            append_codepoint(out, std::strtoul(name.c_str() + (hex ? 2 : 1), nullptr, hex ? 16 : 10));
        } else {
            auto hit = std::find_if(std::begin(kNamed), std::end(kNamed), [&](const auto& e) { return name == e.first; });
            if (hit == std::end(kNamed)) {
                out += s[i];
                continue;
            }
            append_codepoint(out, hit->second);
        }
        i = semi;
    }
    return out;
}

std::string attribute(const std::string& tag, const std::string& name) {
    std::string low = lower(tag);
    for (size_t at = low.find(name); at != std::string::npos; at = low.find(name, at + 1)) {
        if (at == 0 || !std::isspace(static_cast<unsigned char>(low[at - 1]))) continue;
        size_t eq = low.find_first_not_of(" \t\r\n", at + name.size());
        if (eq == std::string::npos || low[eq] != '=') continue;
        size_t v = tag.find_first_not_of(" \t\r\n", eq + 1);
        if (v == std::string::npos) return "";
        if (tag[v] == '"' || tag[v] == '\'') {
            size_t end = tag.find(tag[v], v + 1);
            return tag.substr(v + 1, end == std::string::npos ? end : end - v - 1);
        }
        return tag.substr(v, tag.find_first_of(" \t\r\n>", v) - v);
    }
    return "";
}

std::string collapse(const std::string& s) {
    std::string out;
    for (char c : s) {
        bool sp = std::isspace(static_cast<unsigned char>(c)) != 0;
        if (!sp) out += c;
        else if (!out.empty() && out.back() != ' ') out += ' ';
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

} // namespace

PageText html_to_text(const std::string& html) {
    PageText page;
    std::string head = lower(html.substr(0, 2048));
    if (head.find("<html") == std::string::npos && head.find("<!doctype") == std::string::npos && head.find("<body") == std::string::npos) {
        page.text = html;
        return page;
    }
    const std::string low = lower(html);
    static const char* const kBlocks[] = {"p", "div", "br", "li", "tr", "h1", "h2", "h3", "h4", "h5", "h6", "ul", "ol", "table", "section", "article", "header", "footer", "pre", "blockquote", "hr", "nav", "main", "form", "dt", "dd"};
    std::string& out = page.text;
    std::string run; // text since the last tag

    auto flush = [&] {
        std::string t = decode_entities(run);
        run.clear();
        for (char c : t) {
            bool sp = std::isspace(static_cast<unsigned char>(c)) != 0;
            if (!sp) out += c;
            else if (!out.empty() && out.back() != ' ' && out.back() != '\n') out += ' ';
        }
    };
    auto newline = [&] {
        while (!out.empty() && out.back() == ' ') out.pop_back();
        if (!out.empty() && !out.ends_with("\n\n")) out += '\n';
    };

    std::string link_href;
    size_t link_start = 0;
    for (size_t i = 0; i < html.size();) {
        if (html[i] != '<') {
            run += html[i++];
            continue;
        }
        if (html.compare(i, 4, "<!--") == 0) {
            size_t end = html.find("-->", i + 4);
            i = end == std::string::npos ? html.size() : end + 3;
            continue;
        }
        size_t end = html.find('>', i);
        if (end == std::string::npos) break;
        std::string tag = html.substr(i + 1, end - i - 1);
        i = end + 1;
        bool closing = !tag.empty() && tag[0] == '/';
        size_t n = closing ? 1 : 0;
        while (n < tag.size() && std::isalnum(static_cast<unsigned char>(tag[n]))) ++n;
        std::string name = lower(tag.substr(closing ? 1 : 0, n - (closing ? 1 : 0)));
        flush();

        if (!closing && (name == "script" || name == "style" || name == "noscript" || name == "svg" || name == "template" || name == "title")) {
            size_t stop = low.find("</" + name, i);
            if (name == "title" && page.title.empty()) page.title = collapse(decode_entities(html.substr(i, stop == std::string::npos ? stop : stop - i)));
            if (stop == std::string::npos) break;
            size_t gt = html.find('>', stop);
            i = gt == std::string::npos ? html.size() : gt + 1;
            continue;
        }
        if (name == "a") {
            if (!link_href.empty() && link_start <= out.size()) {
                std::string text = collapse(out.substr(link_start));
                if (!text.empty() && page.links.size() < 200) page.links.push_back({text, link_href});
            }
            link_href = closing ? "" : decode_entities(attribute(tag, "href"));
            link_start = out.size();
        }
        if (std::find(std::begin(kBlocks), std::end(kBlocks), name) != std::end(kBlocks)) {
            newline();
            if (name == "li" && !closing) out += "\xE2\x80\xA2 ";
        }
    }
    flush();
    while (!out.empty() && std::isspace(static_cast<unsigned char>(out.back()))) out.pop_back();
    return page;
}

std::string resolve_link(const std::string& base, const std::string& href) {
    bsnet::Url b, u;
    if (href.empty() || href[0] == '#' || !bsnet::parse_url(base, b)) return "";
    std::string full;
    size_t colon = href.find(':');
    if (href.starts_with("//")) full = b.scheme + ":" + href;
    else if (colon != std::string::npos && href.find_first_of("/?") > colon) full = href;
    else if (href[0] == '/') full = b.scheme + "://" + b.host + (b.port.empty() ? "" : ":" + b.port) + href;
    else {
        std::string dir = b.path.substr(0, b.path.find('?'));
        if (href[0] != '?') dir = dir.substr(0, dir.rfind('/') + 1);
        full = b.scheme + "://" + b.host + (b.port.empty() ? "" : ":" + b.port) + dir + href;
    }
    return full.find("://") != std::string::npos && bsnet::parse_url(full, u) ? u.str() : "";
}

SafariCleanApp::SafariCleanApp(std::filesystem::path container_dir)
    : prefs_(std::move(container_dir) / "Library" / "Preferences" / "safari_prefs.json") {
    url_ = prefs_.get_string("last_url", kHome);
    page_.text = "Type an address above, or pick a bookmark.";
    std::istringstream in(prefs_.get_string("bookmarks", std::string(kHome) + "\nhttps://www.gnu.org/licenses/agpl-3.0.txt\nhttp://example.com/"));
    for (std::string line; std::getline(in, line);) {
        if (!line.empty()) bookmarks_.push_back(line);
    }
}

void SafariCleanApp::save_bookmarks() {
    std::string all;
    for (const auto& b : bookmarks_) all += b + "\n";
    prefs_.set_string("bookmarks", all);
    prefs_.save();
}

void SafariCleanApp::add_bookmark(const std::string& url) {
    bsnet::Url u;
    if (!bsnet::parse_url(url, u) || std::find(bookmarks_.begin(), bookmarks_.end(), u.str()) != bookmarks_.end()) return;
    bookmarks_.push_back(u.str());
    save_bookmarks();
}

void SafariCleanApp::navigate(const std::string& text, bool record_history) {
    bsnet::Url u;
    if (!bsnet::parse_url(text, u)) {
        page_ = {"", "Not a valid http or https address.", {}};
        show_bookmarks_ = false;
        return;
    }
    if (record_history && !current_.empty() && current_ != u.str()) history_.push_back(current_);
    url_ = current_ = u.str();
    prefs_.set_string("last_url", url_);
    prefs_.save();
    show_bookmarks_ = false;
    scroll_top_ = true;
    page_ = {};
    if (!fetch_.start(url_)) page_.text = fetch_.error();
}

void SafariCleanApp::update(double) {
    if (!fetch_.poll()) return;
    if (fetch_.ok()) page_ = html_to_text(fetch_.body());
    else page_ = {"", fetch_.error(), {}};
    if (page_.text.empty()) page_.text = "This page has no readable text.";
    if (page_.text.size() > 200 * 1024) page_.text.resize(200 * 1024);
}

void SafariCleanApp::render(float width, float height) {
    uikitclean::title_bar(page_.title.empty() ? "SafariClean" : page_.title.substr(0, 34).c_str(), 0xFF4DA3FF);
    ImGui::SetNextItemWidth(width - 100.0f);
    bool go = uikitclean::input_text("##UrlBar", url_, "Address", true);
    ImGui::SameLine();
    if (loading()) {
        if (ImGui::Button("Stop", ImVec2(60.0f, 0.0f))) {
            fetch_.cancel();
            page_.text = "Stopped.";
        }
    } else if (ImGui::Button("Go", ImVec2(60.0f, 0.0f)) || go) {
        navigate(url_);
    }

    ImGui::SetCursorPosX(14.0f);
    ImGui::BeginDisabled(history_.empty());
    if (ImGui::Button("Back")) {
        std::string prev = history_.back();
        history_.pop_back();
        navigate(prev, false);
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button(show_bookmarks_ ? "Page" : "Bookmarks")) show_bookmarks_ = !show_bookmarks_;
    ImGui::SameLine();
    if (ImGui::Button("Add bookmark")) add_bookmark(url_);

    ImGui::SetCursorPosX(14.0f);
    ImGui::BeginChild("##WebViewport", ImVec2(width - 28.0f, height - ImGui::GetCursorPosY() - 36.0f), ImGuiChildFlags_Borders);
    if (scroll_top_) {
        ImGui::SetScrollY(0.0f);
        scroll_top_ = false;
    }
    std::string target;
    if (show_bookmarks_) {
        int remove = -1;
        for (size_t i = 0; i < bookmarks_.size(); ++i) {
            ImGui::PushID(static_cast<int>(i));
            if (ImGui::SmallButton("x")) remove = static_cast<int>(i);
            ImGui::SameLine();
            if (ImGui::Selectable(bookmarks_[i].c_str())) target = bookmarks_[i];
            ImGui::PopID();
        }
        if (remove >= 0) {
            bookmarks_.erase(bookmarks_.begin() + remove);
            save_bookmarks();
        }
    } else if (loading()) {
        ImGui::TextDisabled("Loading...");
    } else {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextUnformatted(page_.text.data(), page_.text.data() + page_.text.size());
        ImGui::PopTextWrapPos();
        if (!page_.links.empty() && ImGui::CollapsingHeader("Links on this page")) {
            for (size_t i = 0; i < page_.links.size(); ++i) {
                std::string to = resolve_link(current_, page_.links[i].href);
                if (to.empty()) continue;
                ImGui::PushID(static_cast<int>(i));
                if (ImGui::Selectable(page_.links[i].text.c_str())) target = to;
                ImGui::PopID();
            }
        }
    }
    ImGui::EndChild();
    if (!target.empty()) navigate(target);
}

} // namespace bsios_apps
