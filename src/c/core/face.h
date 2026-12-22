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
  bool connected;         // the phone: a filled pin, else an open ring
  bool quiet;             // Quiet Time is on (the icon shows if the settings allow it)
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

// What the complication slots show (C1, C2): text per slot, measured by the app in the
// complication font, and where hand avoidance has put it.
#define LF_COMP_TEXT 16
typedef struct {
  char text[LF_SLOT_COUNT][LF_COMP_TEXT];   // UTF-8; empty: the slot is off
  LfPoint size[LF_SLOT_COUNT];              // the text's box, w x h
  int16_t offset[LF_SLOT_COUNT];            // from home, along the slot's axis; kept between minutes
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
