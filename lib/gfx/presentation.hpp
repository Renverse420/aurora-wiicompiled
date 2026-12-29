#pragma once

#include <aurora/gfx.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace aurora::gfx {
struct BlendedPicture;
}

namespace aurora::gfx::presentation {
// Records a successful surface present. `duplicated` marks a present that repeated the previous
// image instead of showing new motion, `interpolated` one that showed an interpolated slot rather
// than the native frame, and `waitNanos` how long acquiring and presenting the surface blocked.
void record_present(bool duplicated, bool interpolated = false, uint64_t waitNanos = 0, uint64_t deadlineNanos = 0,
                    uint64_t readyNanos = 0, uint64_t wakeNanos = 0, uint64_t presentCallNanos = 0,
                    uint64_t acquireNanos = 0, uint64_t acquireStartNanos = 0, uint64_t contentNanos = 0) noexcept;
// Counts an interpolated slot that was dropped instead of presented.
// admitRefused: dropped as surplus to the display rate; otherwise it was already too late to show.
void record_skipped_slot(bool admitRefused) noexcept;
uint32_t copy_present_history(AuroraPresentSample* samples, uint32_t capacity) noexcept;
AuroraPresentTiming snapshot_timing() noexcept;

struct Schedule {
  uint64_t baseNanos = 0;
  uint64_t intervalNanos = 0;
};
// Schedule set by the producer for the frame currently being ended.
Schedule present_schedule() noexcept;

// A frame presented without interpolated slots goes out at a steady offset after the retrace that
// started it instead of the moment it is ready, so production-time variance does not become present
// jitter. The offset follows the slowest recent ready time. Render worker only; 0 means present
// immediately.
uint64_t native_present_deadline(const Schedule& schedule) noexcept;
// Reports when a slotless native frame was ready to present (all GPU work submitted).
void report_native_ready(const Schedule& schedule, uint64_t readyNanos) noexcept;
bool producer_paced() noexcept;

// Paces presents in blocking present modes to the display refresh so surplus frames are dropped
// instead of stalling the producer. Render worker only.
bool admit_display_present(uint64_t atNanos) noexcept;
// Reports how long acquiring and presenting the surface blocked.
void report_display_present_wait(uint64_t waitNanos) noexcept;
// The display's vblank grid: the last vblank and the refresh period, on the now_nanos() clock.
struct VBlankGrid {
  uint64_t vblankNanos = 0;
  uint64_t periodNanos = 0;
  // The first vblank strictly after `atNanos`.
  uint64_t first_after(uint64_t atNanos) const noexcept;
};
// The window's display vblank grid where the platform reports one (Windows: DWM, primary display).
std::optional<VBlankGrid> display_vblank_grid() noexcept;
// display_vblank_grid() filtered against single off-phase reports (render worker only).
std::optional<VBlankGrid> tracked_vblank_grid() noexcept;
// Makes the vblank pacer start over (pacing switched, surface configured or released).
void reset_vblank_pacing() noexcept;
// Whether presents are paced against the display's vblanks (aurora_set_vblank_paced_presents).
bool vblank_paced_presents() noexcept;
// How long before a vblank the compositor takes the image it shows at that vblank.
uint64_t vblank_latch_lead(uint64_t periodNanos) noexcept;
// The vblank the last presented image is shown at (0 before the first vblank-paced present).
uint64_t last_shown_vblank() noexcept;
// Records a vblank-paced present by when Present was called, which decides the vblank it shows at.
void note_vblank_present(const VBlankGrid& grid, uint64_t presentCallNanos) noexcept;
// Whether the display refreshes fast enough to show frames between native frames `intervalNanos` apart.
bool display_shows_interpolation(uint64_t intervalNanos) noexcept;

// Frame interpolation. These are for the frame producer.
// Whether pictures that blend two frames are to be shown, and usually more than one for each frame.
bool blends_pictures() noexcept;
bool usually_several_pictures() noexcept;
// The pictures to show of the frame that is complete now. False if frame interpolation does not decide that.
bool plan_pictures(uint64_t completeNanos, std::vector<BlendedPicture>& pictures);
// How many retraces the game takes for a step, as far as it is known: 2 at 30 FPS.
uint32_t step_retraces() noexcept;
// And these for the render worker: how long the first picture of a frame took to prepare, pictures that were left out,
// and frames that were shown as they are.
void report_preparation(uint64_t nanos) noexcept;
// The frame producer has waited this long for a frame slot. The render worker keeps those until their pictures are
// shown.
void report_frame_slot_wait(uint64_t nanos) noexcept;
void report_skipped_picture() noexcept;
void report_plain_frame() noexcept;
// After another rate was set, on any thread.
void reset_picture_budget() noexcept;
// Follows the graphics card. Before it is given a picture: whether it is still busy with the one before.
bool is_graphics_card_busy() noexcept;
// A picture's scene can be submitted before the rest, which needs an image of the window.
// Returns the picture's number for note_scene_done, which may be called on any thread.
uint32_t note_scene_submitted() noexcept;
void note_scene_done(uint32_t number) noexcept;
bool is_scene_done(uint32_t number) noexcept;
struct PictureSubmission {
  // When the graphics card was given the picture, or its scene. When it was given the rest, 0 if that was all at once.
  uint64_t submitNanos = 0;
  uint64_t restNanos = 0;
  // As in BlendedPicture.
  uint64_t overdueNanos = 0;
  uint64_t lostNanos = 0;
  // The first one of its frame.
  bool first = false;
  // This thread had nothing to wait for since the picture before, and what is_graphics_card_busy() said.
  bool threadBusy = false;
  bool cardBusy = false;
  // It waited for the window's image, and the scene was done when that came.
  bool awaitedImage = false;
};
// All of a picture's commands have been submitted. Returns a number for note_picture_done, which may be called on any
// thread.
uint32_t note_picture_submitted(const PictureSubmission& submission) noexcept;
void note_picture_done(uint32_t number) noexcept;
// Follows the window, where the system says when an image was seen: this picture goes into image `number`
// (webgpu::last_window_image), and should be seen at `showNanos`. When it was, or 0 for never: on any thread.
void note_image(uint32_t number, uint64_t showNanos) noexcept;
void note_image_seen(uint32_t number, uint64_t seenNanos) noexcept;
bool is_picture_done(uint32_t number) noexcept;
// Waits like wait_until, and looks after the graphics card meanwhile.
void wait_for_picture(uint32_t number, uint64_t deadlineNanos) noexcept;
// For the render worker between its work: asks how far the graphics card is, as long as a picture isn't known to be
// done.
void look_after_pictures() noexcept;
// A picture was handed over, and the display had it wait this long. Render worker.
void report_picture_wait(uint64_t waitNanos, uint64_t latestNanos) noexcept;
// Whether the display's queue is full, so that the last picture came too late or each has to wait. One left out makes
// room. Once.
bool take_display_full() noexcept;

// steady_clock time in nanoseconds, the clock present schedules are expressed in.
uint64_t now_nanos() noexcept;
// Blocks until `deadlineNanos` with sub-millisecond precision; 0 returns immediately.
void wait_until(uint64_t deadlineNanos) noexcept;

// Guest-RAM write generation for a host range, or AURORA_GUEST_WRITE_UNTRACKED.
uint64_t guest_write_generation(const void* hostPtr, size_t size) noexcept;
// Reports a write Aurora made to guest RAM.
void notify_guest_write(const void* hostPtr, size_t size) noexcept;
} // namespace aurora::gfx::presentation
