#pragma once
// Arabic for the device's own text (no Mac bridge needed): joins letters, orders right-to-left text for
// drawing, and wraps it into lines for voice::unicodeText(). Portable, tested by test/run.sh.
// shortcut: a simplified bidi pass (runs, digits, mirrored brackets), upgrade to full UAX #9 for nested directions.
namespace voice {
constexpr int LINE_BYTES = 200;
// Wraps UTF-8 text to maxW pixels. Lines come out in visual (left-to-right drawing) order.
// Returns the number of lines; rtl reports the paragraph direction, so callers can right-align.
int visualLines(const char *text, int maxW, int size, char (*lines)[LINE_BYTES], int maxLines, bool &rtl);
}
