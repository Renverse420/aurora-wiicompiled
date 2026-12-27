// Fewer pictures while the graphics card cannot keep up: how many, for how long, and never fewer than the game's steps.
#include <gtest/gtest.h>

#include "gfx/picture_budget.hpp"

namespace aurora::gfx {
namespace {
// Shows pictures, or plain frames when there are none, on a card that manages `possible` times of the display for one.
// Returns how many windows of 120 it took until the stride changed, up to `most`.
uint32_t run_until_change(PictureBudget& budget, uint32_t longest, uint32_t possible, uint32_t most = 1000) {
  const uint32_t before = budget.stride();
  for (uint32_t i = 1; i <= most * 120; ++i) {
    if (budget.stride() == 0) {
      budget.note_plain_frame();
    } else {
      budget.note(budget.stride() >= possible, longest);
    }
    if (budget.stride() != before) {
      return (i + 119) / 120;
    }
  }
  return most;
}

TEST(PictureBudgetTest, StaysWhileTheCardKeepsUp) {
  PictureBudget budget;
  EXPECT_EQ(run_until_change(budget, 2, 1, 200), 200u);
  EXPECT_EQ(budget.stride(), 1u);
}

TEST(PictureBudgetTest, SingleLatePicturesDoNotCount) {
  PictureBudget budget;
  for (int i = 0; i < 12000; ++i) {
    budget.note(i % 6 != 0, 2);
  }
  EXPECT_EQ(budget.stride(), 1u);
}

TEST(PictureBudgetTest, AtLeastAsManyPicturesAsSteps) {
  // 165 pictures a second and 60 steps: every second time is 82.5, every third would be 55.
  PictureBudget budget;
  EXPECT_EQ(run_until_change(budget, 2, 9), 1u);
  EXPECT_EQ(budget.stride(), 2u);
  EXPECT_EQ(run_until_change(budget, 2, 9), 1u);
  EXPECT_EQ(budget.stride(), 0u);
}

TEST(PictureBudgetTest, TriesAgainLessAndLessOften) {
  PictureBudget budget;
  run_until_change(budget, 2, 9);
  run_until_change(budget, 2, 9);
  ASSERT_EQ(budget.stride(), 0u);
  for (const uint32_t patience : {5u, 10u, 20u, 40u, 80u, 80u}) {
    EXPECT_EQ(run_until_change(budget, 2, 9), patience);
    EXPECT_EQ(budget.stride(), 2u);
    EXPECT_EQ(run_until_change(budget, 2, 9), 1u);
    EXPECT_EQ(budget.stride(), 0u);
  }
}

TEST(PictureBudgetTest, ComesBackWhenTheCardIsFree) {
  PictureBudget budget;
  run_until_change(budget, 3, 9);
  run_until_change(budget, 3, 9);
  run_until_change(budget, 3, 9);
  ASSERT_EQ(budget.stride(), 0u);
  EXPECT_EQ(run_until_change(budget, 3, 1), 5u);
  EXPECT_EQ(budget.stride(), 3u);
  EXPECT_EQ(run_until_change(budget, 3, 1), 5u);
  EXPECT_EQ(budget.stride(), 2u);
  EXPECT_EQ(run_until_change(budget, 3, 1), 5u);
  EXPECT_EQ(budget.stride(), 1u);
}

TEST(PictureBudgetTest, ASlowDisplayHasNothingToSpare) {
  // 50 pictures a second for 60 steps: leaving some out would only make it worse.
  PictureBudget budget;
  for (int i = 0; i < 2000; ++i) {
    budget.note(false, 0);
  }
  EXPECT_EQ(budget.stride(), 1u);
}

TEST(PictureBudgetTest, FollowsALowerLimit) {
  // From a display with 240 pictures a second to one with 120.
  PictureBudget budget;
  run_until_change(budget, 3, 9);
  run_until_change(budget, 3, 9);
  ASSERT_EQ(budget.stride(), 3u);
  EXPECT_EQ(run_until_change(budget, 1, 9), 1u);
  EXPECT_EQ(budget.stride(), 0u);
}
} // namespace
} // namespace aurora::gfx
