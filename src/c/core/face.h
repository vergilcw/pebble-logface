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

// Pebble Time 2's minute track (D13): off; or tiny ticks around the whole edge, minute ticks
// growing where that clears the numerals: to 5 px (as long as Pebble Round 2's ticks show), to
// 8 px, or as far as the space allows up to 12 px.
typedef enum { LF_TRACK_OFF, LF_TRACK_SHORT, LF_TRACK_LONG, LF_TRACK_GRADED } LfTrack;

typedef struct {
  int16_t w, h;
  bool round;
  LfTrigFn sin_fn, cos_fn;
  uint8_t track;          // LfTrack, on a rectangular screen
} LfScreen;

// What a redraw depends on besides the settings.
typedef struct {
  uint8_t hour, minute, second;
  bool connected;         // the phone: a filled pin, else an open ring
  bool antialias;         // the drawing context smooths strokes; then fills get a soft edge stroke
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
// it, such as the heart before a heart rate) and a row of up to two small icons below it, or in
// its place when there is no text: the current weather under the top slot, the Quiet Time and
// low-battery icons in the left one. A slot with nothing to show stays empty.
#define LF_COMP_TEXT 16
#define LF_BADGES 2
#define LF_COMP_MAX_CHARS 6                 // complications stay short (C12)
typedef struct {
  char text[LF_SLOT_COUNT][LF_COMP_TEXT];   // UTF-8; empty: no text
  LfPoint size[LF_SLOT_COUNT];              // the text's box, w x h, as the app measured it
  uint8_t icon[LF_SLOT_COUNT];              // LfIcon before the text
  uint8_t badge[LF_SLOT_COUNT][LF_BADGES];  // LfIcons in a row centred below the text
  uint8_t corner;                           // LfIcon in the top-right corner (Pebble Time 2)
  uint8_t low_ticks;                        // low battery: this many minute ticks before 12 lit
  bool low_dot;                             // low battery: a dot in the center pin
  int16_t offset[LF_SLOT_COUNT];            // from home, along the slot's axis; kept between minutes
  int16_t badge_offset[LF_SLOT_COUNT];      // a badge's own offset, while its text stays put
  int16_t ink_top, ink_height;              // the font's capitals and digits within its text box
} LfComplications;

// Works out where each complication goes for the hands at `hour`:`minute`: once a minute, and
// when the texts or layout change, not on every redraw.
void lf_face_place_complications(const LfScreen *screen, const LfSettings *settings,
                                 const LfFaceLayout *layout, int hour, int minute,
                                 LfComplications *comps);

typedef enum {
  LF_OP_RECT,       // fill the rectangle points[0] (x, y) and points[1] (w, h)
  LF_OP_LINE,       // a line from points[0] to points[1], `width` px wide with round ends
  LF_OP_POLYGON,    // fill the polygon points[0..count)
  LF_OP_OUTLINE,    // stroke the closed polygon points[0..count), `width` px wide
  LF_OP_CIRCLE,     // fill a disc at points[0] of radius `value`
  LF_OP_DIGIT,      // the digit `value` in the numeral font, its text box at points[0] (x, y) and
                    // points[1] (w, h)
  LF_OP_TEXT,       // complication `value`'s text, centred in the box points[0] (x, y), points[1] (w, h)
  LF_OP_ICON,       // the LfIcon `value`, its top-left pixel at points[0]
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
#define LF_FACE_MAX_POINTS 1000

typedef struct {
  LfOp ops[LF_FACE_MAX_OPS];
  LfPoint points[LF_FACE_MAX_POINTS];
  uint16_t op_count, point_count;
} LfDisplayList;

// The face for `theme` and `state` as a display list, in drawing order. `comps` may be NULL.
void lf_face_draw(const LfScreen *screen, const LfSettings *settings, LfThemeId theme,
                  const LfGlyphInk digits[10], const LfFaceLayout *layout, const LfFaceState *state,
                  const LfComplications *comps, LfDisplayList *out);
