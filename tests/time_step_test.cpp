/* ---------------------------------------------------------------------
 * Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
 * Licensed under the Apache License, Version 2.0 (the "License")
 *
 * Author:    Ajeet Singh Yadav
 * Created:   December 2026
 *
 * Autodoc:   yes
 * ----------------------------------------------------------------------
 */

/* No sleeps: each test controls the outcome through limits, or loops until the clock has moved. */

#include "vertexnova/xwin/time_step.h"

#include <gtest/gtest.h>

#include <deque>
#include <numeric>

namespace vne::xwin {
namespace {

constexpr double kOneFramePerDay = 1.0 / 86400.0;
constexpr std::size_t kHistorySize = 10U;

class TimeStepTest : public ::testing::Test {
   protected:
    void SetUp() override {
        time_step_.setFrameRateLimitEnabled(false);
        time_step_.setSmoothingEnabled(false);
    }

    /** Updates until the clock has moved, for clocks coarser than one update. */
    double nextDelta() {
        do {
            EXPECT_TRUE(time_step_.update());
            deltas_.push_back(time_step_.getDeltaTime());
        } while (deltas_.back() <= 0.0);
        while (deltas_.size() > kHistorySize) {
            deltas_.pop_front();
        }
        return deltas_.back();
    }

    TimeStep time_step_;
    std::deque<double> deltas_;  ///< What the history inside TimeStep should hold
};

TEST_F(TimeStepTest, DeltaNeverExceedsTheLimit) {
    constexpr double kLimit = 1e-9;
    time_step_.setMaxDeltaTime(kLimit);
    for (int i = 0; i < 100; ++i) {
        ASSERT_TRUE(time_step_.update());
        ASSERT_GE(time_step_.getDeltaTime(), 0.0);
        ASSERT_LE(time_step_.getDeltaTime(), kLimit);
    }
}

TEST_F(TimeStepTest, NegativeLimitMeansZero) {
    time_step_.setMaxDeltaTime(-1.0);
    ASSERT_TRUE(time_step_.update());
    EXPECT_DOUBLE_EQ(time_step_.getDeltaTime(), 0.0);
    EXPECT_DOUBLE_EQ(time_step_.getFrameRate(), 0.0) << "no division by zero";
}

TEST_F(TimeStepTest, CountersFollowTheUpdates) {
    const double a = nextDelta();
    const double b = nextDelta();

    EXPECT_GE(time_step_.getFrameCount(), 2U);
    EXPECT_GE(time_step_.getElapsedTime(), a + b);
    EXPECT_LE(time_step_.getMinDeltaTime(), std::min(a, b));
    EXPECT_GE(time_step_.getMaxDeltaTime(), std::max(a, b));
    EXPECT_DOUBLE_EQ(time_step_.getDeltaTimeMs(), b * 1000.0);
    EXPECT_DOUBLE_EQ(time_step_.getFrameRate(), 1.0 / b);
}

TEST_F(TimeStepTest, AverageFrameRateWorksWithSmoothingOff) {
    EXPECT_DOUBLE_EQ(time_step_.getAverageFrameRate(), 0.0) << "nothing measured yet";

    const double delta = nextDelta();

    EXPECT_DOUBLE_EQ(time_step_.getAverageFrameRate(1U), 1.0 / delta);
    EXPECT_DOUBLE_EQ(time_step_.getAverageFrameRate(0U), 0.0);
}

TEST_F(TimeStepTest, AverageFrameRateCoversTheNewestFramesAfterTheHistoryWraps) {
    for (std::size_t i = 0; i < kHistorySize + 3U; ++i) {
        nextDelta();
    }
    const double total = std::accumulate(deltas_.begin(), deltas_.end(), 0.0);
    EXPECT_NEAR(time_step_.getAverageFrameRate() * total, static_cast<double>(kHistorySize), 1e-6);
    EXPECT_DOUBLE_EQ(time_step_.getAverageFrameRate(1U), 1.0 / deltas_.back());
}

TEST_F(TimeStepTest, SmoothedDeltaIsTheMeanOfTheHistory) {
    for (std::size_t i = 0; i < kHistorySize; ++i) {
        nextDelta();
    }
    time_step_.setSmoothingEnabled(true);
    ASSERT_TRUE(time_step_.update());
    EXPECT_NEAR(time_step_.getDeltaTime() * time_step_.getAverageFrameRate(), 1.0, 1e-9);
}

TEST_F(TimeStepTest, LimiterRejectsAFrameThatIsTooEarly) {
    time_step_.setFrameRateLimitEnabled(true);
    time_step_.setTargetFrameRate(kOneFramePerDay);
    time_step_.markRendered();

    EXPECT_FALSE(time_step_.shouldRender());
    EXPECT_FALSE(time_step_.update());
    EXPECT_EQ(time_step_.getFrameCount(), 0U);

    time_step_.setFrameRateLimitEnabled(false);
    EXPECT_TRUE(time_step_.shouldRender());
    EXPECT_TRUE(time_step_.update());
}

TEST_F(TimeStepTest, TargetOfZeroOrLessMeansNoLimit) {
    for (const double target : {0.0, -30.0}) {
        TimeStep unlimited(target);
        EXPECT_TRUE(unlimited.isFrameRateLimitEnabled());
        EXPECT_TRUE(unlimited.shouldRender());
        EXPECT_TRUE(unlimited.update());
    }
}

TEST_F(TimeStepTest, ResetForgetsMeasurementsAndKeepsSettings) {
    time_step_.setTargetFrameRate(30.0);
    nextDelta();

    time_step_.reset();

    EXPECT_EQ(time_step_.getFrameCount(), 0U);
    EXPECT_DOUBLE_EQ(time_step_.getElapsedTime(), 0.0);
    EXPECT_DOUBLE_EQ(time_step_.getMaxDeltaTime(), 0.0);
    EXPECT_DOUBLE_EQ(time_step_.getAverageFrameRate(), 0.0);
    EXPECT_DOUBLE_EQ(time_step_.getTargetFrameRate(), 30.0);
    EXPECT_FALSE(time_step_.isSmoothingEnabled());
}

}  // namespace
}  // namespace vne::xwin
