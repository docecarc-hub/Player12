// -----------------------------------------------------------------------------
//  Football Management Project
//  Copyright (c) 2025 - 2026 Flavio Milinanni. All Rights Reserved.
//
//  This file is part of the Football Management Project.
//  See the LICENSE file in the project root.
// -----------------------------------------------------------------------------

#pragma once

#include "gui/gui_scene.h"

/**
 * @brief Opening screen: a pitch draws itself line by line, a ball drops and
 * bounces onto the centre spot and the title appears under a progress bar.
 *
 * Shown once when the game starts, then hands over to the main menu. Any
 * key, click or touch skips it once it has been on screen for a moment.
 */
class SplashScene : public GUIScene
{
 public:
  explicit SplashScene(GUIView* guiView_ptr);

  void handleEvent(const SDL_Event& event) override;
  void update(float deltaTime) override;
  void render() override;
  [[nodiscard]] SceneID getID() const override { return SceneID::SPLASH; }

  /** Seconds the whole opening lasts (shorter with reduced motion). */
  [[nodiscard]] float duration() const;

 private:
  float elapsed = 0.0F;
  bool finished = false;
};
