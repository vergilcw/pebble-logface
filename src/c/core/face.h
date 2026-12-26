#pragma once
// The whole face as a display list: no Pebble UI calls, so it can be unit-tested on the host and
// compiled to WebAssembly for the settings page's live preview (ADR 0006). The watch (main.c)
// and the preview each run the list with their own drawing primitives, so they show the same
// face: the dial, numerals, Quiet Time icon, hands and center pin, in drawing order, with every
// color already resolved from the settings and the active theme.
#include <stdbool.h>
#include <stdint.h>
#include "complications.h"
#include "dial_layout.h"
#include "hands.h"
#include "icons.h"
#include "numeral_layout.h"
#include "settings.h"
#include "theme.h"

// Sine and cosine of a clock angle (0..LF_ANGLE_MAX), scaled by LF_TRIG_RATIO: the SDK's
// sin_lookup and cos_lookup on the watch.
typedef int32_t (*LfTrigFn)(int32_t angle);

typedef struct {
  int16_t w, h;
  bool round;
  LfTrigFn sin_fn, cos_fn;
} LfScreen;

// What a redraw depends on besides the settings.
typedef struct {
  uint8_t hour, minute, second;
  bool connected;         // the phone: the center pin filled or open (settings.open_pin)
} LfFaceState;

// The numerals' layout and the hands' room, worked out when the settings, font or screen change.
typedef struct {
  LfNumeralInk ink[12];
  LfPoint origin[12];          // top-left of each numeral's visible ink
  char text[12][3];
  int16_t round_reach;         // round: the minute hand's reach in every direction
  int16_t clear_hw, clear_hh;  // rect: the clear rectangle whose edge gives each direction's reach
} LfFaceLayout;

void lf_face_layout(const LfScreen *screen, const LfSettings *settings, const LfGlyphInk digits[10],
                    LfFaceLayout *out);

// What the complication slots show (C1, C2, C8): per slot a text (with an optional icon before
// it, such as the heart before a heart rate) and a row of small icons below it, or in
// its place when there is no text: the current weather under the top slot, the Quiet Time and
// low-battery icons in the left one. A slot with nothing to show stays empty.
#define LF_COMP_TEXT 16
#define LF_BADGES 3
#define LF_COMP_MAX_CHARS 6                 // complications stay short (C12)
typedef struct {
  char text[LF_SLOT_COUNT][LF_COMP_TEXT];   // UTF-8; empty: no text
  char below[LF_SLOT_COUNT][LF_COMP_TEXT];  // a second line under the text: a stacked date's day
  LfPoint size[LF_SLOT_COUNT];              // the text's box, w x h, as the app measured it
  LfPoint below_size[LF_SLOT_COUNT];
  uint8_t icon[LF_SLOT_COUNT];              // LfIcon before the text
  uint8_t badge[LF_SLOT_COUNT][LF_BADGES];  // LfIcons in a row centred below the text
  bool rough_weather;                       // the weather icon's filling: dark, else light
  uint8_t missing_ticks;                    // low battery: ticks gone, from 4 minutes before 12
  int16_t offset[LF_SLOT_COUNT];            // from home, along the slot's axis; kept between minutes
  int16_t badge_offset[LF_SLOT_COUNT];      // a badge's own offset, while its text stays put
  bool medium[LF_SLOT_COUNT];               // the text size: Gothic 24 Bold, else 18
} LfComplications;

// Works out where each complication goes for the hands at `hour`:`minute`: once a minute, and
// when the texts or layout change, not on every redraw.
void lf_face_place_complications(const LfScreen *screen, const LfSettings *settings,
                                 const LfFaceLayout *layout, int hour, int minute,
                                 LfComplications *comps);

typedef enum {
  LF_OP_RECT,       // fill the rectangle points[0] (x, y) and points[1] (w, h)
  LF_OP_LINE,       // a line from points[0] to points[1], `width` px wide with round ends
  LF_OP_BLADE,      // part of a hand or the center pin, blades[value]: lf_blade_shade for every pixel
                    // of the rectangle points[0] (x, y), points[1] (w, h), with `width` as LfEdges
                    // and points[2].x as the window's color (0: see-through)
  LF_OP_HALO,       // its contrast line: the same with lf_blade_halo
  LF_OP_DIGIT,      // the digit `value` in the numeral font, its text box at points[0] (x, y) and
                    // points[1] (w, h)
  LF_OP_TEXT,       // complication `value`'s text (its second line for `value` - LF_SLOT_COUNT),
                    // centred in the box points[0] (x, y), points[1] (w, h)
  LF_OP_ICON,       // the LfIcon `value`, its top-left pixel at points[0]; points[1].x is
                    // the color of its filling, points[1].y of its always-light parts
} LfOpKind;

typedef struct {
  uint8_t kind;      // LfOpKind
  uint8_t color;     // palette argb
  uint8_t width;
  uint8_t count;     // points
  uint16_t first;    // index of the first point
  int16_t value;
} LfOp;

#define LF_FACE_MAX_OPS 200
#define LF_FACE_MAX_POINTS 420
#define LF_FACE_MAX_BLADES 12

typedef struct {
  LfOp ops[LF_FACE_MAX_OPS];
  LfPoint points[LF_FACE_MAX_POINTS];
  LfBlade blades[LF_FACE_MAX_BLADES];
  uint16_t op_count, point_count, blade_count;
} LfDisplayList;

// The face for `theme` and `state` as a display list, in drawing order. `comps` may be NULL.
void lf_face_draw(const LfScreen *screen, const LfSettings *settings, LfThemeId theme,
                  const LfGlyphInk digits[10], const LfFaceLayout *layout, const LfFaceState *state,
                  const LfComplications *comps, LfDisplayList *out);
