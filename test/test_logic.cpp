#include <gtest/gtest.h>
#include "logic.h"
#include "display_buffer.h"
#include <string>
#include <vector>

TEST(MidiFileActivity, PlaybackWithoutSentEventsRemainsDark) {
  MidiFileActivity activity;
  EXPECT_FALSE(activity.visible(false, 0));
  EXPECT_FALSE(activity.visible(true, 0));
  EXPECT_FALSE(activity.visible(true, 1000));
}

TEST(MidiFileActivity, SentEventsLightForExactlyOneHundredMilliseconds) {
  MidiFileActivity activity;
  activity.recordSent(1000);
  activity.markDisplayed(1000);
  EXPECT_TRUE(activity.visible(true, 1000));
  EXPECT_TRUE(activity.visible(true, 1099));
  EXPECT_FALSE(activity.visible(true, 1100));
  EXPECT_FALSE(activity.visible(true, 2000));
}

TEST(MidiFileActivity, DenseEventsExtendThePulseUntilTheLastEventExpires) {
  MidiFileActivity activity;
  activity.recordSent(1000);
  activity.recordSent(1050);
  activity.markDisplayed(1050);
  EXPECT_TRUE(activity.visible(true, 1100));
  EXPECT_TRUE(activity.visible(true, 1149));
  EXPECT_FALSE(activity.visible(true, 1150));
}

TEST(MidiFileActivity, StopAndRestartCannotDisplayStaleActivity) {
  MidiFileActivity activity;
  activity.recordSent(1000);
  EXPECT_FALSE(activity.visible(false, 1001));
  activity.reset();
  EXPECT_FALSE(activity.visible(true, 1002));
  activity.recordSent(1003);
  EXPECT_TRUE(activity.visible(true, 1003));
}

TEST(MidiFileActivity, HandlesMillisWraparoundAndAnEventAtZero) {
  MidiFileActivity activity;
  activity.recordSent(UINT32_MAX - 49);
  activity.markDisplayed(UINT32_MAX - 49);
  EXPECT_TRUE(activity.visible(true, 49));
  EXPECT_FALSE(activity.visible(true, 50));
  activity.recordSent(0);
  activity.markDisplayed(0);
  EXPECT_TRUE(activity.visible(true, 0));
  EXPECT_FALSE(activity.visible(true, 100));
}

TEST(MidiFileActivity, ReservesOnlyTheLastColumnDuringPlayback) {
  EXPECT_EQ(presetNameColumns(false), 20);
  EXPECT_EQ(presetNameColumns(true), 19);
  EXPECT_EQ(20 - presetNameColumns(true), 1);  // A 20-character name must scroll.
}

TEST(MidiFileActivity, DelayedDisplayCannotLoseTransmittedEvent) {
  MidiFileActivity activity;
  activity.recordSent(1000);
  EXPECT_TRUE(activity.visible(true, 1500));
  activity.markDisplayed(1500);
  EXPECT_TRUE(activity.visible(true, 1599));
  EXPECT_FALSE(activity.visible(true, 1600));
}

TEST(MidiFileActivity, RedrawDoesNotKeepExtendingAnAlreadyDisplayedPulse) {
  MidiFileActivity activity;
  activity.recordSent(1000);
  activity.markDisplayed(1010);
  activity.markDisplayed(1050);
  EXPECT_TRUE(activity.visible(true, 1109));
  EXPECT_FALSE(activity.visible(true, 1110));
}

TEST(MidiFileActivity, NewEventExtendsVisiblePulseButStopDiscardsPendingDisplay) {
  MidiFileActivity activity;
  activity.recordSent(1000);
  activity.markDisplayed(1010);
  activity.recordSent(1050);
  activity.markDisplayed(1060);
  EXPECT_TRUE(activity.visible(true, 1159));
  EXPECT_FALSE(activity.visible(true, 1160));
  activity.recordSent(1200);
  EXPECT_FALSE(activity.visible(false, 1201));
  activity.reset();
  EXPECT_FALSE(activity.visible(true, 1202));
}

namespace {
struct ActivityDisplay {
  int column = -1;
  int row = -1;
  int writes = 0;
  char character = ' ';
  void setCursor(int x, int y) { column = x; row = y; }
  void print(char value) { character = value; ++writes; }
};
}

TEST(MidiFileActivity, DelayedLcdServiceDrawsTopRightThenClearsAfterVisibleHold) {
  ActivityDisplay lcd;
  MidiFileActivity activity;
  bool displayed = false;
  activity.recordSent(1000);
  drawMidiFileActivity(lcd, activity, true, displayed, 1500);
  EXPECT_EQ(lcd.column, 19);
  EXPECT_EQ(lcd.row, 0);
  EXPECT_EQ(lcd.character, '*');
  EXPECT_TRUE(displayed);
  drawMidiFileActivity(lcd, activity, true, displayed, 1599);
  EXPECT_EQ(lcd.writes, 1);
  drawMidiFileActivity(lcd, activity, true, displayed, 1600);
  EXPECT_EQ(lcd.character, ' ');
  EXPECT_FALSE(displayed);
  EXPECT_EQ(lcd.writes, 2);
}

TEST(MidiFileActivity, PresetRedrawAndOverlayClearRestoreTheLitIndicator) {
  ActivityDisplay lcd;
  MidiFileActivity activity;
  bool displayed = false;
  activity.recordSent(1000);
  drawMidiFileActivity(lcd, activity, true, displayed, 1000);
  lcd.character = ' ';
  drawMidiFileActivity(lcd, activity, true, displayed, 1020, true);
  EXPECT_EQ(lcd.character, '*');
  lcd.character = ' ';
  displayed = false;
  drawMidiFileActivity(lcd, activity, true, displayed, 1030);
  EXPECT_EQ(lcd.character, '*');
  drawMidiFileActivity(lcd, activity, true, displayed, 1100);
  EXPECT_EQ(lcd.character, ' ');
}

TEST(MidiFileActivity, AlreadyLitIndicatorAcknowledgesNewEventsAndStopClearsIt) {
  ActivityDisplay lcd;
  MidiFileActivity activity;
  bool displayed = false;
  activity.recordSent(1000);
  drawMidiFileActivity(lcd, activity, true, displayed, 1000);
  activity.recordSent(1090);
  drawMidiFileActivity(lcd, activity, true, displayed, 1095);
  EXPECT_EQ(lcd.writes, 1);
  EXPECT_FALSE(activity.pendingDisplay);
  drawMidiFileActivity(lcd, activity, true, displayed, 1194);
  EXPECT_EQ(lcd.character, '*');
  drawMidiFileActivity(lcd, activity, false, displayed, 1195);
  EXPECT_EQ(lcd.character, ' ');
  EXPECT_FALSE(displayed);
}

// ═══════════════════════════════════════════════════════════════════════════════
// ClampMidi
// ═══════════════════════════════════════════════════════════════════════════════

TEST(ClampMidi, BelowMinimum) {
  EXPECT_EQ(clampMidi(-1), 0);
}

TEST(ClampMidi, AtMinimum) {
  EXPECT_EQ(clampMidi(0), 0);
}

TEST(ClampMidi, InRange) {
  EXPECT_EQ(clampMidi(64), 64);
}

TEST(ClampMidi, AtMaximum) {
  EXPECT_EQ(clampMidi(127), 127);
}

TEST(ClampMidi, AboveMaximum) {
  EXPECT_EQ(clampMidi(128), 127);
}

TEST(ClampMidi, LargeNegative) {
  EXPECT_EQ(clampMidi(-1000), 0);
}

TEST(ClampMidi, LargePositive) {
  EXPECT_EQ(clampMidi(1000), 127);
}

// ═══════════════════════════════════════════════════════════════════════════════
// ConfiguredMidiTempoOverride
// ═══════════════════════════════════════════════════════════════════════════════

TEST(ConfiguredMidiTempoOverride, UsesConfiguredPositiveTempo) {
  EXPECT_EQ(configuredMidiTempoOverride(true, 120), 120);
}

TEST(ConfiguredMidiTempoOverride, MissingTempoUsesMidiFileTempo) {
  EXPECT_EQ(configuredMidiTempoOverride(false, 0), 0);
}

TEST(ConfiguredMidiTempoOverride, ZeroTempoUsesMidiFileTempo) {
  EXPECT_EQ(configuredMidiTempoOverride(true, 0), 0);
}

TEST(ConfiguredMidiTempoOverride, NegativeTempoUsesMidiFileTempo) {
  EXPECT_EQ(configuredMidiTempoOverride(true, -1), 0);
}

// ═══════════════════════════════════════════════════════════════════════════════
// ConfiguredPresetMidiClockTempo
// ═══════════════════════════════════════════════════════════════════════════════

TEST(ConfiguredPresetMidiClockTempo, DisabledClockDoesNotRequireTempo) {
  EXPECT_EQ(configuredPresetMidiClockTempo(false, false, 0), 0);
}

TEST(ConfiguredPresetMidiClockTempo, UsesConfiguredPositiveTempo) {
  EXPECT_EQ(configuredPresetMidiClockTempo(true, true, 120), 120);
}

TEST(ConfiguredPresetMidiClockTempo, MissingTempoIsInvalidWhenEnabled) {
  EXPECT_EQ(configuredPresetMidiClockTempo(true, false, 0), -1);
}

TEST(ConfiguredPresetMidiClockTempo, NonPositiveTempoIsInvalidWhenEnabled) {
  EXPECT_EQ(configuredPresetMidiClockTempo(true, true, 0), -1);
  EXPECT_EQ(configuredPresetMidiClockTempo(true, true, -1), -1);
}

TEST(ConfiguredPresetMidiClockTempo, TempoMustFitMidiClockState) {
  EXPECT_EQ(configuredPresetMidiClockTempo(true, true, 65535), 65535);
  EXPECT_EQ(configuredPresetMidiClockTempo(true, true, 65536), -1);
}

// ═══════════════════════════════════════════════════════════════════════════════
// MidiClockIntervalForTempo
// ═══════════════════════════════════════════════════════════════════════════════

TEST(MidiClockIntervalForTempo, ZeroTempoDisablesClock) {
  EXPECT_EQ(midiClockIntervalForTempo(0), 0U);
}

TEST(MidiClockIntervalForTempo, Calculates24PpqnIntervalAt120Bpm) {
  EXPECT_EQ(midiClockIntervalForTempo(120), 20833U);
}

TEST(MidiClockIntervalForTempo, Calculates24PpqnIntervalAt60Bpm) {
  EXPECT_EQ(midiClockIntervalForTempo(60), 41666U);
}

TEST(MidiFileClockMode, DisabledFileClockDoesNotRequestTransportOrClock) {
  EXPECT_EQ(midiFileClockMode(false, false, false), MidiFileClockMode::Disabled);
  EXPECT_EQ(midiFileClockMode(false, true, false), MidiFileClockMode::Disabled);
  EXPECT_EQ(midiFileClockMode(false, true, true), MidiFileClockMode::Disabled);
}

TEST(MidiFileClockMode, ActivePresetClockRetainsPriority) {
  EXPECT_EQ(midiFileClockMode(true, true, false), MidiFileClockMode::TransportOnly);
}

TEST(MidiFileClockMode, NoActiveClockAllowsFileClock) {
  EXPECT_EQ(midiFileClockMode(true, false, false), MidiFileClockMode::ClockAndTransport);
}

TEST(MidiFileClockMode, InactivePresetClockDoesNotBlockFileClock) {
  EXPECT_EQ(configuredPresetMidiClockTempo(true, false, 0), -1);
  EXPECT_EQ(midiFileClockMode(true, false, false), MidiFileClockMode::ClockAndTransport);
}

TEST(MidiFileClockMode, FileOwnedClockDoesNotBlockFileClock) {
  EXPECT_EQ(midiFileClockMode(true, true, true), MidiFileClockMode::ClockAndTransport);
  EXPECT_EQ(midiFileClockMode(true, false, true), MidiFileClockMode::ClockAndTransport);
}

TEST(MidiFilePlaybackActions, SendsStartWhenFileClockTempoIsZero) {
  const MidiFilePlaybackActions actions = midiFilePlaybackActions(true, false, false, 0);

  EXPECT_EQ(actions.clockMode, MidiFileClockMode::ClockAndTransport);
  EXPECT_TRUE(actions.sendStart);
  EXPECT_FALSE(actions.startClock);
}

TEST(MidiFilePlaybackActions, ActivePresetClockSendsStartWithoutStartingFileClock) {
  const MidiFilePlaybackActions actions = midiFilePlaybackActions(true, true, false, 120);

  EXPECT_EQ(actions.clockMode, MidiFileClockMode::TransportOnly);
  EXPECT_TRUE(actions.sendStart);
  EXPECT_FALSE(actions.startClock);
}

TEST(MidiFilePlaybackActions, DisabledFileClockSendsNeitherStartNorClock) {
  const MidiFilePlaybackActions actions = midiFilePlaybackActions(false, false, false, 120);

  EXPECT_EQ(actions.clockMode, MidiFileClockMode::Disabled);
  EXPECT_FALSE(actions.sendStart);
  EXPECT_FALSE(actions.startClock);
}

// ═══════════════════════════════════════════════════════════════════════════════
// ExtractNumber
// ═══════════════════════════════════════════════════════════════════════════════

TEST(ExtractNumber, SingleDigit) {
  EXPECT_EQ(extractNumber("1.json"), 1);
}

TEST(ExtractNumber, MultiDigit) {
  EXPECT_EQ(extractNumber("100.json"), 100);
}

TEST(ExtractNumber, NonNumericFilename) {
  EXPECT_EQ(extractNumber("abc.json"), 0);
}

TEST(ExtractNumber, MixedNumericPrefix) {
  EXPECT_EQ(extractNumber("12abc.json"), 12);
}

TEST(ExtractNumber, EmptyString) {
  EXPECT_EQ(extractNumber(""), 0);
}

TEST(ExtractNumber, JustDigits) {
  EXPECT_EQ(extractNumber("42"), 42);
}

TEST(ExtractNumber, LeadingZeros) {
  EXPECT_EQ(extractNumber("007.json"), 7);
}

TEST(ExtractNumber, LargeNumber) {
  EXPECT_EQ(extractNumber("999.json"), 999);
}

// ═══════════════════════════════════════════════════════════════════════════════
// ComparePresetNames
// ═══════════════════════════════════════════════════════════════════════════════

TEST(ComparePresetNames, FirstSmaller) {
  char a[maxPresetNameLength] = "1.json";
  char b[maxPresetNameLength] = "2.json";
  EXPECT_LT(comparePresetNames(a, b), 0);
}

TEST(ComparePresetNames, FirstLarger) {
  char a[maxPresetNameLength] = "10.json";
  char b[maxPresetNameLength] = "2.json";
  EXPECT_GT(comparePresetNames(a, b), 0);
}

TEST(ComparePresetNames, Equal) {
  char a[maxPresetNameLength] = "5.json";
  char b[maxPresetNameLength] = "5.json";
  EXPECT_EQ(comparePresetNames(a, b), 0);
}

TEST(ComparePresetNames, NumericSortNotLexicographic) {
  // Lexicographic: "10" < "2", but numeric: 10 > 2
  char a[maxPresetNameLength] = "10.json";
  char b[maxPresetNameLength] = "9.json";
  EXPECT_GT(comparePresetNames(a, b), 0);
}

TEST(ComparePresetNames, NonNumericFallsBackToLexicographic) {
  char a[maxPresetNameLength] = "abc.json";
  char b[maxPresetNameLength] = "def.json";
  // Both extract 0, so falls back to strncmp
  EXPECT_LT(comparePresetNames(a, b), 0);
}

TEST(ComparePresetNames, NumericVsNonNumeric) {
  char a[maxPresetNameLength] = "1.json";
  char b[maxPresetNameLength] = "abc.json";
  // a extracts 1, b extracts 0 → a > b
  EXPECT_GT(comparePresetNames(a, b), 0);
}

TEST(ComparePresetNames, SortFullList) {
  char names[][maxPresetNameLength] = {
    "10.json", "2.json", "1.json", "20.json", "3.json", "100.json"
  };
  qsort(names, 6, sizeof(names[0]), comparePresetNames);
  EXPECT_STREQ(names[0], "1.json");
  EXPECT_STREQ(names[1], "2.json");
  EXPECT_STREQ(names[2], "3.json");
  EXPECT_STREQ(names[3], "10.json");
  EXPECT_STREQ(names[4], "20.json");
  EXPECT_STREQ(names[5], "100.json");
}

// ═══════════════════════════════════════════════════════════════════════════════
// HasElapsed
// ═══════════════════════════════════════════════════════════════════════════════

TEST(HasElapsed, NotYetElapsed) {
  EXPECT_FALSE(hasElapsed(100, 50, 100));
}

TEST(HasElapsed, ExactlyElapsed) {
  EXPECT_TRUE(hasElapsed(150, 50, 100));
}

TEST(HasElapsed, PastElapsed) {
  EXPECT_TRUE(hasElapsed(200, 50, 100));
}

TEST(HasElapsed, ZeroDuration) {
  EXPECT_TRUE(hasElapsed(100, 100, 0));
}

TEST(HasElapsed, UnsignedOverflowElapsed) {
  // Simulates millis() wrap-around: start near max, current past zero
  // On Arduino/Teensy unsigned long is 32-bit.  On 64-bit Linux it's 64-bit.
  // Use values that work correctly under both widths.
  const unsigned long start = (unsigned long)(-50);  // near max
  const unsigned long current = start + 100;         // 100ms after start (wraps on 32-bit)
  EXPECT_TRUE(hasElapsed(current, start, 100));
}

TEST(HasElapsed, UnsignedOverflowNotYetElapsed) {
  const unsigned long start = (unsigned long)(-50);
  const unsigned long current = start + 30;          // only 30ms after start
  EXPECT_FALSE(hasElapsed(current, start, 100));
}

TEST(HasElapsed, EepromCommitDelay) {
  EXPECT_FALSE(hasElapsed(199, 0, eepromCommitDelayMs));
  EXPECT_TRUE(hasElapsed(200, 0, eepromCommitDelayMs));
}

// ═══════════════════════════════════════════════════════════════════════════════
// CalculateCenterPadding
// ═══════════════════════════════════════════════════════════════════════════════

TEST(CalculateCenterPadding, ShortText) {
  // "PLAY" = 4 chars → (20-4)/2 = 8
  EXPECT_EQ(calculateCenterPadding(4), 8);
}

TEST(CalculateCenterPadding, EmptyText) {
  EXPECT_EQ(calculateCenterPadding(0), 10);
}

TEST(CalculateCenterPadding, FullWidth) {
  EXPECT_EQ(calculateCenterPadding(20), 0);
}

TEST(CalculateCenterPadding, ExceedsWidth) {
  // Text longer than LCD is clamped to lcdColumnCount before padding
  EXPECT_EQ(calculateCenterPadding(30), 0);
}

TEST(CalculateCenterPadding, OddLength) {
  // 5 chars → (20-5)/2 = 7 (integer division floors)
  EXPECT_EQ(calculateCenterPadding(5), 7);
}

TEST(CalculateCenterPadding, SingleChar) {
  EXPECT_EQ(calculateCenterPadding(1), 9);
}

// ═══════════════════════════════════════════════════════════════════════════════
// CalculateSwitchPadding
// ═══════════════════════════════════════════════════════════════════════════════

TEST(CalculateSwitchPadding, EvenDistribution) {
  int left, right;
  calculateSwitchPadding(4, 4, 4, left, right);
  // total=12, remaining=8 → left=4, right=4
  EXPECT_EQ(left, 4);
  EXPECT_EQ(right, 4);
}

TEST(CalculateSwitchPadding, OddRemainder) {
  int left, right;
  calculateSwitchPadding(4, 4, 3, left, right);
  // total=11, remaining=9 → left=4, right=5
  EXPECT_EQ(left, 4);
  EXPECT_EQ(right, 5);
}

TEST(CalculateSwitchPadding, OverflowsWidth) {
  int left, right;
  calculateSwitchPadding(10, 10, 10, left, right);
  // total=30 >= 20 → both 0
  EXPECT_EQ(left, 0);
  EXPECT_EQ(right, 0);
}

TEST(CalculateSwitchPadding, EmptyLabels) {
  int left, right;
  calculateSwitchPadding(0, 0, 0, left, right);
  // total=0, remaining=20 → left=10, right=10
  EXPECT_EQ(left, 10);
  EXPECT_EQ(right, 10);
}

TEST(CalculateSwitchPadding, TotalFillsExactly) {
  int left, right;
  calculateSwitchPadding(8, 6, 6, left, right);
  // total=20, remaining=0 → both 0
  EXPECT_EQ(left, 0);
  EXPECT_EQ(right, 0);
}

TEST(CalculateSwitchPadding, TypicalPresetLayout) {
  // e.g. "DIST" (4) + "DELAY" (5) + "REV" (3) = 12 → remaining=8
  int left, right;
  calculateSwitchPadding(4, 5, 3, left, right);
  EXPECT_EQ(left, 4);
  EXPECT_EQ(right, 4);
  // Verify total fills LCD: 4 + 4 + 5 + 4 + 3 = 20
  EXPECT_EQ(4 + left + 5 + right + 3, lcdColumnCount);
}

// ═══════════════════════════════════════════════════════════════════════════════
// AdjacentPresetIndex: next
// ═══════════════════════════════════════════════════════════════════════════════

TEST(AdjacentPresetIndex, CanAdvance) {
  EXPECT_EQ(adjacentPresetIndex(0, 10, 1), 1);
}

TEST(AdjacentPresetIndex, AtLastPreset) {
  EXPECT_EQ(adjacentPresetIndex(9, 10, 1), 0);
}

TEST(AdjacentPresetIndex, OnlyOnePreset) {
  EXPECT_EQ(adjacentPresetIndex(0, 1, 1), 0);
  EXPECT_EQ(adjacentPresetIndex(0, 1, -1), 0);
}

TEST(AdjacentPresetIndex, EmptyList) {
  EXPECT_EQ(adjacentPresetIndex(0, 0, 1), -1);
  EXPECT_EQ(adjacentPresetIndex(0, 0, -1), -1);
}

TEST(AdjacentPresetIndex, MiddleOfList) {
  EXPECT_EQ(adjacentPresetIndex(5, 150, 1), 6);
}

// ═══════════════════════════════════════════════════════════════════════════════
// AdjacentPresetIndex: previous
// ═══════════════════════════════════════════════════════════════════════════════

TEST(AdjacentPresetIndex, CanGoBack) {
  EXPECT_EQ(adjacentPresetIndex(5, 10, -1), 4);
}

TEST(AdjacentPresetIndex, AtFirstPreset) {
  EXPECT_EQ(adjacentPresetIndex(0, 10, -1), 9);
}

TEST(AdjacentPresetIndex, SecondPreset) {
  EXPECT_EQ(adjacentPresetIndex(1, 10, -1), 0);
}

TEST(AdjacentPresetIndex, RepeatedWraps) {
  for (int count : {2, 5, 150}) {
    for (int direction : {-1, 1}) {
      int index = 0;
      for (int step = 0; step < count * 3; ++step) {
        const int target = adjacentPresetIndex(index, count, direction);
        EXPECT_EQ(computePrefetchCandidate(index, count, direction, -1), target);
        index = target;
      }
      EXPECT_EQ(index, 0);
    }
  }
}

// ═══════════════════════════════════════════════════════════════════════════════
// Constants validation
// ═══════════════════════════════════════════════════════════════════════════════

TEST(Constants, MidiRange) {
  EXPECT_EQ(midiValueMin, 0);
  EXPECT_EQ(midiValueMax, 127);
}

TEST(Constants, LcdWidth) {
  EXPECT_EQ(lcdColumnCount, 20);
}

TEST(Constants, SwitchCount) {
  EXPECT_EQ(switchCount, 3);
}

TEST(Constants, PresetLimits) {
  EXPECT_EQ(maxPresetListSize, 150);
  EXPECT_EQ(maxPresetNameLength, 25);
}

TEST(Constants, TimingValues) {
  EXPECT_EQ(initialLoadDelayMs, 1000UL);
  EXPECT_EQ(switchDisplayPeriodMs, 1500UL);
  EXPECT_EQ(eepromCommitDelayMs, 200UL);
}

TEST(Constants, EepromAddresses) {
  EXPECT_EQ(presetEepromAddress, 0);
}

// ═══════════════════════════════════════════════════════════════════════════════
// Integration: Toggle state management
// ═══════════════════════════════════════════════════════════════════════════════

TEST(ToggleState, ArrayInitializedToFalse) {
  bool toggles[switchCount] = {};
  for (int i = 0; i < switchCount; i++) {
    EXPECT_FALSE(toggles[i]);
  }
}

TEST(ToggleState, IndependentPerSwitch) {
  bool toggles[switchCount] = {};
  toggles[0] = true;
  EXPECT_TRUE(toggles[0]);
  EXPECT_FALSE(toggles[1]);
  EXPECT_FALSE(toggles[2]);
}

TEST(ToggleState, ToggleOnOff) {
  bool toggles[switchCount] = {};
  // Toggle on
  toggles[1] = !toggles[1];
  EXPECT_TRUE(toggles[1]);
  // Toggle off
  toggles[1] = !toggles[1];
  EXPECT_FALSE(toggles[1]);
}

TEST(ToggleState, ResetAll) {
  bool toggles[switchCount] = {true, true, true};
  memset(toggles, 0, sizeof(toggles));
  for (int i = 0; i < switchCount; i++) {
    EXPECT_FALSE(toggles[i]);
  }
}

// ═══════════════════════════════════════════════════════════════════════════════
// ValidateStoredPreset (EEPROM validation — new on branch)
// ═══════════════════════════════════════════════════════════════════════════════

TEST(ValidateStoredPreset, ValidIndex) {
  EXPECT_EQ(validateStoredPreset(5, 150), 5);
}

TEST(ValidateStoredPreset, ZeroIndex) {
  EXPECT_EQ(validateStoredPreset(0, 150), 0);
}

TEST(ValidateStoredPreset, AtMax) {
  // Index 149 is the last valid with maxPresets=150
  EXPECT_EQ(validateStoredPreset(149, 150), 149);
}

TEST(ValidateStoredPreset, NegativeReturnsZero) {
  EXPECT_EQ(validateStoredPreset(-1, 150), 0);
}

TEST(ValidateStoredPreset, LargeNegativeReturnsZero) {
  EXPECT_EQ(validateStoredPreset(-9999, 150), 0);
}

TEST(ValidateStoredPreset, EqualToMaxReturnsZero) {
  EXPECT_EQ(validateStoredPreset(150, 150), 0);
}

TEST(ValidateStoredPreset, AboveMaxReturnsZero) {
  EXPECT_EQ(validateStoredPreset(200, 150), 0);
}

TEST(ValidateStoredPreset, CorruptedLargeValueReturnsZero) {
  // Simulates uninitialized EEPROM (0xFFFF... = large negative or positive)
  EXPECT_EQ(validateStoredPreset(0x7FFFFFFF, 150), 0);
}

// ═══════════════════════════════════════════════════════════════════════════════
// ToggleCcValue (refactored toggle logic — new on branch)
// ═══════════════════════════════════════════════════════════════════════════════

TEST(ToggleCcValue, TurningOnSends127) {
  // wasToggled=false means switch is currently off, so we're turning ON
  EXPECT_EQ(toggleCcValue(false), 127);
}

TEST(ToggleCcValue, TurningOffSends0) {
  // wasToggled=true means switch is currently on, so we're turning OFF
  EXPECT_EQ(toggleCcValue(true), 0);
}

TEST(ToggleCcValue, ConsecutiveToggles) {
  bool state = false;
  // First press: off→on
  int val1 = toggleCcValue(state);
  EXPECT_EQ(val1, 127);
  state = !state;  // now on

  // Second press: on→off
  int val2 = toggleCcValue(state);
  EXPECT_EQ(val2, 0);
  state = !state;  // now off

  // Third press: off→on again
  int val3 = toggleCcValue(state);
  EXPECT_EQ(val3, 127);
}

// ═══════════════════════════════════════════════════════════════════════════════
// ComputePrefetchCandidate (directional prefetch — new on branch)
// ═══════════════════════════════════════════════════════════════════════════════

TEST(ComputePrefetchCandidate, ForwardFromStart) {
  // current=0, count=10, direction=+1, nothing prefetched
  EXPECT_EQ(computePrefetchCandidate(0, 10, 1, -1), 1);
}

TEST(ComputePrefetchCandidate, ForwardFromMiddle) {
  EXPECT_EQ(computePrefetchCandidate(5, 10, 1, -1), 6);
}

TEST(ComputePrefetchCandidate, BackwardFromEnd) {
  EXPECT_EQ(computePrefetchCandidate(9, 10, -1, -1), 8);
}

TEST(ComputePrefetchCandidate, BackwardFromMiddle) {
  EXPECT_EQ(computePrefetchCandidate(5, 10, -1, -1), 4);
}

TEST(ComputePrefetchCandidate, ForwardAtEndWraps) {
  EXPECT_EQ(computePrefetchCandidate(9, 10, 1, -1), 0);
}

TEST(ComputePrefetchCandidate, BackwardAtStartWraps) {
  EXPECT_EQ(computePrefetchCandidate(0, 10, -1, -1), 9);
}

TEST(ComputePrefetchCandidate, SinglePresetReturnsNegative) {
  EXPECT_EQ(computePrefetchCandidate(0, 1, 1, -1), -1);
}

TEST(ComputePrefetchCandidate, EmptyListReturnsNegative) {
  EXPECT_EQ(computePrefetchCandidate(0, 0, 1, -1), -1);
}

TEST(ComputePrefetchCandidate, AlreadyPrefetchedReturnsNegative) {
  // Candidate would be 6, but it's already prefetched
  EXPECT_EQ(computePrefetchCandidate(5, 10, 1, 6), -1);
}

TEST(ComputePrefetchCandidate, DifferentPrefetchStillReturnsCandidate) {
  // Candidate is 6, but index 3 is prefetched (different) → valid
  EXPECT_EQ(computePrefetchCandidate(5, 10, 1, 3), 6);
}

TEST(ComputePrefetchCandidate, TwoPresetsForward) {
  // current=0, count=2, direction=+1 → candidate=1
  EXPECT_EQ(computePrefetchCandidate(0, 2, 1, -1), 1);
}

TEST(ComputePrefetchCandidate, TwoPresetsBackward) {
  // current=1, count=2, direction=-1 → candidate=0
  EXPECT_EQ(computePrefetchCandidate(1, 2, -1, -1), 0);
}

// ═══════════════════════════════════════════════════════════════════════════════
// HasJsonExtension (file filtering — new on branch)
// ═══════════════════════════════════════════════════════════════════════════════

TEST(HasJsonExtension, ValidJsonFile) {
  EXPECT_TRUE(hasJsonExtension("1.json"));
}

TEST(HasJsonExtension, MultiDigitJson) {
  EXPECT_TRUE(hasJsonExtension("100.json"));
}

TEST(HasJsonExtension, TextFile) {
  EXPECT_FALSE(hasJsonExtension("readme.txt"));
}

TEST(HasJsonExtension, NoExtension) {
  EXPECT_FALSE(hasJsonExtension("noext"));
}

TEST(HasJsonExtension, DotOnly) {
  EXPECT_TRUE(hasJsonExtension(".json"));  // ".json" is length 5, ends with ".json" → true
}

TEST(HasJsonExtension, EmptyString) {
  EXPECT_FALSE(hasJsonExtension(""));
}

TEST(HasJsonExtension, NullPointer) {
  EXPECT_FALSE(hasJsonExtension(nullptr));
}

TEST(HasJsonExtension, SimilarExtensionNotJson) {
  EXPECT_FALSE(hasJsonExtension("file.jsonl"));
}

TEST(HasJsonExtension, MatchesPreservedCapitalization) {
  EXPECT_TRUE(hasJsonExtension("1.JSON"));
  EXPECT_TRUE(hasJsonExtension("2.Json"));
  EXPECT_TRUE(hasJsonExtension("3.jSoN"));
}

TEST(HasJsonExtension, HiddenJsonFile) {
  EXPECT_TRUE(hasJsonExtension(".hidden.json"));
}

TEST(HasJsonExtension, ShortFilename) {
  EXPECT_FALSE(hasJsonExtension("a.js"));
}

// ═══════════════════════════════════════════════════════════════════════════════
// PcJsonToMidi (PC offset conversion — new on branch)
// ═══════════════════════════════════════════════════════════════════════════════

TEST(PcJsonToMidi, OneBecomes0) {
  // JSON PC=1 → MIDI PC=0
  EXPECT_EQ(pcJsonToMidi(1), 0);
}

TEST(PcJsonToMidi, TwoBecomes1) {
  EXPECT_EQ(pcJsonToMidi(2), 1);
}

TEST(PcJsonToMidi, MaxValidPC128Becomes127) {
  EXPECT_EQ(pcJsonToMidi(128), 127);
}

TEST(PcJsonToMidi, ZeroClampedToZero) {
  // JSON PC=0 → 0-1=-1 → clamped to 0
  EXPECT_EQ(pcJsonToMidi(0), 0);
}

TEST(PcJsonToMidi, NegativeClampedToZero) {
  EXPECT_EQ(pcJsonToMidi(-5), 0);
}

TEST(PcJsonToMidi, LargeValueClamped) {
  // JSON PC=200 → 199 → clamped to 127
  EXPECT_EQ(pcJsonToMidi(200), 127);
}

TEST(PcJsonToMidi, Pc64Becomes63) {
  EXPECT_EQ(pcJsonToMidi(64), 63);
}

// ═══════════════════════════════════════════════════════════════════════════════
// FormatSwitchActionMessage (UI message formatting — new on branch)
// ═══════════════════════════════════════════════════════════════════════════════

TEST(FormatSwitchActionMessage, TextWithSuffix) {
  char buf[50];
  EXPECT_TRUE(formatSwitchActionMessage("Dist", " On!", buf, sizeof(buf)));
  EXPECT_STREQ(buf, "Dist On!");
}

TEST(FormatSwitchActionMessage, TextWithOffSuffix) {
  char buf[50];
  EXPECT_TRUE(formatSwitchActionMessage("Reverb", " Off!", buf, sizeof(buf)));
  EXPECT_STREQ(buf, "Reverb Off!");
}

TEST(FormatSwitchActionMessage, TextWithEmptySuffix) {
  char buf[50];
  EXPECT_TRUE(formatSwitchActionMessage("Delay", "", buf, sizeof(buf)));
  EXPECT_STREQ(buf, "Delay");
}

TEST(FormatSwitchActionMessage, TextWithNullSuffix) {
  char buf[50];
  EXPECT_TRUE(formatSwitchActionMessage("Boost", nullptr, buf, sizeof(buf)));
  EXPECT_STREQ(buf, "Boost");
}

TEST(FormatSwitchActionMessage, NullTextWithSuffix) {
  char buf[50];
  EXPECT_TRUE(formatSwitchActionMessage(nullptr, " On!", buf, sizeof(buf)));
  EXPECT_STREQ(buf, " On!");
}

TEST(FormatSwitchActionMessage, NullTextNullSuffix) {
  char buf[50];
  EXPECT_FALSE(formatSwitchActionMessage(nullptr, nullptr, buf, sizeof(buf)));
}

TEST(FormatSwitchActionMessage, NullTextEmptySuffix) {
  char buf[50];
  EXPECT_FALSE(formatSwitchActionMessage(nullptr, "", buf, sizeof(buf)));
}

TEST(FormatSwitchActionMessage, EmptyTextEmptySuffix) {
  char buf[50];
  EXPECT_FALSE(formatSwitchActionMessage("", "", buf, sizeof(buf)));
}

TEST(FormatSwitchActionMessage, EmptyTextWithSuffix) {
  char buf[50];
  EXPECT_TRUE(formatSwitchActionMessage("", " On!", buf, sizeof(buf)));
  EXPECT_STREQ(buf, " On!");
}

TEST(FormatSwitchActionMessage, TruncationHandled) {
  char buf[10];
  EXPECT_TRUE(formatSwitchActionMessage("LongSwitchName", " On!", buf, sizeof(buf)));
  EXPECT_EQ(strlen(buf), 9u);  // truncated to bufSize-1
}

TEST(FormatSwitchActionMessage, ZeroBufferReturnsFalse) {
  char buf[1] = {0};
  EXPECT_FALSE(formatSwitchActionMessage("X", " On!", buf, 0));
}

// ═══════════════════════════════════════════════════════════════════════════════
// ClampPresetIndex (preset bounds — new on branch)
// ═══════════════════════════════════════════════════════════════════════════════

TEST(ClampPresetIndex, ValidIndex) {
  EXPECT_EQ(clampPresetIndex(5, 10), 5);
}

TEST(ClampPresetIndex, ZeroIndex) {
  EXPECT_EQ(clampPresetIndex(0, 10), 0);
}

TEST(ClampPresetIndex, LastValid) {
  EXPECT_EQ(clampPresetIndex(9, 10), 9);
}

TEST(ClampPresetIndex, EqualToCountResetsToZero) {
  EXPECT_EQ(clampPresetIndex(10, 10), 0);
}

TEST(ClampPresetIndex, AboveCountResetsToZero) {
  EXPECT_EQ(clampPresetIndex(100, 10), 0);
}

TEST(ClampPresetIndex, NegativeResetsToZero) {
  EXPECT_EQ(clampPresetIndex(-1, 10), 0);
}

TEST(ClampPresetIndex, ZeroPresetCountAlwaysReturnsZero) {
  EXPECT_EQ(clampPresetIndex(0, 0), 0);
  EXPECT_EQ(clampPresetIndex(5, 0), 0);
}

// ═══════════════════════════════════════════════════════════════════════════════
// Integration: Full switch toggle cycle with CC values
// ═══════════════════════════════════════════════════════════════════════════════

TEST(SwitchToggleCycle, FullOnOffCycleForThreeSwitches) {
  // Simulates the refactored executeSwitchLogic toggle behavior
  bool switchToggled[switchCount] = {};

  for (int sw = 0; sw < switchCount; sw++) {
    // Press 1: turn on
    bool wasToggled = switchToggled[sw];
    int ccVal = toggleCcValue(wasToggled);
    EXPECT_EQ(ccVal, 127);
    switchToggled[sw] = !wasToggled;
    EXPECT_TRUE(switchToggled[sw]);

    // Press 2: turn off
    wasToggled = switchToggled[sw];
    ccVal = toggleCcValue(wasToggled);
    EXPECT_EQ(ccVal, 0);
    switchToggled[sw] = !wasToggled;
    EXPECT_FALSE(switchToggled[sw]);
  }
}

TEST(SwitchToggleCycle, ResetAllAfterPresetChange) {
  bool switchToggled[switchCount] = {true, true, true};
  // Simulates memset(switchToggled, 0, ...) done in changePreset()
  memset(switchToggled, 0, sizeof(switchToggled));
  for (int i = 0; i < switchCount; i++) {
    EXPECT_FALSE(switchToggled[i]);
    EXPECT_EQ(toggleCcValue(switchToggled[i]), 127);  // next press would be ON
  }
}

// ═══════════════════════════════════════════════════════════════════════════════
// Integration: Navigation + prefetch scenario
// ═══════════════════════════════════════════════════════════════════════════════

TEST(NavigationPrefetch, ForwardThroughList) {
  const int presetCount = 5;
  int currentPreset = 0;
  int direction = 1;
  int prefetchedIndex = -1;

  // Navigate forward through all presets
  for (int i = 0; i < presetCount - 1; i++) {
    currentPreset = adjacentPresetIndex(currentPreset, presetCount, direction);
    int candidate = computePrefetchCandidate(currentPreset, presetCount, direction, prefetchedIndex);
    if (candidate >= 0) {
      prefetchedIndex = candidate;
    }
  }
  // At the end
  EXPECT_EQ(currentPreset, 4);
  EXPECT_EQ(adjacentPresetIndex(currentPreset, presetCount, direction), 0);
}

TEST(NavigationPrefetch, BackwardThroughList) {
  const int presetCount = 5;
  int currentPreset = 4;
  int direction = -1;
  int prefetchedIndex = -1;

  for (int i = 0; i < presetCount - 1; i++) {
    currentPreset = adjacentPresetIndex(currentPreset, presetCount, direction);
    int candidate = computePrefetchCandidate(currentPreset, presetCount, direction, prefetchedIndex);
    if (candidate >= 0) {
      prefetchedIndex = candidate;
    }
  }
  EXPECT_EQ(currentPreset, 0);
  EXPECT_EQ(adjacentPresetIndex(currentPreset, presetCount, direction), 4);
}

TEST(NavigationPrefetch, DirectionReversal) {
  // Going forward, then back — prefetch should adapt
  int currentPreset = 5;
  int presetCount = 10;
  int prefetchedIndex = -1;

  // Forward
  int candidate = computePrefetchCandidate(currentPreset, presetCount, 1, prefetchedIndex);
  EXPECT_EQ(candidate, 6);
  prefetchedIndex = candidate;

  // Reverse direction
  candidate = computePrefetchCandidate(currentPreset, presetCount, -1, prefetchedIndex);
  EXPECT_EQ(candidate, 4);
}

struct RecordingLcd {
  std::vector<std::string> operations;
  void setCursor(int column, int row) {
    operations.push_back("cursor " + std::to_string(column) + "," + std::to_string(row));
  }
  void write(uint8_t value) { operations.push_back(std::string(1, static_cast<char>(value))); }
};

TEST(BufferedDisplay, DrawingSendsNothingUntilServiced) {
  BufferedDisplay display;
  RecordingLcd hardware;
  display.flush(hardware);
  hardware.operations.clear();

  display.setCursor(0, 1);
  display.print("Hi");
  EXPECT_TRUE(hardware.operations.empty());

  EXPECT_TRUE(display.service(hardware));
  EXPECT_TRUE(display.service(hardware));
  EXPECT_TRUE(display.service(hardware));
  EXPECT_FALSE(display.service(hardware));
  EXPECT_EQ(hardware.operations, (std::vector<std::string>{"cursor 0,1", "H", "i"}));
}

TEST(BufferedDisplay, RedrawingUnchangedTextSendsNothing) {
  BufferedDisplay display;
  RecordingLcd hardware;
  display.print("Preset");
  display.flush(hardware);
  hardware.operations.clear();

  display.clear();
  display.print("Preset");
  EXPECT_FALSE(display.service(hardware));
  EXPECT_TRUE(hardware.operations.empty());
}

TEST(BufferedDisplay, OnlyChangedCellsAreRewritten) {
  BufferedDisplay display;
  RecordingLcd hardware;
  display.print("Play");
  display.flush(hardware);
  hardware.operations.clear();

  display.setCursor(0, 0);
  display.print("Stop");
  display.setCursor(19, 3);
  display.print('*');
  display.flush(hardware);
  EXPECT_EQ(hardware.operations,
            (std::vector<std::string>{"cursor 0,0", "S", "t", "o", "p", "cursor 19,3", "*"}));
}

TEST(BufferedDisplay, InvalidateRewritesEveryCell) {
  BufferedDisplay display;
  RecordingLcd hardware;
  display.flush(hardware);
  display.invalidate();
  hardware.operations.clear();

  display.flush(hardware);
  int writes = 0;
  for (const std::string &operation : hardware.operations) {
    if (operation.size() == 1) ++writes;
  }
  EXPECT_EQ(writes, BufferedDisplay::columns * BufferedDisplay::rows);
}

TEST(BufferedDisplay, OverflowFollowsHd44780RowOrder) {
  BufferedDisplay display;
  display.setCursor(19, 1);
  display.print("AB");
  display.setCursor(19, 3);
  display.print("CD");
  EXPECT_EQ(display.cell(19, 1), 'A');
  EXPECT_EQ(display.cell(0, 3), 'B');
  EXPECT_EQ(display.cell(19, 3), 'C');
  EXPECT_EQ(display.cell(0, 0), ' ');
}

TEST(BufferedDisplay, HardwareCursorIsResetAfterLineEnd) {
  BufferedDisplay display;
  RecordingLcd hardware;
  display.flush(hardware);
  hardware.operations.clear();

  display.setCursor(19, 0);
  display.print('X');
  display.setCursor(0, 1);
  display.print('Y');
  display.flush(hardware);
  EXPECT_EQ(hardware.operations, (std::vector<std::string>{"cursor 19,0", "X", "cursor 0,1", "Y"}));
}

TEST(BufferedDisplay, MidiFileActivityDrawsIntoBuffer) {
  BufferedDisplay display;
  MidiFileActivity activity;
  bool displayed = false;
  activity.recordSent(1000);
  drawMidiFileActivity(display, activity, true, displayed, 1000);
  EXPECT_EQ(display.cell(lcdColumnCount - 1, 0), '*');
}

TEST(MidiClockSchedule, PulseIsSentOnlyWhenDue) {
  uint32_t nextPulse = 1000;
  EXPECT_FALSE(advanceMidiClockSchedule(999, nextPulse, 100));
  EXPECT_TRUE(advanceMidiClockSchedule(1000, nextPulse, 100));
  EXPECT_EQ(nextPulse, 1100u);
}

TEST(MidiClockSchedule, MissedPulsesAreCaughtUpOnePerCall) {
  uint32_t nextPulse = 1000;
  int pulses = 0;
  while (advanceMidiClockSchedule(1350, nextPulse, 100)) ++pulses;
  EXPECT_EQ(pulses, 4);
  EXPECT_EQ(nextPulse, 1400u);
}

TEST(MidiClockSchedule, StallOfAFullBeatResynchronises) {
  uint32_t nextPulse = 1000;
  EXPECT_TRUE(advanceMidiClockSchedule(1000 + 100 * 24, nextPulse, 100));
  EXPECT_EQ(nextPulse, 1000u + 100 * 24 + 100);
  EXPECT_FALSE(advanceMidiClockSchedule(1000 + 100 * 24, nextPulse, 100));
}

TEST(MidiClockSchedule, StoppedClockNeverPulses) {
  uint32_t nextPulse = 0;
  EXPECT_FALSE(advanceMidiClockSchedule(5000, nextPulse, 0));
}

TEST(MidiClockSchedule, HandlesMicrosOverflow) {
  uint32_t nextPulse = 0xFFFFFFF0u;
  EXPECT_TRUE(advanceMidiClockSchedule(0x10u, nextPulse, 0x40u));
  EXPECT_EQ(nextPulse, 0x30u);
  EXPECT_FALSE(advanceMidiClockSchedule(0x10u, nextPulse, 0x40u));
}