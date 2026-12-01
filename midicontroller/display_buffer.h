#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>

// Frame buffer for the 20x4 HD44780 LCD. Drawing calls only update RAM; service()
// sends at most one character or cursor move to the hardware per call, so slow I2C
// transfers never block MIDI file playback or MIDI Clock for more than one write.
class BufferedDisplay {
public:
  static constexpr int columns = 20;
  static constexpr int rows = 4;

  BufferedDisplay() {
    clear();
    invalidate();
  }

  void clear() {
    memset(target_, ' ', sizeof(target_));
    setCursor(0, 0);
  }

  // Forget what the hardware shows so every cell is rewritten on the next service.
  void invalidate() {
    for (int row = 0; row < rows; ++row) {
      for (int column = 0; column < columns; ++column) {
        shown_[row][column] = unknownCell;
      }
    }
    hardwareColumn_ = -1;
    hardwareRow_ = -1;
  }

  void setCursor(int column, int row) {
    cursorColumn_ = column;
    cursorRow_ = row;
  }

  size_t write(uint8_t value) {
    if (!validCell(cursorColumn_, cursorRow_)) return 0;
    target_[cursorRow_][cursorColumn_] = value;
    advance(cursorColumn_, cursorRow_);
    return 1;
  }

  size_t print(char value) { return write(static_cast<uint8_t>(value)); }

  size_t print(const char *text) {
    if (text == nullptr) return 0;
    size_t written = 0;
    while (*text != '\0') {
      written += write(static_cast<uint8_t>(*text++));
    }
    return written;
  }

  uint8_t cell(int column, int row) const { return target_[row][column]; }

  template <typename Hardware>
  bool service(Hardware &hardware) {
    // Continue under the hardware cursor first so runs of changed cells need no cursor moves.
    if (validCell(hardwareColumn_, hardwareRow_) && cellDirty(hardwareColumn_, hardwareRow_)) {
      const uint8_t value = target_[hardwareRow_][hardwareColumn_];
      hardware.write(value);
      shown_[hardwareRow_][hardwareColumn_] = value;
      advance(hardwareColumn_, hardwareRow_);
      return true;
    }

    int column = 0;
    int row = 0;
    if (!findDirtyCell(column, row)) return false;
    hardware.setCursor(column, row);
    hardwareColumn_ = column;
    hardwareRow_ = row;
    return true;
  }

  template <typename Hardware>
  void flush(Hardware &hardware) {
    while (service(hardware)) {}
  }

private:
  static constexpr int16_t unknownCell = -1;

  static bool validCell(int column, int row) {
    return row >= 0 && row < rows && column >= 0 && column < columns;
  }

  // HD44780 20x4 memory continues from row 0 into row 2 and from row 1 into row 3;
  // rows 2 and 3 run off into hidden memory, so further text is dropped.
  static void advance(int &column, int &row) {
    if (++column < columns) return;
    column = 0;
    if (row == 0) {
      row = 2;
    } else if (row == 1) {
      row = 3;
    } else {
      row = -1;
    }
  }

  bool cellDirty(int column, int row) const {
    return shown_[row][column] != target_[row][column];
  }

  bool findDirtyCell(int &column, int &row) const {
    for (int candidateRow = 0; candidateRow < rows; ++candidateRow) {
      for (int candidateColumn = 0; candidateColumn < columns; ++candidateColumn) {
        if (cellDirty(candidateColumn, candidateRow)) {
          column = candidateColumn;
          row = candidateRow;
          return true;
        }
      }
    }
    return false;
  }

  uint8_t target_[rows][columns];
  int16_t shown_[rows][columns];
  int cursorColumn_ = 0;
  int cursorRow_ = 0;
  int hardwareColumn_ = -1;
  int hardwareRow_ = -1;
};
