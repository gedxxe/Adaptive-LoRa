// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#pragma once
// Reads the picture of the display back from the I2C writes. Call read() after each step of the display.
#include <Wire.h>
#include <cstdint>
#include <cstring>

namespace adaptive_lora::test {
struct PanelReader {
    uint8_t columns[8][128]{};
    size_t seen = 0;
    unsigned titles = 0;  // Writes of the first title characters.

    // Returns true if the last step wrote to the bus.
    bool read() {
        if (Wire.writes == seen) return false;
        seen = Wire.writes;
        // Page, low and high column nibble with their control bytes, then the data block.
        if (Wire.length > 7 && Wire.bytes[0] == 0x80 && Wire.bytes[6] == 0x40) {
            const unsigned column = (Wire.bytes[3] & 15u) | (Wire.bytes[5] & 15u) << 4;
            titles += !(Wire.bytes[1] & 7u) && !column;
            std::memcpy(&columns[Wire.bytes[1] & 7u][column], Wire.bytes + 7, Wire.length - 7);
        }
        return true;
    }
    // Page number in the title "1/3 ...", or 0.
    unsigned page() const {
        for (unsigned i = 0; i < 3; ++i) if (!std::memcmp(columns[0], digits[i], 5)) return i + 1;
        return 0;
    }
    bool search(unsigned row) const {
        for (unsigned at = 0; at + 36 <= 128; at += 6) {
            bool same = true;
            for (unsigned i = 0; i < 6; ++i) same = same && !std::memcmp(&columns[row][at + 6 * i], letters[i], 5);
            if (same) return true;
        }
        return false;
    }
private:
    static constexpr uint8_t digits[3][5] = {
        {0x00, 0x42, 0x7F, 0x40, 0x00}, {0x62, 0x51, 0x49, 0x49, 0x46}, {0x22, 0x41, 0x49, 0x49, 0x36}};
    static constexpr uint8_t letters[6][5] = {  // SEARCH
        {0x26, 0x49, 0x49, 0x49, 0x32}, {0x7F, 0x49, 0x49, 0x49, 0x41}, {0x7E, 0x11, 0x11, 0x11, 0x7E},
        {0x7F, 0x09, 0x19, 0x29, 0x46}, {0x3E, 0x41, 0x41, 0x41, 0x22}, {0x7F, 0x08, 0x08, 0x08, 0x7F}};
};
}  // namespace adaptive_lora::test
