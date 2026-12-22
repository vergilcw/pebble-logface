#include <stddef.h>
#include "icons.h"

static const LfIconBitmap s_icons[LF_ICON_COUNT] = {
  [LF_ICON_HEART] = {9, 8, {
    ".##...##.",
    "####.####",
    "#########",
    "#########",
    ".#######.",
    "..#####..",
    "...###...",
    "....#....",
  }},
  [LF_ICON_MOON] = {9, 9, {
    "..####...",
    ".###.....",
    "###......",
    "###......",
    "###......",
    "###......",
    "####....#",
    ".######..",
    "..####...",
  }},
  // Battery: a 13 x 7 outline with a nub, one to three segments inside.
  [LF_ICON_BATTERY_1] = {15, 7, {
    "#############..",
    "#...........#..",
    "#.##........###",
    "#.##........###",
    "#.##........###",
    "#...........#..",
    "#############..",
  }},
  [LF_ICON_BATTERY_2] = {15, 7, {
    "#############..",
    "#...........#..",
    "#.##.##.....###",
    "#.##.##.....###",
    "#.##.##.....###",
    "#...........#..",
    "#############..",
  }},
  [LF_ICON_BATTERY_3] = {15, 7, {
    "#############..",
    "#...........#..",
    "#.##.##.##..###",
    "#.##.##.##..###",
    "#.##.##.##..###",
    "#...........#..",
    "#############..",
  }},
  [LF_ICON_BATTERY_CHARGING] = {15, 7, {
    "#############..",
    "#......##...#..",
    "#.....##....###",
    "#....#####..###",
    "#.....##....###",
    "#....##.....#..",
    "#############..",
  }},
};

const LfIconBitmap *lf_icon(LfIcon icon) {
  if (icon <= LF_ICON_NONE || icon >= LF_ICON_COUNT) {
    return NULL;
  }
  return &s_icons[icon];
}

bool lf_icon_pixel(const LfIconBitmap *bitmap, int x, int y) {
  if (!bitmap || x < 0 || y < 0 || x >= bitmap->w || y >= bitmap->h) {
    return false;
  }
  return bitmap->rows[y][x] == '#';
}

LfIcon lf_battery_icon(int percent, bool charging, int threshold) {
  if (charging) {
    return LF_ICON_BATTERY_CHARGING;
  }
  if (percent > threshold) {
    return LF_ICON_NONE;
  }
  if (percent <= 10) {
    return LF_ICON_BATTERY_1;
  }
  return percent <= 20 ? LF_ICON_BATTERY_2 : LF_ICON_BATTERY_3;
}
