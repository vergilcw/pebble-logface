#include "complications.h"

#define LF_SLOT_STEP 2

bool lf_slot_moves(LfSlot slot, int chars) {
  switch (slot) {
    case LF_SLOT_LEFT:
    case LF_SLOT_RIGHT:
      return true;
    case LF_SLOT_TOP:
      return chars <= LF_SLOT_TOP_MOVE_CHARS;
    default:
      return false;
  }
}

LfPoint lf_slot_home(LfPoint center, int16_t inner, int16_t outer, LfSlot slot) {
  const int16_t d = (int16_t)((inner + outer) / 2);
  switch (slot) {
    case LF_SLOT_TOP: return (LfPoint){center.x, center.y - d};
    case LF_SLOT_BOTTOM: return (LfPoint){center.x, center.y + d};
    case LF_SLOT_LEFT: return (LfPoint){center.x - d, center.y};
    default: return (LfPoint){center.x + d, center.y};
  }
}

// Even-odd test of a pixel centre against a polygon.
static bool prv_inside(int32_t x, int32_t y, const LfHandPart *p) {
  bool in = false;
  for (int i = 0, j = p->count - 1; i < p->count; j = i++) {
    const int32_t xi = p->points[i].x, yi = p->points[i].y, xj = p->points[j].x, yj = p->points[j].y;
    if ((yi > y) != (yj > y)) {
      // x of the edge at this y, compared without division.
      const int64_t lhs = (int64_t)(x - xi) * (yj - yi), rhs = (int64_t)(xj - xi) * (y - yi);
      if (yj > yi ? lhs < rhs : lhs > rhs) {
        in = !in;
      }
    }
  }
  return in;
}

int lf_box_cover(LfRect box, const LfHandPart *outlines, int count) {
  if (box.w <= 0 || box.h <= 0) {
    return 0;
  }
  int covered = 0;
  for (int y = box.y; y < box.y + box.h; y++) {
    for (int x = box.x; x < box.x + box.w; x++) {
      for (int i = 0; i < count; i++) {
        if (outlines[i].count >= 3 && prv_inside(x, y, &outlines[i])) {
          covered++;
          break;
        }
      }
    }
  }
  return covered * 1000 / (box.w * box.h);
}

static LfRect prv_shift(LfSlot slot, LfRect box, int16_t offset) {
  if (slot == LF_SLOT_TOP || slot == LF_SLOT_BOTTOM) {
    box.x += offset;
  } else {
    box.y += offset;
  }
  return box;
}

int16_t lf_slot_offset(LfSlot slot, LfRect home, const LfHandPart *outlines, int count, int16_t previous) {
  int16_t reach = slot == LF_SLOT_TOP ? LF_SLOT_MAX_OFFSET_TOP : LF_SLOT_MAX_OFFSET;
  if (slot != LF_SLOT_TOP && home.h / 2 + LF_SLOT_CLEARANCE > reach) {
    reach = home.h / 2 + LF_SLOT_CLEARANCE;   // a stacked text has farther to go
  }
  const int at_home = lf_box_cover(home, outlines, count);
  if (at_home <= LF_SLOT_HOME_PERMILLE) {
    return 0;
  }
  const bool moved = previous != 0 && previous >= -reach && previous <= reach;
  if (moved && lf_box_cover(prv_shift(slot, home, previous), outlines, count) <= LF_SLOT_COVER_PERMILLE) {
    return previous;   // still clear where it is
  }
  if (!moved && at_home <= LF_SLOT_COVER_PERMILLE) {
    return 0;          // only grazed at home
  }
  // The nearest clear spot, from where the text is now. A moved text keeps to its side and steps
  // along. Of two spots as near, the one the hands are moving away from (they turn clockwise:
  // rightwards past the top slot, downwards past the right one, upwards past the left one), so
  // it isn't in their way again a minute later.
  const int16_t from = moved ? previous : 0;
  const int16_t away = slot == LF_SLOT_LEFT ? 1 : -1;
  int16_t best = 0;
  int best_cover = at_home;
  for (int pass = 0; pass < 2; pass++) {
    // Pass 0 keeps a moved text on its side. Only if no spot there is clear does pass 1 let it
    // cross to the other side, the nearest clear spot from home: being readable comes first.
    if (pass == 1 && !moved) {
      break;
    }
    const int16_t start = pass ? 0 : from;
    for (int16_t d = LF_SLOT_STEP; d <= 2 * reach; d += LF_SLOT_STEP) {
      const int16_t tries[2] = {(int16_t)(start + away * d), (int16_t)(start - away * d)};
      for (int k = 0; k < 2; k++) {
        const int16_t o = tries[k];
        const bool across = moved && ((o > 0 && from < 0) || (o < 0 && from > 0));
        if (o < -reach || o > reach || (pass == 0 && across)) {
          continue;
        }
        const int cover = o == 0 ? at_home : lf_box_cover(prv_shift(slot, home, o), outlines, count);
        if (cover <= LF_SLOT_COVER_PERMILLE) {
          return o;
        }
        if (cover < best_cover) {
          best_cover = cover;
          best = o;
        }
      }
    }
  }
  // Nothing within reach clears the hands: the least covered spot, if it is clearly better than
  // home.
  return best_cover * 2 <= at_home ? best : 0;
}
