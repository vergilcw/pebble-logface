#pragma once
// Pure numeral layout: no Pebble UI calls, so it can be unit-tested on the host.
// Numerals are laid out by their visible ink, and the digits of 10, 11 and 12 are spaced by
// LogFace's own kerning pairs instead of each font's side bearings, so every candidate font
// gets the same tight, even spacing.
#include <stdbool.h>
#include <stdint.h>

// Ink of one digit glyph at one pixel size, as the Pebble font compiler renders it: the ink
// starts `left` px right of the pen position and `top` px below the top of the text box.
typedef struct {
  int8_t left;
  uint8_t width;
  uint8_t advance;
  int8_t top;
  uint8_t height;
} LfGlyphInk;

#define LF_NUMERAL_MAX_DIGITS 2

typedef struct {
  int16_t width;   // ink box of the whole numeral
  int16_t height;
  int16_t top;     // ink box top below the text box top
  uint8_t count;   // number of digits
  int16_t pen_x[LF_NUMERAL_MAX_DIGITS];  // pen position of each digit, from the ink box's left edge
} LfNumeralInk;

// Horizontal ink gap in pixels between two adjacent digits of a numeral, for a font whose typical
// digit is `digit_width` px wide. The "1" hugs the digit after it, while two 1s keep a wider gap.
int16_t lf_digit_gap(char prev, char next, int16_t digit_width);

// A font's typical digit width: the median ink width of 2-9 (unlike the 0 or the 1, these are
// never specially narrowed or widened).
int16_t lf_typical_digit_width(const LfGlyphInk digits[10]);

// Lays out `text` (one or two digits). Returns false for any other text.
bool lf_numeral_ink(const char *text, const LfGlyphInk digits[10], LfNumeralInk *out);
