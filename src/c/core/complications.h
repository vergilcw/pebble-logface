#pragma once
// Complication slots and hand avoidance (requirements C1, C2): no Pebble UI calls, so it can be
// unit-tested on the host and run in the settings page's preview.
//
// Four slots sit inside the numerals: top, right, bottom and left. A slot's text stays at its
// home while the hands cover it only slightly. Once they cover more, it slides the smallest
// distance that clears them, along one axis and within a small bound, and goes back home once
// home is clear again. Texts are at most 6 characters (C12). Only the left and right slots move (up or down), and the top slot
// (sideways) while its text is short; the bottom slot never moves, the hands may cover it.
// Placement is worked out once a minute, from the hour and minute hands only: the second hand
// passes too quickly to matter.
#include <stdbool.h>
#include <stdint.h>
#include "dial_layout.h"
#include "hands.h"

typedef enum { LF_SLOT_TOP, LF_SLOT_RIGHT, LF_SLOT_BOTTOM, LF_SLOT_LEFT, LF_SLOT_COUNT } LfSlot;

// The top slot moves only while its text has at most this many characters.
#define LF_SLOT_TOP_MOVE_CHARS 4
// The farthest a slot moves from home, in pixels: up or down for the side slots, which clears a
// hand across the text's height; sideways for the top slot, about half a short word, which
// clears a hand through the middle of four characters in the larger size.
#define LF_SLOT_MAX_OFFSET 16
#define LF_SLOT_MAX_OFFSET_TOP 28
// A text taller than one line may go as far as clears a hand through its middle: half its
// height and this much.
#define LF_SLOT_CLEARANCE 9
// Hands may cover up to this share of a text's ink box (per mille, the box including a pixel's
// margin) before it moves: a graze of the margin, not of the letters. Once moved, it returns
// home only when home is clear.
#define LF_SLOT_COVER_PERMILLE 20
#define LF_SLOT_HOME_PERMILLE 0

// Whether a slot moves to avoid the hands, for text of `chars` characters.
bool lf_slot_moves(LfSlot slot, int chars);

// Centre of a slot's text at home, on the axis through the slot's numeral: midway between the
// center pin's surroundings (`inner` pixels from the center) and `outer`, the distance from the
// center to the numeral's inner edge (or to the edge of the hands' room without numerals).
LfPoint lf_slot_home(LfPoint center, int16_t inner, int16_t outer, LfSlot slot);

// How much of a box the hands cover, in per mille: pixels whose centres lie inside any of the
// outlines (the hands' outer outlines, LfHand.halos).
int lf_box_cover(LfRect box, const LfHandPart *outlines, int count);

// The text box's offset from home (along y for left and right, x for top) that keeps it
// legible: home while it is covered by little; else the smallest offset within the slot's
// reach (LF_SLOT_MAX_OFFSET, LF_SLOT_MAX_OFFSET_TOP) that clears the hands, trying both
// directions; if none does, the least covered, when that is clearly better. `previous` is last
// minute's offset: a moved box stays where it is while that still works and home isn't clear, so
// it doesn't flicker, and when it must move again it takes the nearest clear spot on the same
// side, stepping along. Only when no spot on its side is clear does it cross to the other side
// (a hand catching up with it): readable first, then still.
int16_t lf_slot_offset(LfSlot slot, LfRect home, const LfHandPart *outlines, int count, int16_t previous);
