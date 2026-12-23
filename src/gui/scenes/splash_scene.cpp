// -----------------------------------------------------------------------------
//  Football Management Project
//  Copyright (c) 2025 - 2026 Flavio Milinanni. All Rights Reserved.
//
//  This file is part of the Football Management Project.
//  See the LICENSE file in the project root.
// -----------------------------------------------------------------------------

#include "gui/scenes/splash_scene.h"

#include <algorithm>
#include <string>

#include "global/language_manager.h"
#include "gui/scenes/capa.h"
#include "gui/scenes/main_menu_scene.h"
#include "gui/widgets/theme.h"
#include "imgui.h"

namespace
{
constexpr float DURATION_SECONDS = 5.2F;
constexpr float REDUCED_MOTION_SECONDS = 1.2F;
/** Skipping is ignored for this long so the first frame is not wasted. */
constexpr float SKIP_AFTER_SECONDS = 0.6F;
constexpr float FADE_OUT_SECONDS = 0.45F;
}  // namespace

SplashScene::SplashScene(GUIView* guiView_ptr) : GUIScene(guiView_ptr) {}

float SplashScene::duration() const
{
  return Theme::reducedMotion() ? REDUCED_MOTION_SECONDS : DURATION_SECONDS;
}

void SplashScene::handleEvent(const SDL_Event& event)
{
  const bool input = event.type == SDL_EVENT_KEY_DOWN ||
                     event.type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
                     event.type == SDL_EVENT_FINGER_DOWN;
  if (input && elapsed >= SKIP_AFTER_SECONDS)
  {
    // Jump to the fade-out instead of cutting away.
    elapsed = std::max(elapsed, duration() - FADE_OUT_SECONDS);
  }
}

void SplashScene::update(float deltaTime)
{
  elapsed += deltaTime;
  if (elapsed >= duration() && !finished)
  {
    finished = true;
    changeScene(std::make_unique<MainMenuScene>(guiView));
  }
}

void SplashScene::render()
{
  const ImGuiViewport* viewport = ImGui::GetMainViewport();
  ImGui::SetNextWindowPos(viewport->Pos);
  ImGui::SetNextWindowSize(viewport->Size);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0F);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0F);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0F, 0.0F));
  ImGui::Begin("##splash", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                   ImGuiWindowFlags_NoSavedSettings |
                   ImGuiWindowFlags_NoBringToFrontOnFocus |
                   ImGuiWindowFlags_NoInputs);
  ImGui::PopStyleVar(3);
  ImDrawList* drawList = ImGui::GetWindowDrawList();

  // Play the timeline at a steady pace whatever the total length is.
  const float time = elapsed * (DURATION_SECONDS / duration());
  const std::string tagline = LOC("SPLASH_TAGLINE");
  const std::string loading = LOC("SPLASH_LOADING");
  Capa::Config config;
  config.titulo = "PLAYER12";
  config.subtitulo = tagline.c_str();
  config.chamada = loading.c_str();
  Capa::Desenhar(drawList, viewport->Pos, viewport->Size, time, config);

  // Fade out to the menu's background.
  const float fadeOut =
      std::clamp((elapsed - (duration() - FADE_OUT_SECONDS)) / FADE_OUT_SECONDS,
                 0.0F, 1.0F);
  if (fadeOut > 0.0F)
  {
    const ImVec4& background = Theme::palette().background;
    drawList->AddRectFilled(
        viewport->Pos,
        ImVec2(viewport->Pos.x + viewport->Size.x,
               viewport->Pos.y + viewport->Size.y),
        ImGui::ColorConvertFloat4ToU32(
            ImVec4(background.x, background.y, background.z, fadeOut)));
  }
  ImGui::End();
}
