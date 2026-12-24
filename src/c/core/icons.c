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
  [LF_ICON_QUIET_ZZ] = {16, 12, {
    "........########",
    "........########",
    ".............##.",
    "............##..",
    "..........##....",
    ".........##.....",
    "######..########",
    "....##..########",
    "...##...........",
    "..##............",
    ".##.............",
    "######..........",
  }},
  [LF_ICON_QUIET_MUTE] = {15, 11, {
    ".....##........",
    "....###........",
    "#######.#.....#",
    "#######.##...##",
    "#######..##.##.",
    "#######...###..",
    "#######..##.##.",
    "#######.##...##",
    "#######.#.....#",
    "....###........",
    ".....##........",
  }},
  // Upright and small: an outline 7 x 12 with a nub, filled from the bottom.
  [LF_ICON_BATTERY_1] = {7, 12, {
    "..###..",
    "#######",
    "#.....#",
    "#.....#",
    "#.....#",
    "#.....#",
    "#.....#",
    "#.....#",
    "#.....#",
    "#######",
    "#######",
    "#######",
  }},
  [LF_ICON_BATTERY_2] = {7, 12, {
    "..###..",
    "#######",
    "#.....#",
    "#.....#",
    "#.....#",
    "#.....#",
    "#.....#",
    "#.....#",
    "#######",
    "#######",
    "#######",
    "#######",
  }},
  [LF_ICON_BATTERY_3] = {7, 12, {
    "..###..",
    "#######",
    "#.....#",
    "#.....#",
    "#.....#",
    "#.....#",
    "#.....#",
    "#######",
    "#######",
    "#######",
    "#######",
    "#######",
  }},
  // Lit dots are 4 px across, spent ones 2 px.
  [LF_ICON_DOTS_1] = {18, 4, {
    ".##...............",
    "####....##.....##.",
    "####....##.....##.",
    ".##...............",
  }},
  [LF_ICON_DOTS_2] = {18, 4, {
    ".##.....##........",
    "####...####....##.",
    "####...####....##.",
    ".##.....##........",
  }},
  [LF_ICON_DOTS_3] = {18, 4, {
    ".##.....##.....##.",
    "####...####...####",
    "####...####...####",
    ".##.....##.....##.",
  }},
  // Weather, in two tones: '#' outline, 'o' filling (light, or dark for rough
  // weather), 'w' always light: the sun or moon behind a cloud. Raindrops are 3 px strokes:
  // single-pixel ones can't be seen on the wrist.
  [LF_ICON_SUN] = {13, 13, {
    "......#......",
    "..#...#...#..",
    "...#.....#...",
    ".....###.....",
    "....#ooo#....",
    "...#ooooo#...",
    "##.#ooooo#.##",
    "...#ooooo#...",
    "....#ooo#....",
    ".....###.....",
    "...#.....#...",
    "..#...#...#..",
    "......#......",
  }},
  [LF_ICON_CLEAR_NIGHT] = {10, 10, {
    "...###....",
    "..#oo#....",
    ".#oo#.....",
    "#ooo#.....",
    "#ooo#.....",
    "#oooo#....",
    "#ooooo####",
    ".#ooooooo#",
    "..#ooooo#.",
    "...#####..",
  }},
  [LF_ICON_PARTLY_CLOUDY] = {18, 13, {
    "......#...........",
    "..#...#...#.......",
    "...#.....#........",
    ".....###..........",
    "....#www..........",
    "...#www..###......",
    "##.#....#ooo#.....",
    ".....###ooooo##...",
    "....#oooooooooo#..",
    "...#ooooooooooo##.",
    "...#ooooooooooooo#",
    "...#ooooooooooooo#",
    "....#############.",
  }},
  [LF_ICON_PARTLY_CLOUDY_NIGHT] = {17, 12, {
    "...###...........",
    "..#ww#...........",
    ".#ww#............",
    "#www#............",
    "#www#...###......",
    "#ww....#ooo#.....",
    "#w..###ooooo##...",
    "...#oooooooooo#..",
    "..#ooooooooooo##.",
    "..#ooooooooooooo#",
    "..#ooooooooooooo#",
    "...#############.",
  }},
  [LF_ICON_CLOUDY] = {15, 8, {
    "......###......",
    ".....#ooo#.....",
    "..###ooooo##...",
    ".#oooooooooo#..",
    "#ooooooooooo##.",
    "#ooooooooooooo#",
    "#ooooooooooooo#",
    ".#############.",
  }},
  [LF_ICON_FOG] = {15, 10, {
    ".....####......",
    "..###oooo#.....",
    ".#oooooooo###..",
    "#oooooooooooo#.",
    "#ooooooooooooo#",
    ".#############.",
    "...............",
    ".############..",
    "...............",
    "...############",
  }},
  [LF_ICON_WIND] = {15, 9, {
    "........###....",
    ".......#...#...",
    "...........#...",
    "###########....",
    "...............",
    "#############..",
    ".............#.",
    "..........#..#.",
    "...........##..",
  }},
  [LF_ICON_LIGHT_RAIN] = {15, 11, {
    ".....####......",
    "..###oooo#.....",
    ".#oooooooo###..",
    "#oooooooooooo#.",
    "#ooooooooooooo#",
    ".#############.",
    "...............",
    "....##.....##..",
    "...###....###..",
    "..###....###...",
    "..##.....##....",
  }},
  [LF_ICON_HEAVY_RAIN] = {15, 12, {
    ".....####......",
    "..###oooo#.....",
    ".#oooooooo###..",
    "#oooooooooooo#.",
    "#ooooooooooooo#",
    ".#############.",
    "...............",
    "...##...##...##",
    "..###..###..###",
    "..##...##...##.",
    ".###..###..###.",
    ".##...##...##..",
  }},
  [LF_ICON_THUNDERSTORM] = {15, 12, {
    ".....####......",
    "..###oooo#.....",
    ".#oooooooo###..",
    "#oooooooooooo#.",
    "#ooooooooooooo#",
    ".#############.",
    ".......##......",
    "......##.......",
    ".....#####.....",
    ".......##......",
    "......##.......",
    "......#........",
  }},
  [LF_ICON_LIGHT_SNOW] = {15, 10, {
    ".....####......",
    "..###oooo#.....",
    ".#oooooooo###..",
    "#oooooooooooo#.",
    "#ooooooooooooo#",
    ".#############.",
    "...............",
    "...#.......#...",
    "..###.....###..",
    "...#.......#...",
  }},
  [LF_ICON_HEAVY_SNOW] = {15, 12, {
    ".....####......",
    "..###oooo#.....",
    ".#oooooooo###..",
    "#oooooooooooo#.",
    "#ooooooooooooo#",
    ".#############.",
    "...............",
    "..#.....#......",
    ".###...###..#..",
    "..#..#..#..###.",
    "....###.....#..",
    ".....#.........",
  }},
  [LF_ICON_RAIN_AND_SNOW] = {15, 11, {
    ".....####......",
    "..###oooo#.....",
    ".#oooooooo###..",
    "#oooooooooooo#.",
    "#ooooooooooooo#",
    ".#############.",
    "...............",
    "....##.........",
    "...###.....#...",
    "..###.....###..",
    "..##.......#...",
  }},
};

const LfIconBitmap *lf_icon(LfIcon icon) {
  if (icon <= LF_ICON_NONE || icon >= LF_ICON_COUNT) {
    return NULL;
  }
  return &s_icons[icon];
}

char lf_icon_pixel(const LfIconBitmap *bitmap, int x, int y) {
  if (!bitmap || x < 0 || y < 0 || x >= bitmap->w || y >= bitmap->h) {
    return '.';
  }
  return bitmap->rows[y][x];
}

LfIcon lf_battery_icon(LfBatteryStyle style, int percent) {
  if (percent > LF_BATTERY_LOW || style == LF_BATTERY_TICKS) {
    return LF_ICON_NONE;
  }
  const LfIcon first = style == LF_BATTERY_DOTS ? LF_ICON_DOTS_1 : LF_ICON_BATTERY_1;
  return (LfIcon)(first + (percent > 20 ? 2 : percent > 10 ? 1 : 0));
}

int lf_battery_ticks(int percent) {
  if (percent > LF_BATTERY_LOW) {
    return 0;
  }
  const int gone = (LF_BATTERY_LOW - percent) * LF_BATTERY_TICK_COUNT / LF_BATTERY_LOW + 1;
  return gone < LF_BATTERY_TICK_COUNT ? gone : LF_BATTERY_TICK_COUNT;
}

int lf_second_step(int percent) {
  return percent > 20 ? 1 : percent > 10 ? 2 : 4;
}
