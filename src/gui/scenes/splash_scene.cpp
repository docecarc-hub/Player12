// -----------------------------------------------------------------------------
//  Football Management Project
//  Copyright (c) 2025 - 2026 Flavio Milinanni. All Rights Reserved.
//
//  This file is part of the Football Management Project.
//  See the LICENSE file in the project root.
// -----------------------------------------------------------------------------

#include "gui/scenes/splash_scene.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <string>
#include <utility>

#include "global/language_manager.h"
#include "gui/scenes/main_menu_scene.h"
#include "gui/widgets/theme.h"
#include "imgui.h"

namespace
{
constexpr float DURATION_SECONDS = 4.0F;
constexpr float REDUCED_MOTION_SECONDS = 1.2F;
/** Skipping is ignored for this long so the first frame is not wasted. */
constexpr float SKIP_AFTER_SECONDS = 0.6F;
constexpr float FADE_OUT_SECONDS = 0.45F;
constexpr float PI = std::numbers::pi_v<float>;

float saturate(float value) { return std::clamp(value, 0.0F, 1.0F); }
float lerp(float from, float to, float share)
{
  return from + ((to - from) * share);
}
float span(float time, float from, float to)
{
  return saturate((time - from) / (to - from));
}
float easeOut(float value)
{
  const float rest = 1.0F - value;
  return 1.0F - (rest * rest * rest);
}
ImU32 rgba(float red, float green, float blue, float alpha)
{
  return ImGui::ColorConvertFloat4ToU32(ImVec4(red, green, blue, alpha));
}

/** A stable pseudo-random number in [0, 1) for a pair of cell numbers. */
float hash(int first, int second)
{
  auto value = static_cast<std::uint32_t>(first) * 374761393U +
               static_cast<std::uint32_t>(second) * 668265263U;
  value = (value ^ (value >> 13U)) * 1274126177U;
  value ^= value >> 16U;
  return static_cast<float>(value & 0xFFFFU) / 65536.0F;
}

/** The view: where the vanishing point is and how large things are. */
struct Stage
{
  ImVec2 size;
  float vanishX;  /**< Screen x of the vanishing point (drifts slowly). */
  float horizon;  /**< Screen y of the horizon. */
  float scale;    /**< Slow push-in factor. */
};

/** Perspective scale at depth d (0 nearest, 1 farthest). */
float depthScale(float depth) { return lerp(1.0F, 0.24F, std::pow(depth, 0.7F)); }

struct Fan
{
  ImVec2 position;
  float size;
  float depth;
};

/** Where the fan of one stand sits: depth along the pitch, height up it. */
Fan standFan(const Stage& stage, float side, float depth, float height)
{
  const float perspective = depthScale(depth);
  const float pitchEdge = stage.size.x * 0.58F * perspective;
  const float groundY =
      stage.horizon + (stage.size.y * 0.46F * perspective * stage.scale);
  const float x = stage.vanishX + (side * (pitchEdge + (height * stage.size.x * 0.34F * perspective)));
  const float y = groundY - (height * stage.size.y * 0.66F * perspective * stage.scale);
  return {{x, y}, stage.size.y * 0.0125F * perspective, depth};
}

/** Mosaic colours: red, white and dark blocks, rippling with the wave. */
ImU32 tifoColor(float u, float v, float time, float brightness)
{
  const int cellU = static_cast<int>(u * 16.0F);
  const int cellV = static_cast<int>(v * 9.0F);
  const float wave = 0.5F + (0.5F * std::sin((time * 2.0F) + (u * 7.0F) + (v * 3.0F)));
  const float choice = hash(cellU / 2, cellV / 2);
  float red = 0.0F;
  float green = 0.0F;
  float blue = 0.0F;
  if (choice < 0.38F)
  {
    red = 0.86F; green = 0.12F; blue = 0.16F;     // red
  }
  else if (choice < 0.74F)
  {
    red = 0.92F; green = 0.93F; blue = 0.95F;     // white
  }
  else
  {
    red = 0.07F; green = 0.08F; blue = 0.11F;     // dark
  }
  const float light = brightness * (0.62F + (0.38F * wave));
  return rgba(red * light, green * light, blue * light, 1.0F);
}

void drawStand(ImDrawList* drawList, const Stage& stage, float side,
               float time, float reveal)
{
  constexpr int DEPTH_STEPS = 72;
  constexpr int ROWS = 30;
  for (int step = DEPTH_STEPS - 1; step >= 0; --step)
  {
    const float depth = static_cast<float>(step) / static_cast<float>(DEPTH_STEPS);
    for (int row = 0; row < ROWS; ++row)
    {
      const float height = (static_cast<float>(row) + 0.5F) / static_cast<float>(ROWS);
      // The stand fills in from the pitch upwards during the first second.
      if (height > reveal) continue;
      const Fan fan = standFan(stage, side, depth, height);
      if (fan.position.x < -fan.size * 2.0F ||
          fan.position.x > stage.size.x + (fan.size * 2.0F))
        continue;
      const float shade = lerp(1.0F, 0.55F, depth) * lerp(0.70F, 1.0F, 1.0F - height);
      const float flutter = 0.88F + (0.12F * std::sin((time * 9.0F) + (hash(step, row) * 20.0F)));
      drawList->AddRectFilled(
          ImVec2(fan.position.x - fan.size, fan.position.y - fan.size),
          ImVec2(fan.position.x + fan.size, fan.position.y + fan.size),
          tifoColor(depth, height, time, shade * flutter));
    }
  }
}

/** The far end stand: a wide mosaic wall with a banner across it. */
void drawBackStand(ImDrawList* drawList, const Stage& stage, float time,
                   float reveal)
{
  const float perspective = depthScale(1.0F);
  const float baseY = stage.horizon + (stage.size.y * 0.46F * perspective * stage.scale);
  const float halfWide = (stage.size.x * 0.58F * perspective) +
                         (stage.size.x * 0.34F * perspective);
  constexpr int COLUMNS = 110;
  constexpr int ROWS = 22;
  const float cell = (halfWide * 2.0F) / static_cast<float>(COLUMNS);
  for (int row = 0; row < ROWS; ++row)
  {
    const float height = (static_cast<float>(row) + 0.5F) / static_cast<float>(ROWS);
    if (height > reveal) continue;
    const float y = baseY - (height * stage.size.y * 0.66F * perspective * stage.scale);
    const float reach = lerp(stage.size.x * 0.58F * perspective,
                             halfWide, height);
    for (int column = 0; column < COLUMNS; ++column)
    {
      const float u = (static_cast<float>(column) + 0.5F) / static_cast<float>(COLUMNS);
      const float x = stage.vanishX + (((u * 2.0F) - 1.0F) * reach);
      const float flutter = 0.86F + (0.14F * std::sin((time * 8.0F) + (hash(column, row) * 30.0F)));
      drawList->AddRectFilled(ImVec2(x - (cell * 0.5F), y - (cell * 0.5F)),
                              ImVec2(x + (cell * 0.5F), y + (cell * 0.5F)),
                              tifoColor(u, height, time, 0.55F * flutter));
    }
  }
}

/** A floodlight: a bright core with a soft glow. */
void drawFloodlight(ImDrawList* drawList, ImVec2 position, float radius,
                    float alpha)
{
  for (int ring = 6; ring >= 1; --ring)
  {
    const float share = static_cast<float>(ring) / 6.0F;
    drawList->AddCircleFilled(position, radius * (1.0F + (share * 3.4F)),
                              rgba(1.0F, 0.95F, 0.82F, 0.045F * alpha), 32);
  }
  drawList->AddCircleFilled(position, radius, rgba(1.0F, 0.99F, 0.92F, alpha), 24);
}

/** The pitch in perspective: mown stripes, lines and the line-up. */
void drawPitch(ImDrawList* drawList, const Stage& stage, float time,
               float lineUp)
{
  const float farPerspective = depthScale(1.0F);
  const float nearY = stage.size.y * 1.02F;
  const float farY = stage.horizon + (stage.size.y * 0.46F * farPerspective * stage.scale);
  const float farHalf = stage.size.x * 0.58F * farPerspective;
  const float nearHalf = stage.size.x * 0.58F;
  const auto halfWidthAt = [&](float y)
  { return lerp(farHalf, nearHalf, saturate((y - farY) / (nearY - farY))); };
  constexpr int STRIPES = 14;
  for (int stripe = 0; stripe < STRIPES; ++stripe)
  {
    const float first = static_cast<float>(stripe) / static_cast<float>(STRIPES);
    const float second = static_cast<float>(stripe + 1) / static_cast<float>(STRIPES);
    const float y1 = lerp(farY, nearY, std::pow(first, 1.6F));
    const float y2 = lerp(farY, nearY, std::pow(second, 1.6F));
    const bool dark = (stripe % 2) == 0;
    const float glow = 1.0F - (0.35F * std::pow(std::abs((first + second) * 0.5F - 0.55F) * 2.0F, 1.5F));
    const ImU32 grass = dark ? rgba(0.10F * glow, 0.38F * glow, 0.17F * glow, 1.0F)
                             : rgba(0.13F * glow, 0.45F * glow, 0.20F * glow, 1.0F);
    const float w1 = halfWidthAt(y1);
    const float w2 = halfWidthAt(y2);
    const std::array<ImVec2, 4> quad = {ImVec2(stage.vanishX - w1, y1),
                                         ImVec2(stage.vanishX + w1, y1),
                                         ImVec2(stage.vanishX + w2, y2),
                                         ImVec2(stage.vanishX - w2, y2)};
    drawList->AddConvexPolyFilled(quad.data(), 4, grass);
  }
  // Halfway line and centre circle.
  const float centreY = lerp(farY, nearY, 0.62F);
  const float centreHalf = halfWidthAt(centreY);
  const ImU32 lines = rgba(0.95F, 0.98F, 0.95F, 0.70F);
  drawList->AddLine(ImVec2(stage.vanishX - centreHalf, centreY),
                    ImVec2(stage.vanishX + centreHalf, centreY), lines,
                    std::max(1.5F, stage.size.y * 0.004F));
  const float radiusX = centreHalf * 0.17F;
  drawList->AddEllipse(ImVec2(stage.vanishX, centreY),
                       ImVec2(radiusX, radiusX * 0.28F), lines, 0.0F, 64,
                       std::max(1.5F, stage.size.y * 0.004F));
  drawList->AddEllipseFilled(ImVec2(stage.vanishX, centreY),
                             ImVec2(radiusX * 0.07F, radiusX * 0.02F), lines);

  // The two teams line up along the halfway line.
  for (int team = 0; team < 2; ++team)
  {
    for (int player = 0; player < 11; ++player)
    {
      const float slot = (static_cast<float>(player) - 5.0F) / 5.0F;
      const float arrive = easeOut(span(lineUp, static_cast<float>(player) * 0.03F,
                                        0.6F + (static_cast<float>(player) * 0.03F)));
      const float spread = centreHalf * 0.62F;
      const float x = stage.vanishX + (slot * spread);
      const float offset = (team == 0 ? -1.0F : 1.0F) * radiusX * 0.30F;
      const float y = centreY + offset - ((1.0F - arrive) * stage.size.y * 0.06F);
      const float body = stage.size.y * 0.034F * lerp(0.9F, 1.15F, saturate((centreY - farY) / (nearY - farY)));
      const ImU32 kit = team == 0 ? rgba(0.86F, 0.12F, 0.16F, arrive)
                                  : rgba(0.95F, 0.96F, 0.98F, arrive);
      drawList->AddRectFilled(ImVec2(x - (body * 0.26F), y - body),
                              ImVec2(x + (body * 0.26F), y), kit, body * 0.10F);
      drawList->AddRectFilled(ImVec2(x - (body * 0.20F), y - (body * 0.38F)),
                              ImVec2(x + (body * 0.20F), y),
                              rgba(0.10F, 0.11F, 0.14F, arrive), body * 0.05F);
      drawList->AddCircleFilled(ImVec2(x, y - body - (body * 0.1F)), body * 0.17F,
                                rgba(0.93F, 0.74F, 0.62F, arrive), 12);
    }
  }
  (void)time;
}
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
  const ImVec2 origin = viewport->Pos;
  const ImVec2 size = viewport->Size;
  const ImVec2 end(origin.x + size.x, origin.y + size.y);
  const Theme::Palette& palette = Theme::palette();

  // Night sky and roof.
  drawList->AddRectFilledMultiColor(
      origin, end, rgba(0.01F, 0.02F, 0.05F, 1.0F),
      rgba(0.01F, 0.02F, 0.05F, 1.0F), rgba(0.04F, 0.07F, 0.12F, 1.0F),
      rgba(0.04F, 0.07F, 0.12F, 1.0F));

  // A slow camera: the view drifts sideways and pushes in a little.
  Stage stage;
  stage.size = size;
  stage.vanishX = origin.x + (size.x * 0.5F) + (std::sin(time * 0.55F) * size.x * 0.035F);
  stage.horizon = origin.y + (size.y * 0.50F);
  stage.scale = 1.0F + (0.045F * (time / DURATION_SECONDS));

  const float reveal = easeOut(span(time, 0.0F, 1.5F));
  drawBackStand(drawList, stage, time, reveal);
  drawStand(drawList, stage, -1.0F, time, reveal);
  drawStand(drawList, stage, 1.0F, time, reveal);

  // Roof edges and floodlights along them.
  const float lightsOn = easeOut(span(time, 0.3F, 1.2F));
  for (const float side : {-1.0F, 1.0F})
  {
    for (int tower = 0; tower < 6; ++tower)
    {
      const float depth = 0.02F + (static_cast<float>(tower) * 0.19F);
      const Fan top = standFan(stage, side, depth, 1.06F);
      // A faint cone of light falling on the pitch.
      const float beamHalf = top.size * 9.0F;
      drawList->AddTriangleFilled(
          top.position,
          ImVec2(stage.vanishX - (side * beamHalf * 0.2F) - beamHalf, size.y * 1.0F),
          ImVec2(stage.vanishX - (side * beamHalf * 0.2F) + beamHalf, size.y * 1.0F),
          rgba(1.0F, 0.97F, 0.85F, 0.012F * lightsOn));
      drawFloodlight(drawList, top.position, top.size * 0.9F, lightsOn);
    }
  }
  // The roof: a dark slab above each stand, shading to black at the top.
  for (const float side : {-1.0F, 1.0F})
  {
    const Fan near = standFan(stage, side, 0.0F, 1.0F);
    const Fan far = standFan(stage, side, 1.0F, 1.0F);
    const std::array<ImVec2, 4> slab = {
        ImVec2(near.position.x, near.position.y - near.size * 1.5F),
        ImVec2(far.position.x, far.position.y - far.size * 1.5F),
        ImVec2(far.position.x, origin.y), ImVec2(near.position.x, origin.y)};
    drawList->AddConvexPolyFilled(slab.data(), 4, rgba(0.025F, 0.035F, 0.06F, 0.97F));
    drawList->AddLine(slab[0], slab[1], rgba(0.55F, 0.62F, 0.75F, 0.5F * lightsOn),
                      std::max(1.5F, size.y * 0.004F));
  }
  // Dark band of roof over the back stand.
  {
    const Fan roofLeft = standFan(stage, -1.0F, 1.0F, 1.0F);
    const Fan roofRight = standFan(stage, 1.0F, 1.0F, 1.0F);
    drawList->AddRectFilled(ImVec2(roofLeft.position.x, origin.y),
                            ImVec2(roofRight.position.x, roofLeft.position.y - roofLeft.size),
                            rgba(0.02F, 0.03F, 0.06F, 0.96F));
  }

  // The banner across the back stand.
  {
    const Fan bannerLeft = standFan(stage, -1.0F, 1.0F, 0.52F);
    const Fan bannerRight = standFan(stage, 1.0F, 1.0F, 0.52F);
    const float bannerHeight = size.y * 0.058F;
    const float appear = easeOut(span(time, 0.9F, 1.7F));
    const ImVec2 bannerMin(bannerLeft.position.x + (size.x * 0.03F),
                           bannerLeft.position.y - (bannerHeight * 0.5F));
    const ImVec2 bannerMax(bannerRight.position.x - (size.x * 0.03F),
                           bannerLeft.position.y + (bannerHeight * 0.5F));
    drawList->AddRectFilled(bannerMin, bannerMax, rgba(0.90F, 0.12F, 0.16F, 0.95F * appear));
    ImFont* font = ImGui::GetFont();
    const float letters = bannerHeight * 0.78F;
    const ImVec2 textSize = font->CalcTextSizeA(letters, FLT_MAX, 0.0F, "PLAYER12");
    drawList->AddText(font, letters,
                      ImVec2((bannerMin.x + bannerMax.x - textSize.x) * 0.5F,
                             (bannerMin.y + bannerMax.y - textSize.y) * 0.5F),
                      rgba(1.0F, 1.0F, 1.0F, appear), "PLAYER12");
  }

  drawPitch(drawList, stage, time, span(time, 1.2F, 2.6F));

  // Vignette: darker corners keep attention on the middle.
  drawList->AddRectFilledMultiColor(origin, ImVec2(end.x, origin.y + (size.y * 0.22F)),
                                    rgba(0, 0, 0, 0.55F), rgba(0, 0, 0, 0.55F),
                                    rgba(0, 0, 0, 0.0F), rgba(0, 0, 0, 0.0F));
  drawList->AddRectFilledMultiColor(ImVec2(origin.x, end.y - (size.y * 0.30F)), end,
                                    rgba(0, 0, 0, 0.0F), rgba(0, 0, 0, 0.0F),
                                    rgba(0, 0, 0, 0.75F), rgba(0, 0, 0, 0.75F));

  // Wordmark, bottom left.
  const float markSize = std::clamp(size.y * 0.075F, 18.0F, 120.0F);
  const float markAppear = easeOut(span(time, 1.0F, 1.8F));
  ImFont* font = ImGui::GetFont();
  const ImVec2 markOrigin(origin.x + (size.x * 0.035F), end.y - (size.y * 0.035F) - markSize);
  const ImVec2 playerSize = font->CalcTextSizeA(markSize, FLT_MAX, 0.0F, "PLAYER");
  drawList->AddText(font, markSize,
                    ImVec2(markOrigin.x, markOrigin.y + ((1.0F - markAppear) * markSize * 0.4F)),
                    rgba(0.97F, 0.98F, 0.97F, markAppear), "PLAYER");
  drawList->AddText(font, markSize,
                    ImVec2(markOrigin.x + playerSize.x, markOrigin.y + ((1.0F - markAppear) * markSize * 0.4F)),
                    ImGui::ColorConvertFloat4ToU32(
                        ImVec4(palette.accent.x, palette.accent.y, palette.accent.z, markAppear)),
                    "12");

  // The loading box, bottom right: an outline with the word being typed and
  // a bar that fills.
  const float boxWidth = std::min(size.x * 0.26F, 460.0F);
  const float boxHeight = std::clamp(size.y * 0.09F, 28.0F, 90.0F);
  const ImVec2 boxMin(end.x - (size.x * 0.035F) - boxWidth,
                      end.y - (size.y * 0.035F) - boxHeight);
  const ImVec2 boxMax(boxMin.x + boxWidth, boxMin.y + boxHeight);
  const float boxAppear = easeOut(span(time, 0.5F, 1.1F));
  drawList->AddRectFilled(boxMin, boxMax, rgba(0.0F, 0.0F, 0.0F, 0.45F * boxAppear));
  drawList->AddRect(boxMin, boxMax, rgba(1.0F, 1.0F, 1.0F, 0.9F * boxAppear), 2.0F,
                    ImDrawFlags_None, std::max(2.0F, size.y * 0.004F));
  const std::string word = LOC("SPLASH_LOADING");
  const std::size_t typed = std::min(
      word.size(), static_cast<std::size_t>(std::max(0.0F, (time - 0.7F) * 9.0F)));
  const float wordSize = boxHeight * 0.42F;
  const std::string shown = word.substr(0, typed) +
                            ((static_cast<int>(time * 2.5F) % 2) == 0 ? "|" : "");
  drawList->AddText(font, wordSize,
                    ImVec2(boxMin.x + (boxHeight * 0.3F), boxMin.y + (boxHeight * 0.18F)),
                    rgba(1.0F, 1.0F, 1.0F, boxAppear), shown.c_str());
  const float barShare = easeOut(span(time, 0.6F, DURATION_SECONDS - 0.4F));
  const float barY = boxMax.y - (boxHeight * 0.20F);
  const float barLeft = boxMin.x + (boxHeight * 0.3F);
  const float barRight = boxMax.x - (boxHeight * 0.3F);
  const float barThick = std::max(2.0F, boxHeight * 0.06F);
  drawList->AddRectFilled(ImVec2(barLeft, barY), ImVec2(barRight, barY + barThick),
                          rgba(1.0F, 1.0F, 1.0F, 0.18F * boxAppear));
  drawList->AddRectFilled(
      ImVec2(barLeft, barY),
      ImVec2(lerp(barLeft, barRight, barShare), barY + barThick),
      ImGui::ColorConvertFloat4ToU32(
          ImVec4(palette.accent.x, palette.accent.y, palette.accent.z, boxAppear)));

  // Fade in at the start and out at the end (to the menu's background).
  const float fadeIn = 1.0F - span(time, 0.0F, 0.35F);
  const float fadeOut = span(elapsed, duration() - FADE_OUT_SECONDS, duration());
  const float cover = std::max(fadeIn, fadeOut);
  if (cover > 0.0F)
  {
    drawList->AddRectFilled(origin, end,
                            rgba(palette.background.x, palette.background.y,
                                 palette.background.z, cover));
  }
  ImGui::End();
}
