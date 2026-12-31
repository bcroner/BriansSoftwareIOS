// SPDX-License-Identifier: AGPL-3.0-or-later
#include "uikitclean/widgets.hpp"
#include "imgui.h"
#include "imgui_internal.h"

#include <algorithm>
#include <cstring>
#include <utility>
#include <vector>

namespace uikitclean {

uint32_t argb_to_imgui(uint32_t c) {
    return IM_COL32((c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF, c >> 24);
}

void title_bar(const char* text, uint32_t accent) {
    ImVec2 p = ImGui::GetWindowPos();
    ImGui::GetWindowDrawList()->AddText(nullptr, 20.0f, ImVec2(p.x + 14.0f, p.y + kTitleY - 3.0f), argb_to_imgui(accent), text);
    ImGui::GetWindowDrawList()->AddLine(ImVec2(p.x, p.y + kContentY - 8.0f), ImVec2(p.x + ImGui::GetWindowWidth(), p.y + kContentY - 8.0f), IM_COL32(255, 255, 255, 38));
    ImGui::SetCursorPos(ImVec2(14.0f, kContentY));
}

bool title_button(const char* label, float width) {
    float w = ImGui::CalcTextSize(label).x + 20.0f;
    ImGui::SetCursorPos(ImVec2(width - w - 14.0f, kTitleY - 4.0f));
    bool hit = ImGui::Button(label, ImVec2(w, 0.0f));
    ImGui::SetCursorPos(ImVec2(14.0f, kContentY));
    return hit;
}

namespace {
int grow_string(ImGuiInputTextCallbackData* d) {
    if (d->EventFlag == ImGuiInputTextFlags_CallbackResize) {
        auto* s = static_cast<std::string*>(d->UserData);
        s->resize(static_cast<size_t>(d->BufTextLen));
        d->Buf = s->data();
    }
    return 0;
}

std::vector<ImTextureData*>& graveyard() {
    static std::vector<ImTextureData*> g;
    return g;
}
} // namespace

bool input_text(const char* id, std::string& value, const char* hint, bool submit_on_enter) {
    ImGuiInputTextFlags flags = ImGuiInputTextFlags_CallbackResize | (submit_on_enter ? ImGuiInputTextFlags_EnterReturnsTrue : 0);
    return ImGui::InputTextWithHint(id, hint, value.data(), value.capacity() + 1, flags, grow_string, &value);
}

bool input_multiline(const char* id, std::string& value, float width, float height) {
    return ImGui::InputTextMultiline(id, value.data(), value.capacity() + 1, ImVec2(width, height),
                                     ImGuiInputTextFlags_CallbackResize | ImGuiInputTextFlags_WordWrap, grow_string, &value);
}

Texture& Texture::operator=(Texture&& o) noexcept {
    if (this != &o) {
        reset();
        data_ = std::exchange(o.data_, nullptr);
    }
    return *this;
}

int Texture::width() const noexcept { return data_ ? data_->Width : 0; }
int Texture::height() const noexcept { return data_ ? data_->Height : 0; }

void Texture::set(const mediaclean::Image& img) {
    if (img.empty()) {
        reset();
        return;
    }
    if (data_ && (data_->Width != img.width || data_->Height != img.height)) reset();
    bool fresh = data_ == nullptr;
    if (fresh) {
        data_ = IM_NEW(ImTextureData)();
        data_->Create(ImTextureFormat_RGBA32, img.width, img.height);
        ImGui::RegisterUserTexture(data_);
    }
    std::memcpy(data_->GetPixels(), img.pixels.data(), img.pixels.size() * sizeof(uint32_t));
    if (!fresh && data_->Status != ImTextureStatus_WantCreate) {
        ImTextureRect r{0, 0, static_cast<unsigned short>(img.width), static_cast<unsigned short>(img.height)};
        data_->UpdateRect = r;
        data_->Updates.resize(0);
        data_->Updates.push_back(r);
        data_->SetStatus(ImTextureStatus_WantUpdates);
    }
}

void Texture::reset() {
    if (!data_) return;
    // Draw lists already recorded this frame may still point at it.
    graveyard().push_back(data_);
    data_ = nullptr;
}

void Texture::collect() {
    auto& g = graveyard();
    std::erase_if(g, [](ImTextureData* t) {
        if (t->Status == ImTextureStatus_Destroyed || t->TexID == ImTextureID_Invalid) {
            ImGui::UnregisterUserTexture(t);
            IM_DELETE(t);
            return true;
        }
        if (++t->UnusedFrames > 1) {
            t->WantDestroyNextFrame = true;
            t->SetStatus(ImTextureStatus_WantDestroy);
        }
        return false;
    });
}

void Texture::release_all() {
    for (auto* t : graveyard()) IM_DELETE(t);
    graveyard().clear();
}

void Texture::draw(float x, float y, float w, float h) const {
    if (data_) ImGui::GetWindowDrawList()->AddImage(data_->GetTexRef(), ImVec2(x, y), ImVec2(x + w, y + h));
}

void Texture::draw_fit(float x, float y, float w, float h) const {
    if (!data_) return;
    float s = std::min(w / static_cast<float>(data_->Width), h / static_cast<float>(data_->Height));
    float dw = static_cast<float>(data_->Width) * s, dh = static_cast<float>(data_->Height) * s;
    draw(x + (w - dw) * 0.5f, y + (h - dh) * 0.5f, dw, dh);
}

} // namespace uikitclean
