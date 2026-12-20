#pragma once
// Pure hand geometry: no Pebble UI calls, so it can be unit-tested on the host.
// A hand is one to three parts, each a polygon in screen pixels that is either filled or stroked
// along its outline (leaving its inside transparent), in the hand's own color or a lume color.
// Directions are (sin, cos) of the clock angle scaled by LF_TRIG_RATIO, as in dial_layout.h.
#include <stdbool.h>
#include <stdint.h>
#include "dial_layout.h"

typedef enum {
  LF_HANDS_STANDARD,   // hour and minute the same width, round ends
  LF_HANDS_OUTLINE,    // stems; hollow (transparent) outlined hour hand, solid minute hand
  LF_HANDS_SWORD,      // tapered blades with sharp points
  LF_HANDS_SYRINGE,    // thin shafts with a long pointed barrel and a needle tip
  LF_HANDS_ARROW,      // thin shafts ending in a broad triangular arrowhead
  LF_HANDS_BATON,      // square-ended bars with a lume stripe down the middle
  LF_HANDS_ALPHA,      // leaf-shaped: narrow at the pivot, widest mid-way, pointed tip
  LF_HANDS_STYLE_COUNT
} LfHandStyle;

typedef enum { LF_HAND_HOUR, LF_HAND_MINUTE } LfHandKind;

typedef enum {
  LF_ROLE_HAND,   // the hand's own color
  LF_ROLE_LUME,   // a pale lume color
} LfPartRole;

#define LF_HAND_MAX_POINTS 16
#define LF_HAND_MAX_PARTS 3

typedef struct {
  LfPoint points[LF_HAND_MAX_POINTS];
  uint8_t count;
  uint8_t stroke;   // 0: filled; otherwise drawn as an outline this many pixels wide
  uint8_t role;     // LfPartRole
} LfHandPart;

typedef struct {
  LfHandPart parts[LF_HAND_MAX_PARTS];
  uint8_t count;
} LfHand;

typedef struct {
  int16_t x, y, w, h;
} LfRect;

// Hour hands are this many thousandths of the minute hand's reach in the same direction.
#define LF_HOUR_REACH_PERMILLE 620

// Builds a hand of `style` and `kind` pointing along (sin_v, cos_v) from `pivot`, whose tip is
// `length` pixels from the pivot.
void lf_hand_build(LfHandStyle style, LfHandKind kind, LfPoint pivot, int32_t sin_v, int32_t cos_v,
                   int16_t length, LfHand *out);

// Round display: the longest minute hand that stays `gap` pixels clear of every box (the
// numerals), the same in every direction. Without boxes, `radius - gap`.
int16_t lf_round_hand_reach(LfPoint center, const LfRect *boxes, int count, int16_t radius, int16_t gap);

// Rectangular display: the half-size of the largest rectangle centred on `center` that stays
// `gap` pixels clear of the boxes along the edges (top and bottom rows limit its height, the
// side columns its width). Without boxes, the screen half-size less `gap`.
void lf_rect_hand_clearance(LfPoint center, const LfRect *boxes, int count, int16_t screen_hw,
                            int16_t screen_hh, int16_t gap, int16_t *out_hw, int16_t *out_hh);

// Distance from the centre to the edge of a centred rectangle along a direction: a hand's
// reach on a rectangular display, longer towards the corners than towards the sides.
int16_t lf_ray_rect_length(int16_t half_w, int16_t half_h, int32_t sin_v, int32_t cos_v);
