// -----------------------------------------------------------------------------
//  Football Management Project
//  Copyright (c) 2025 - 2026 Flavio Milinanni. All Rights Reserved.
//
//  This file is part of the Football Management Project.
//  See the LICENSE file in the project root.
// -----------------------------------------------------------------------------

#pragma once

#include "imgui.h"

/**
 * @brief Scrolls lists by dragging a finger, with a little momentum.
 *
 * ImGui scrolls only with the wheel or the scrollbar. A touch screen reports
 * the finger as a mouse button held down, so a drag over a list does nothing.
 * Call update() once per frame, right after ImGui::NewFrame(): once a touch
 * moves past the slop it takes over from whatever widget it started on (so
 * the widget does not fire when the finger lifts) and scrolls the list under
 * the finger. Mouse input is never touched.
 */
class TouchScroll
{
 public:
  /** @param uiScale Current UI scale, to keep the slop in finger terms. */
  /** @param mouseIsTouch Treat the mouse as a finger (phone preview). */
  void update(float uiScale, bool mouseIsTouch = false);

 private:
  void startDrag(const ImVec2& total);
  [[nodiscard]] static ImGuiID scrollableAncestor(ImGuiID startWindow,
                                                  bool vertical);
  void scrollBy(ImGuiID window, bool vertical, float amount) const;

  ImGuiID start_window = 0;  /*!< Window under the finger at touch down. */
  ImGuiID target = 0;        /*!< Window that is being scrolled. */
  ImVec2 start_pos{0.0F, 0.0F};
  ImVec2 velocity{0.0F, 0.0F};
  bool pressing = false;
  bool dragging = false;
  bool vertical_drag = true;
};
