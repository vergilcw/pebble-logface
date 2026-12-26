#pragma once
// Pure hand geometry and drawing: no Pebble UI calls, so it can be unit-tested on the host.
// A hand is a shape (its outline), drawn with a fill (solid, hollow or lume) at a width (small,
// medium or large). It is made of blades, each drawn pixel by pixel from its exact outline
// (ADR 0008): a pixel's distance to the outline says how much of it the blade covers. A blade
// knows only the distance from its axis, not the side, so both sides and the window inside are
// always alike, at every angle and size.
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

typedef struct {
  int16_t x, y, w, h;
} LfRect;

// How soft the edges are: how wide a band along an edge is blended with what is behind it.
typedef enum {
  LF_EDGES_SHARP,      // none: every pixel is in or out
  LF_EDGES_LIGHT,      // half a pixel
  LF_EDGES_SMOOTH,     // a pixel
  LF_EDGES_COUNT
} LfEdges;

typedef enum {
  LF_PAINT_HAND,       // the hand's own color
  LF_PAINT_STEM,       // the stem's color (against the dial)
} LfPaint;

// Lengths in a blade are in sub-pixels, LF_SUB to a pixel: along the axis from the pivot (u), and
// away from it (v, never negative).
#define LF_SUB 16
typedef struct {
  int16_t u, v;        // a point on the edge
  int16_t nu, nv;      // its inward direction, scaled by 4096
} LfBladeEdge;

#define LF_BLADE_MAX_EDGES 3
typedef struct {
  LfPoint pivot;
  int32_t sin_v, cos_v;
  int16_t tail, tip;          // its ends along the axis
  int16_t radius;             // a bar with round ends of this half-width; 0: the edges below
  uint8_t edge_count;
  LfBladeEdge edges[LF_BLADE_MAX_EDGES];
  int16_t needle;             // a sharp tip: from here on at least a pixel wide
  bool window;                // the inside of the frame, from window_lo to window_hi
  bool round_window;          // with round ends
  int16_t window_lo, window_hi;
  int16_t reach;              // the widest half-width
  uint8_t paint;              // LfPaint
} LfBlade;

#define LF_HAND_MAX_BLADES 2
typedef struct {
  LfBlade blades[LF_HAND_MAX_BLADES];    // drawn in order
  uint8_t count;
  uint8_t fill;                          // LfHandFill
} LfHand;

// Hour hands are this many thousandths of the minute hand's reach in the same direction.
#define LF_HOUR_REACH_PERMILLE 620
// Every hour and minute hand starts this many pixels behind the pivot and ends at its reach.
#define LF_HAND_TAIL 4
// The second hand's counterweight behind the pivot, in pixels.
#define LF_SECOND_TAIL 14
// The set-back circle's diameter, in pixels.
#define LF_SECOND_DISC 15
// On a rectangular display the reach is also capped by an oval this many thousandths the size of
// the clear rectangle, so hands lengthen only moderately towards the corners.
#define LF_REACH_OVAL_PERMILLE 1120

// Hollow and lume hands' window: from this percent of the hand's length (from the pivot) to this
// percent. Its sides follow the hand's edges, inset by the frame thickness; round-tipped hands
// (Standard, Paddle) get a pill-shaped window, the others straight ends. The default leaves the
// outer quarter of the hand solid.
#define LF_WINDOW_START 10
#define LF_WINDOW_END 75
// The frame around a window, in pixels.
#define LF_FRAME_PX 3

// Builds an hour or minute hand pointing along (sin_v, cos_v) from `pivot`, its tip `length`
// pixels away, with the window spanning window_start..window_end percent of its length.
void lf_hand_build_window(LfHandShape shape, LfHandKind kind, LfHandFill fill, LfHandWidth width,
                          uint8_t window_start, uint8_t window_end, LfPoint pivot, int32_t sin_v,
                          int32_t cos_v, int16_t length, LfHand *out);

// The same with the default window (LF_WINDOW_START to LF_WINDOW_END).
void lf_hand_build(LfHandShape shape, LfHandKind kind, LfHandFill fill, LfHandWidth width,
                   LfPoint pivot, int32_t sin_v, int32_t cos_v, int16_t length, LfHand *out);

// Builds the second hand (no blades for LF_SECOND_OFF).
void lf_second_build(LfSecondStyle style, LfPoint pivot, int32_t sin_v, int32_t cos_v, int16_t length,
                     LfHand *out);

// A disc, such as the center pin, as a blade: `diameter` pixels across, so odd ones are centred on
// the pixel at `center`.
LfBlade lf_disc(LfPoint center, int16_t diameter);

// How far pixel (x, y) is inside a blade's outline, in sub-pixels; negative outside.
int32_t lf_blade_depth(const LfBlade *b, int x, int y);

// The same for its window (negative without one).
int32_t lf_blade_window_depth(const LfBlade *b, int x, int y);

// The pixels a blade can touch, `grow` pixels around it included.
LfRect lf_blade_bounds(const LfBlade *b, int grow);

// The color of pixel (x, y), so far `under`, once the blade is drawn over it: its frame or body in
// `color`, and its window in `inside` or, if that is 0, left as it is.
uint8_t lf_blade_shade(const LfBlade *b, int x, int y, LfEdges edges, uint8_t color, uint8_t inside,
                       uint8_t under);

// The same for a halo: a line LF_HALO_PX wide around the blade.
#define LF_HALO_PX 1
uint8_t lf_blade_halo(const LfBlade *b, int x, int y, LfEdges edges, uint8_t color, uint8_t under);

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
