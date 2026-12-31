// SPDX-License-Identifier: AGPL-3.0-or-later
// Desktop simulator. Also renders every screen without a display:
//   bsios_sim --headless               self-check, used by CI
//   bsios_sim --screenshots <dir>      the same, writing PNGs
#include "bsios/screen_tour.hpp"
#include "bsios/system_ui.hpp"
#include "mediaclean/sdl_audio.hpp"
#include "uikitclean/widgets.hpp"

#include "imgui.h"
#include "imgui_impl_sdl2.h"
#include "imgui_impl_sdlrenderer2.h"
#include <SDL.h>

#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

// Bundles sit next to the sources; the binary usually runs from build/.
fs::path find_applications() {
    std::error_code ec;
    std::vector<fs::path> candidates = {fs::current_path() / "Applications"};
    if (char* base = SDL_GetBasePath()) {
        candidates.push_back(fs::path(base) / "Applications");
        candidates.push_back(fs::path(base) / ".." / "Applications");
        SDL_free(base);
    }
    for (const auto& c : candidates) {
        if (fs::is_directory(c, ec)) return fs::weakly_canonical(c, ec);
    }
    return candidates.front();
}

int usage(const char* argv0) {
    std::printf("Usage: %s [--data-dir DIR] [--keyboard]\n"
                "       %s --headless | --screenshots DIR\n\n"
                "  --data-dir DIR     where sandbox_root/ and backups/ live (default: current directory)\n"
                "  --keyboard         start with the on-screen keyboard enabled\n"
                "  --headless         open every screen without a display, then exit\n"
                "  --screenshots DIR  as --headless, saving a PNG of each screen\n", argv0, argv0);
    return 2;
}

} // namespace

int main(int argc, char** argv) {
    bool headless = false, keyboard = false;
    fs::path data_dir, shots;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        bool more = i + 1 < argc;
        if (a == "--headless") headless = true;
        else if (a == "--keyboard") keyboard = true;
        else if (a == "--screenshots" && more) { headless = true; shots = argv[++i]; }
        else if (a == "--data-dir" && more) data_dir = argv[++i];
        else return usage(argv[0]);
    }

    fs::path applications = find_applications();
    if (headless) return bsios::run_screen_tour(applications, {}, shots) ? 0 : 1;

    if (data_dir.empty()) data_dir = fs::current_path();
    SDL_SetHint(SDL_HINT_IME_SHOW_UI, "1");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) != 0) {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }
    SDL_Window* window = SDL_CreateWindow("BriansSoftwareiOS Simulator " BSIOS_VERSION, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                          static_cast<int>(bsios::kScreenWidth), static_cast<int>(bsios::kScreenHeight), SDL_WINDOW_ALLOW_HIGHDPI);
    SDL_Renderer* renderer = window ? SDL_CreateRenderer(window, -1, SDL_RENDERER_PRESENTVSYNC | SDL_RENDERER_ACCELERATED) : nullptr;
    if (window && !renderer) renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    if (!renderer) {
        std::fprintf(stderr, "Could not open a window: %s\n", SDL_GetError());
        if (window) SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    bsios::SystemUI::apply_theme();
    ImGui_ImplSDL2_InitForSDLRenderer(window, renderer);
    ImGui_ImplSDLRenderer2_Init(renderer);

    {
        bsios::SimulatorHAL hal;
        mediaclean::SdlAudioBackend audio;
        bsios::SystemUI::Config cfg;
        cfg.sandbox_root = data_dir / "sandbox_root";
        cfg.backups_dir = data_dir / "backups";
        cfg.applications_dir = applications;
        cfg.on_screen_keyboard = keyboard;
        cfg.watch_address = "127.0.0.1"; // BriansSoftwareWatchOS/scripts/run_qemu.sh
        bsios::SystemUI ui(cfg, hal, audio);

        using Phase = bsios::TouchPoint::Phase;
        bool running = true;
        Uint64 last = SDL_GetPerformanceCounter();
        while (running) {
            SDL_Event e;
            while (SDL_PollEvent(&e)) {
                bool consumed = false;
                if (e.type == SDL_QUIT) running = false;
                else if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT) consumed = ui.pointer(Phase::Began, static_cast<float>(e.button.x), static_cast<float>(e.button.y));
                else if (e.type == SDL_MOUSEMOTION && (e.motion.state & SDL_BUTTON_LMASK)) consumed = ui.pointer(Phase::Moved, static_cast<float>(e.motion.x), static_cast<float>(e.motion.y));
                else if (e.type == SDL_MOUSEBUTTONUP && e.button.button == SDL_BUTTON_LEFT) consumed = ui.pointer(Phase::Ended, static_cast<float>(e.button.x), static_cast<float>(e.button.y));
                else if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_F12) ui.power_key();
                if (consumed) continue;
                ImGui_ImplSDL2_ProcessEvent(&e);
            }

            Uint64 now = SDL_GetPerformanceCounter();
            double dt = static_cast<double>(now - last) / static_cast<double>(SDL_GetPerformanceFrequency());
            last = now;

            ImGui_ImplSDLRenderer2_NewFrame();
            ImGui_ImplSDL2_NewFrame();
            ImGuiIO& io = ImGui::GetIO();
            ImGui::NewFrame();
            ui.frame(dt);
            ImGui::Render();
            SDL_RenderSetScale(renderer, io.DisplayFramebufferScale.x, io.DisplayFramebufferScale.y);
            SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
            SDL_RenderClear(renderer);
            ImGui_ImplSDLRenderer2_RenderDrawData(ImGui::GetDrawData(), renderer);
            SDL_RenderPresent(renderer);
        }
    }

    ImGui_ImplSDLRenderer2_Shutdown();
    ImGui_ImplSDL2_Shutdown();
    ImGui::DestroyContext();
    uikitclean::Texture::release_all();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
