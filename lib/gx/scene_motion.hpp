#pragma once

// Where the surfaces of the current frame were in the previous one, for DLSS.

#include <aurora/math.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace aurora::gx {
// An affine transform, in the precision that its inverse needs far away from the origin.
struct Affine {
  std::array<std::array<double, 4>, 3> rows{};

  static Affine from(const Mat3x4<float>& matrix) noexcept;
  [[nodiscard]] Mat3x4<float> to_float() const noexcept;
  [[nodiscard]] std::optional<Affine> inverse() const noexcept;
  // This transform after `other`.
  [[nodiscard]] Affine after(const Affine& other) const noexcept;
};

// Finds out how the camera moved between two frames. The guest only gives us model-view matrices, but for everything
// that stands still in the world, previous * inverse(current) is the same transform, whatever its own placement is:
// from the current view space into the previous one. The transform that most of the geometry agrees on is the camera's.
class CameraMotionVote {
public:
  void add(const Mat3x4<float>& previous, const Mat3x4<float>& current, uint32_t vertices);
  [[nodiscard]] std::optional<Affine> decide() const noexcept;
  void clear() noexcept { m_candidates.clear(); }

private:
  struct Candidate {
    Affine motion;
    uint64_t vertices = 0;
  };
  std::vector<Candidate> m_candidates;
};

// Whether the camera turned so far within one frame that hardly anything in the picture was in the previous one, as
// when a player looks behind. Judged by the far distance, where only the direction counts.
bool looks_elsewhere(const Mat4x4<float>& projection, const Affine& toPreviousView) noexcept;

// The previous pose to use for a draw found in both frames. A part that spins fast (a wheel turns further than it seems
// to within one frame) keeps its current rotation, or its surface would be sent far across the part.
Mat3x4<float> previous_pose(const Mat3x4<float>& previous, const Mat3x4<float>& current) noexcept;

// What the vertex shader needs to find a vertex in the previous picture: the rows of projection * pose that give clip
// x, y and w.
using MotionRows = std::array<float, 12>;
MotionRows motion_rows(const Mat4x4<float>& projection, const Mat3x4<float>& pose) noexcept;
// Rows that put every vertex far outside the previous picture, for surfaces without a past.
MotionRows motion_rows_without_past(const Mat4x4<float>& projection, const Mat3x4<float>& pose) noexcept;

// Matrices for vectors multiplied from the left, rows first, as NGX takes them.
using RowMatrix = std::array<float, 16>;
struct CameraMatrices {
  RowMatrix viewToClip{};
  RowMatrix clipToView{};
  RowMatrix clipToPreviousClip{};
  RowMatrix previousClipToClip{};
  float nearPlane = 1.f;
  float farPlane = 1.f;
  float fieldOfView = 1.f;
  float aspectRatio = 1.f;
};
// From GX projections as the shader gets them (depth 1 at the near plane and 0 far away). `toPreviousView` leads from
// the current view space to the previous one. Empty if a projection cannot be inverted.
std::optional<CameraMatrices> camera_matrices(const Mat4x4<float>& projection, const Mat4x4<float>& previousProjection,
                                              const Affine& toPreviousView) noexcept;
} // namespace aurora::gx
