#include <gtest/gtest.h>

#ifndef ARDUINO
#define ARDUINO_MOCK
#endif

#include "logic.h"

// ═══════════════════════════════════════════════════════════════════════════════
// Debounce State Machine Tests
// ═══════════════════════════════════════════════════════════════════════════════

class DebounceTest : public ::testing::Test {
protected:
  DebounceState state;

  void SetUp() override {
    state.init();
  }
};

TEST_F(DebounceTest, InitialStateIsOpen) {
  EXPECT_EQ(state.currentState, BTN_STATE_OPEN);
}

TEST_F(DebounceTest, SingleLowSampleIsFilteredAsNoise) {
  EXPECT_FALSE(state.update(BTN_STATE_PRESSED, 0));
  EXPECT_FALSE(state.update(BTN_STATE_OPEN, 0));
  EXPECT_FALSE(state.update(BTN_STATE_PRESSED, 1));
  EXPECT_EQ(state.currentState, BTN_STATE_OPEN);
}

TEST_F(DebounceTest, PressIsReportedOnSecondSampleWithoutWaitingToSettle) {
  EXPECT_FALSE(state.update(BTN_STATE_PRESSED, 1000));
  EXPECT_TRUE(state.update(BTN_STATE_PRESSED, 1000));
  EXPECT_EQ(state.currentState, BTN_STATE_PRESSED);
}

TEST_F(DebounceTest, BounceDuringLockoutIsIgnored) {
  state.update(BTN_STATE_PRESSED, 0);
  ASSERT_TRUE(state.update(BTN_STATE_PRESSED, 0));
  for (unsigned long t = 1; t < debounceLockoutMs; ++t) {
    EXPECT_FALSE(state.update(t % 2, t));
  }
  EXPECT_EQ(state.currentState, BTN_STATE_PRESSED);
}

TEST_F(DebounceTest, ReleaseAcceptedAfterLockout) {
  state.update(BTN_STATE_PRESSED, 0);
  ASSERT_TRUE(state.update(BTN_STATE_PRESSED, 0));
  state.update(BTN_STATE_OPEN, 10);
  state.update(BTN_STATE_OPEN, 24);
  EXPECT_EQ(state.currentState, BTN_STATE_PRESSED);
  EXPECT_FALSE(state.update(BTN_STATE_OPEN, 25));
  EXPECT_TRUE(state.update(BTN_STATE_OPEN, 25));
  EXPECT_EQ(state.currentState, BTN_STATE_OPEN);
}

TEST_F(DebounceTest, ReturningToCurrentStateResetsConfirmation) {
  EXPECT_FALSE(state.update(BTN_STATE_PRESSED, 0));
  EXPECT_FALSE(state.update(BTN_STATE_OPEN, 0));
  EXPECT_FALSE(state.update(BTN_STATE_PRESSED, 0));
  EXPECT_TRUE(state.update(BTN_STATE_PRESSED, 0));
}

TEST_F(DebounceTest, CustomLockout) {
  state.init(50);
  state.update(BTN_STATE_PRESSED, 0);
  ASSERT_TRUE(state.update(BTN_STATE_PRESSED, 0));
  state.update(BTN_STATE_OPEN, 49);
  EXPECT_FALSE(state.update(BTN_STATE_OPEN, 49));
  state.update(BTN_STATE_OPEN, 50);
  EXPECT_TRUE(state.update(BTN_STATE_OPEN, 50));
}

TEST_F(DebounceTest, LockoutHandlesMillisOverflow) {
  const unsigned long nearMax = static_cast<unsigned long>(-10);
  state.update(BTN_STATE_PRESSED, nearMax);
  ASSERT_TRUE(state.update(BTN_STATE_PRESSED, nearMax));
  state.update(BTN_STATE_OPEN, nearMax + 24);
  EXPECT_FALSE(state.update(BTN_STATE_OPEN, nearMax + 24));
  state.update(BTN_STATE_OPEN, nearMax + 25);
  EXPECT_TRUE(state.update(BTN_STATE_OPEN, nearMax + 25));
}

TEST_F(DebounceTest, NonZeroSampleIsTreatedAsOpen) {
  EXPECT_FALSE(state.update(5, 0));
  EXPECT_EQ(state.currentState, BTN_STATE_OPEN);
}

// ═══════════════════════════════════════════════════════════════════════════════
// Switch Handler Routing Logic Tests
// ═══════════════════════════════════════════════════════════════════════════════

class SwitchHandlerTest : public ::testing::Test {};

TEST_F(SwitchHandlerTest, SwitchButtonsExecuteOnPressOnly) {
  for (uint8_t btnId : {1, 2, 3}) {
    EXPECT_EQ(classifySwitchEvent(btnId, BTN_STATE_PRESSED, true), SwitchAction::ExecuteSwitch);
    EXPECT_EQ(classifySwitchEvent(btnId, BTN_STATE_OPEN, true), SwitchAction::None);
  }
}

TEST_F(SwitchHandlerTest, NavigationButtonsNavigateOnReleaseOnly) {
  for (uint8_t btnId : {4, 5}) {
    EXPECT_EQ(classifySwitchEvent(btnId, BTN_STATE_PRESSED, true), SwitchAction::None);
    EXPECT_EQ(classifySwitchEvent(btnId, BTN_STATE_OPEN, true),
              btnId == 4 ? SwitchAction::NavigateNext : SwitchAction::NavigatePrev);
  }
}

TEST_F(SwitchHandlerTest, AllButtonsIgnoredBeforeLoaded) {
  for (uint8_t btnId : {1, 2, 3, 4, 5}) {
    EXPECT_EQ(classifySwitchEvent(btnId, BTN_STATE_PRESSED, false), SwitchAction::None);
    EXPECT_EQ(classifySwitchEvent(btnId, BTN_STATE_OPEN, false), SwitchAction::None);
  }
}

TEST_F(SwitchHandlerTest, InvalidButtonsAndStatesIgnored) {
  for (uint8_t btnId : {0, 6, 255}) {
    EXPECT_EQ(classifySwitchEvent(btnId, BTN_STATE_PRESSED, true), SwitchAction::None);
    EXPECT_EQ(classifySwitchEvent(btnId, BTN_STATE_OPEN, true), SwitchAction::None);
  }
  for (uint8_t btnId : {1, 2, 3, 4, 5}) {
    EXPECT_EQ(classifySwitchEvent(btnId, 2, true), SwitchAction::None);
  }
}

TEST_F(SwitchHandlerTest, ShortAndLongNavigationHoldsBothNavigateOnce) {
  for (uint8_t btnId : {4, 5}) {
    for (unsigned long duration : {100UL, 3000UL, 10000UL}) {
      DebounceState button;
      button.init();
      button.update(BTN_STATE_PRESSED, 10000);
      ASSERT_TRUE(button.update(BTN_STATE_PRESSED, 10000));
      EXPECT_EQ(classifySwitchEvent(btnId, button.currentState, true), SwitchAction::None);
      EXPECT_FALSE(button.update(BTN_STATE_PRESSED, 10000 + duration));
      button.update(BTN_STATE_OPEN, 10000 + duration);
      ASSERT_TRUE(button.update(BTN_STATE_OPEN, 10000 + duration));
      EXPECT_EQ(classifySwitchEvent(btnId, button.currentState, true),
                btnId == 4 ? SwitchAction::NavigateNext : SwitchAction::NavigatePrev);
      EXPECT_FALSE(button.update(BTN_STATE_OPEN, 10100 + duration));
    }
  }
}
