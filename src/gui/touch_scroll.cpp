// -----------------------------------------------------------------------------
//  Football Management Project
//  Copyright (c) 2025 - 2026 Flavio Milinanni. All Rights Reserved.
//
//  This file is part of the Football Management Project.
//  See the LICENSE file in the project root.
// -----------------------------------------------------------------------------

#include "gui/touch_scroll.h"

#include <algorithm>
#include <cmath>

#include "imgui_internal.h"

namespace
{
/** Finger travel before a touch counts as a drag, in unscaled points. */
constexpr float DRAG_SLOP = 8.0F;
/** Momentum kept each frame after the finger lifts. */
constexpr float MOMENTUM_KEEP = 0.93F;
/** Momentum below this many pixels per frame ends the glide. */
constexpr float MOMENTUM_STOP = 0.4F;

bool canScroll(const ImGuiWindow* window, bool vertical)
{
  if (window == nullptr || (window->Flags & ImGuiWindowFlags_NoScrollWithMouse))
  {
    return false;
  }
  return (vertical ? window->ScrollMax.y : window->ScrollMax.x) > 0.0F;
}
}  // namespace

ImGuiID TouchScroll::scrollableAncestor(ImGuiID startWindow, bool vertical)
{
  ImGuiWindow* window = ImGui::FindWindowByID(startWindow);
  while (window != nullptr)
  {
    if (canScroll(window, vertical))
    {
      return window->ID;
    }
    window = window->ParentWindow;
  }
  return 0;
}

void TouchScroll::scrollBy(ImGuiID windowId, bool vertical, float amount) const
{
  ImGuiWindow* window = ImGui::FindWindowByID(windowId);
  if (window == nullptr || amount == 0.0F)
  {
    return;
  }
  if (vertical)
  {
    ImGui::SetScrollY(window, std::clamp(window->Scroll.y + amount, 0.0F,
                                         window->ScrollMax.y));
  }
  else
  {
    ImGui::SetScrollX(window, std::clamp(window->Scroll.x + amount, 0.0F,
                                         window->ScrollMax.x));
  }
}

void TouchScroll::startDrag(const ImVec2& total)
{
  vertical_drag = std::abs(total.y) >= std::abs(total.x);
  target = scrollableAncestor(start_window, vertical_drag);
  if (target == 0)
  {
    return;  // nothing under the finger scrolls that way: leave it to widgets
  }
  dragging = true;
  // The widget the finger landed on must not fire when it lifts.
  ImGui::ClearActiveID();
}

void TouchScroll::update(float uiScale, bool mouseIsTouch)
{
  const ImGuiIO& io = ImGui::GetIO();
  const bool touch =
      mouseIsTouch || io.MouseSource == ImGuiMouseSource_TouchScreen;

  if (touch && io.MouseClicked[0])
  {
    pressing = true;
    dragging = false;
    target = 0;
    velocity = ImVec2(0.0F, 0.0F);
    start_pos = io.MousePos;
    const ImGuiWindow* hovered = ImGui::GetCurrentContext()->HoveredWindow;
    start_window = hovered != nullptr ? hovered->ID : 0;
  }

  if (pressing)
  {
    if (!io.MouseDown[0])
    {
      pressing = false;  // a drag keeps its velocity and glides on
      if (!dragging)
      {
        target = 0;
      }
      return;
    }
    const ImVec2 total(io.MousePos.x - start_pos.x, io.MousePos.y - start_pos.y);
    if (!dragging &&
        std::max(std::abs(total.x), std::abs(total.y)) > DRAG_SLOP * uiScale)
    {
      startDrag(total);
    }
    if (dragging)
    {
      const float delta = vertical_drag ? io.MouseDelta.y : io.MouseDelta.x;
      scrollBy(target, vertical_drag, -delta);
      float& axis = vertical_drag ? velocity.y : velocity.x;
      axis = (axis * 0.5F) + (-delta * 0.5F);
    }
    return;
  }

  // Finger lifted: glide with the last speed until it fades out.
  if (target != 0)
  {
    float& axis = vertical_drag ? velocity.y : velocity.x;
    if (std::abs(axis) < MOMENTUM_STOP)
    {
      target = 0;
      axis = 0.0F;
      return;
    }
    scrollBy(target, vertical_drag, axis);
    axis *= MOMENTUM_KEEP;
  }
}
