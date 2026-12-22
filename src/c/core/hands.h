#pragma once
// Pure hand geometry: no Pebble UI calls, so it can be unit-tested on the host.
// A hand is a shape (its outline), drawn with a fill (solid, hollow or lume) at a width (small,
// medium or large). It comes out as polygons in screen pixels, each with a fill paint and an
// optional edge stroke, plus the hand's outer outlines for an optional contrast halo. Paints are
// roles, not colors: the app maps them to the theme's hand, lume and outline colors.
// Directions are (sin, cos) of the clock angle scaled by LF_TRIG_RATIO, as in dial_layout.h.
#include <stdbool.h>
#include <stdint.h>
#include "dial_layout.h"

typedef enum {
  LF_SHAPE_STANDARD,   // a bar with round ends; hour and minute hands the same width
  LF_SHAPE_PADDLE,     // a thin stem, then a long round-ended paddle (in the spirit of Fourier)
  LF_SHAPE_SWORD,      // a tapered blade widening towards a sharp point
  LF_SHAPE_BATON,      // a square-ended bar
  LF_SHAPE_ALPHA,      // leaf-shaped: narrow at the pivot, widest mid-way, pointed tip
  LF_SHAPE_DAUPHINE,   // widest just past the pivot, tapering straight to a point
  LF_SHAPE_PENCIL,     // a straight bar ending in a pencil point
  LF_SHAPE_COUNT
} LfHandShape;

typedef enum {
  LF_FILL_SOLID,       // filled with the hand color, inside its outline
  LF_FILL_HOLLOW,      // a frame with a transparent window (see LF_WINDOW_START/END)
  LF_FILL_LUME,        // the window filled with the lume color
  LF_FILL_COUNT
} LfHandFill;

typedef enum { LF_WIDTH_SMALL, LF_WIDTH_MEDIUM, LF_WIDTH_LARGE, LF_WIDTH_COUNT } LfHandWidth;

typedef enum { LF_HAND_HOUR, LF_HAND_MINUTE } LfHandKind;

typedef enum {
  LF_SECOND_OFF,       // no second hand (the default: redraws once a minute)
  LF_SECOND_STRAIGHT,  // a narrow needle with a short counterweight
  LF_SECOND_DIAMOND,   // the needle ending in a diamond
  LF_SECOND_CIRCLE,    // the needle with a disc set back from its tip (a lollipop)
  LF_SECOND_COUNT
} LfSecondStyle;

typedef enum {
  LF_PAINT_NONE,
  LF_PAINT_HAND,       // the hand's own color
  LF_PAINT_LUME,       // the lume color
  LF_PAINT_OUTLINE,    // the outline color (the hand's own color unless set otherwise)
} LfPaint;

#define LF_HAND_MAX_POINTS 16
#define LF_HAND_MAX_PARTS 6
#define LF_HAND_MAX_HALOS 3

typedef struct {
  LfPoint points[LF_HAND_MAX_POINTS];
  uint8_t count;
  uint8_t fill;          // LfPaint for the inside
  uint8_t stroke;        // edge stroke width in pixels (same paint), 0 for none
} LfHandPart;

typedef struct {
  LfHandPart parts[LF_HAND_MAX_PARTS];   // drawn in order
  uint8_t count;
  LfHandPart halos[LF_HAND_MAX_HALOS];   // outer outlines, for a contrast halo drawn first
  uint8_t halo_count;
} LfHand;

typedef struct {
  int16_t x, y, w, h;
} LfRect;

// Hour hands are this many thousandths of the minute hand's reach in the same direction.
#define LF_HOUR_REACH_PERMILLE 620
// Every hour and minute hand starts this many pixels behind the pivot and ends at its reach.
#define LF_HAND_TAIL 4
// The second hand's counterweight behind the pivot, in pixels.
#define LF_SECOND_TAIL 14
// The set-back circle's diameter, in pixels.
#define LF_SECOND_DISC 14
// On a rectangular display the reach is also capped by an oval this many thousandths the size of
// the clear rectangle, so hands lengthen only moderately towards the corners.
#define LF_REACH_OVAL_PERMILLE 1120

// Hollow and lume hands' window: from this percent of the hand's length (from the pivot) to this
// percent. Its sides follow the hand's edges, inset by the frame thickness; round-tipped hands
// (Standard, Paddle) get a pill-shaped window, the others straight ends. The default leaves the
// outer quarter of the hand solid.
#define LF_WINDOW_START 10
#define LF_WINDOW_END 75

// Builds an hour or minute hand pointing along (sin_v, cos_v) from `pivot`, its tip `length`
// pixels away, with the window spanning window_start..window_end percent of its length.
void lf_hand_build_window(LfHandShape shape, LfHandKind kind, LfHandFill fill, LfHandWidth width,
                          uint8_t window_start, uint8_t window_end, LfPoint pivot, int32_t sin_v,
                          int32_t cos_v, int16_t length, LfHand *out);

// The same with the default window (LF_WINDOW_START to LF_WINDOW_END).
void lf_hand_build(LfHandShape shape, LfHandKind kind, LfHandFill fill, LfHandWidth width,
                   LfPoint pivot, int32_t sin_v, int32_t cos_v, int16_t length, LfHand *out);

// Builds the second hand (no parts for LF_SECOND_OFF), painted LF_PAINT_HAND.
void lf_second_build(LfSecondStyle style, LfPoint pivot, int32_t sin_v, int32_t cos_v, int16_t length,
                     LfHand *out);

// Round display: the longest minute hand that stays `gap` pixels clear of every box (the
// numerals), the same in every direction. Without boxes, `radius - gap`.
int16_t lf_round_hand_reach(LfPoint center, const LfRect *boxes, int count, int16_t radius, int16_t gap);

// Rectangular display: the half-size of the largest rectangle centred on `center` that stays
// `gap` pixels clear of the boxes along the edges (top and bottom rows limit its height, the
// side columns its width). Without boxes, the screen half-size less `gap`.
void lf_rect_hand_clearance(LfPoint center, const LfRect *boxes, int count, int16_t screen_hw,
                            int16_t screen_hh, int16_t gap, int16_t *out_hw, int16_t *out_hh);

// Distance from the centre to the edge of a centred rectangle along a direction.
int16_t lf_ray_rect_length(int16_t half_w, int16_t half_h, int32_t sin_v, int32_t cos_v);

// Distance from the centre to the edge of a centred oval (semi-axes half_w, half_h).
int16_t lf_ray_oval_length(int16_t half_w, int16_t half_h, int32_t sin_v, int32_t cos_v);

// A hand's reach on a rectangular display: to the clear rectangle's edge, capped by an oval
// LF_REACH_OVAL_PERMILLE its size, so it is longer towards the corners than towards the sides,
// but only moderately.
int16_t lf_rect_hand_reach(int16_t clear_hw, int16_t clear_hh, int32_t sin_v, int32_t cos_v);
