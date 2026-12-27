#pragma once

// How many of the wanted pictures are made while the graphics card or the processor cannot keep up.

#include <algorithm>
#include <atomic>
#include <cstdint>

namespace aurora::gfx {
// When too many pictures come late there are fewer: only at every second time of the display, then at every third, as
// long as that is still more often than the game takes a step. After that the frames are shown as they are: those are
// drawn in any case. After a while more are tried again, less often each time that was in vain. One thread reports, and
// any may ask.
class PictureBudget {
public:
  // How a picture came. `longestStride` is the most times of the display from one picture to the next with which there
  // are still more pictures than steps, or 0 if the display is too slow for that anyway.
  void note(bool inTime, uint32_t longestStride) noexcept {
    if (longestStride == 0) {
      reset();
      return;
    }
    m_longest = longestStride;
    m_late += inTime ? 0 : 1;
    if (++m_noted < Window) {
      return;
    }
    const bool overloaded = m_late * 100 > Window * MostLatePercent;
    m_noted = 0;
    m_late = 0;
    ++m_windows;
    const uint32_t stride = std::min(m_stride.load(std::memory_order_relaxed), longestStride);
    if (overloaded) {
      m_patience = m_trying ? std::min(m_patience * 2, LongestPatience) : FirstPatience;
      m_trying = false;
      m_windows = 0;
      m_stride.store(stride < longestStride ? stride + 1 : 0, std::memory_order_relaxed);
    } else if (m_windows >= m_patience) {
      // It holds. With fewer pictures than wanted, one step back.
      m_windows = 0;
      m_trying = stride > 1;
      if (m_trying) {
        m_stride.store(stride - 1, std::memory_order_relaxed);
      } else {
        m_patience = FirstPatience;
      }
    }
  }

  // A frame was shown as it is. While that is because of the budget, the time until the next try passes with them.
  void note_plain_frame() noexcept {
    if (m_stride.load(std::memory_order_relaxed) != 0 || ++m_noted < Window) {
      return;
    }
    m_noted = 0;
    if (++m_windows >= m_patience) {
      m_windows = 0;
      m_trying = true;
      m_stride.store(m_longest, std::memory_order_relaxed);
    }
  }

  // At every how many times of the display a picture is shown. 0: the frames as they are, and nothing between them.
  [[nodiscard]] uint32_t stride() const noexcept { return m_stride.load(std::memory_order_relaxed); }

  // Another rate, or another display: what was learned counts no more.
  void reset() noexcept {
    m_noted = 0;
    m_late = 0;
    m_windows = 0;
    m_patience = FirstPatience;
    m_trying = false;
    m_stride.store(1, std::memory_order_relaxed);
  }

private:
  static constexpr uint32_t Window = 120;
  static constexpr uint32_t MostLatePercent = 20;
  static constexpr uint32_t FirstPatience = 5;
  static constexpr uint32_t LongestPatience = 80;
  uint32_t m_noted = 0;
  uint32_t m_late = 0;
  uint32_t m_windows = 0;
  uint32_t m_patience = FirstPatience;
  uint32_t m_longest = 1;
  bool m_trying = false;
  std::atomic_uint32_t m_stride = 1;
};
} // namespace aurora::gfx
