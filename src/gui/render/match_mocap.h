// -----------------------------------------------------------------------------
//  Football Management Project
//  Copyright (c) 2025 - 2026 Flavio Milinanni. All Rights Reserved.
//
//  This file is part of the Football Management Project.
//  See the LICENSE file in the project root.
// -----------------------------------------------------------------------------

#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <utility>
#include <vector>

#include "gui/render/match_render_math.h"

/**
 * Optional motion capture of the 3D match view: joint positions of a few
 * clips (kicks, throw-in, goal celebrations) read from a local file. The file
 * is not part of the repository; without it the players keep the procedural
 * animation.
 *
 * Player space: x forward, y left, z up, pelvis over the origin, z = 0 on the
 * grass, 1 unit = leg length (thigh + shin).
 */
namespace MatchMocap
{
using RenderMath::Vec3;

inline constexpr float FRAMES_PER_SECOND = 60.0f;

/** Joints of one side, in file order. */
enum Limb : std::size_t
{
  SHOULDER,
  ELBOW,
  WRIST,
  HIP,
  KNEE,
  ANKLE,
  TOE,
  LIMB_JOINTS
};

/** The trunk joints come first, then the left limbs, then the right. */
enum Trunk : std::size_t
{
  PELVIS,
  CHEST,
  NECK,
  HEAD,
  TRUNK_JOINTS
};

inline constexpr std::size_t JOINTS = TRUNK_JOINTS + 2 * LIMB_JOINTS;

/** Side 0 is the player's left. */
inline constexpr std::size_t joint(std::size_t side, Limb limb)
{
  return TRUNK_JOINTS + side * LIMB_JOINTS + limb;
}

enum ClipId : std::uint32_t
{
  SIDE_FOOT_KICK,
  POWER_KICK,
  LOFTED_KICK,
  THROW_IN,
  CELEBRATION_1,
  CELEBRATION_2,
  CELEBRATION_3,
  CLIP_COUNT
};

using Frame = std::array<Vec3, JOINTS>;

struct Clip
{
  std::vector<Frame> frames;
  /** Frame the ball leaves the foot or the hands. */
  std::uint32_t contact = 0;
  /** Kicking foot (0 left, 1 right). */
  std::uint32_t contactLeg = 1;

  bool empty() const { return frames.empty(); }
  float contactSeconds() const
  {
    return static_cast<float>(contact) / FRAMES_PER_SECOND;
  }
  float duration() const
  {
    return frames.empty()
               ? 0.0f
               : static_cast<float>(frames.size() - 1) / FRAMES_PER_SECOND;
  }
};

/** Left and right swapped, as seen in a mirror. */
inline Frame mirrored(const Frame& frame)
{
  Frame result = frame;
  for (std::size_t limb = 0; limb < LIMB_JOINTS; ++limb)
  {
    std::swap(result[joint(0, static_cast<Limb>(limb))],
              result[joint(1, static_cast<Limb>(limb))]);
  }
  for (Vec3& point : result) point.y = -point.y;
  return result;
}

/**
 * The pose `seconds` into the clip, held at both ends; `bounce` plays it
 * forwards and backwards for as long as asked, so it never jumps.
 */
inline Frame sample(const Clip& clip, float seconds, bool bounce = false)
{
  if (clip.frames.empty()) return {};
  const float duration = clip.duration();
  if (bounce && duration > 0.0f)
  {
    seconds = std::fmod(std::max(seconds, 0.0f), 2.0f * duration);
    if (seconds > duration) seconds = 2.0f * duration - seconds;
  }
  const float at = std::clamp(seconds, 0.0f, duration) * FRAMES_PER_SECOND;
  const std::size_t first =
      std::min(static_cast<std::size_t>(at), clip.frames.size() - 1);
  const std::size_t second = std::min(first + 1, clip.frames.size() - 1);
  const float share = at - static_cast<float>(first);
  Frame result;
  for (std::size_t index = 0; index < JOINTS; ++index)
  {
    result[index] = RenderMath::lerp(clip.frames[first][index],
                                     clip.frames[second][index], share);
  }
  return result;
}

struct Library
{
  std::array<Clip, CLIP_COUNT> clips;
};

/**
 * Reads the capture file. A missing or damaged file gives an empty library
 * (every clip empty), never a partial clip.
 */
inline Library load(const std::filesystem::path& path)
{
  constexpr std::uint32_t VERSION = 1;
  constexpr std::uint32_t MAX_FRAMES = 60 * 60;
  Library library;
  std::ifstream file(path, std::ios::binary);
  const auto read = [&file](void* into, std::size_t bytes)
  {
    file.read(static_cast<char*>(into), static_cast<std::streamsize>(bytes));
    return static_cast<bool>(file);
  };
  std::array<char, 4> magic{};
  std::uint32_t version = 0;
  std::uint32_t count = 0;
  if (!file || !read(magic.data(), magic.size()) ||
      std::memcmp(magic.data(), "P12M", magic.size()) != 0 ||
      !read(&version, sizeof version) || version != VERSION ||
      !read(&count, sizeof count) || count > CLIP_COUNT)
  {
    return {};
  }
  for (std::uint32_t index = 0; index < count; ++index)
  {
    std::array<std::uint32_t, 4> header{};  // id, frames, contact, leg
    if (!read(header.data(), sizeof header) || header[0] >= CLIP_COUNT ||
        header[1] == 0 || header[1] > MAX_FRAMES || header[2] >= header[1] ||
        header[3] > 1)
    {
      return {};
    }
    Clip& clip = library.clips[header[0]];
    clip.contact = header[2];
    clip.contactLeg = header[3];
    clip.frames.resize(header[1]);
    for (Frame& frame : clip.frames)
    {
      for (Vec3& point : frame)
      {
        std::array<float, 3> values{};
        if (!read(values.data(), sizeof values) || !std::isfinite(values[0]) ||
            !std::isfinite(values[1]) || !std::isfinite(values[2]))
        {
          return {};
        }
        point = {.x = values[0], .y = values[1], .z = values[2]};
      }
    }
  }
  return library;
}
}  // namespace MatchMocap
