#!/usr/bin/env python3
"""Reads the complication fonts' characters off the emulator, for the settings page's preview
(ADR 0006): Pebble's built-in Gothic Bold fonts have no font file. A throwaway app draws every
character in its own cell, a screenful at a time, and logs its advance.

Writes src/preview/text_glyphs.json: {name: {height, inkTop, inkHeight, glyphs: {character:
{left, width, advance, top, height, bits}}}}. Run with the pebble-tool venv's Python; names of
fonts (small, medium, large) as arguments capture only those."""
import base64
import json
import os
import re
import subprocess
import sys
import tempfile
import time

from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FONTS = {"small": "GOTHIC_18_BOLD", "medium": "GOTHIC_24_BOLD", "large": "GOTHIC_28_BOLD"}   # LfTextSize
CHARS = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz\u00b0%:,.-+/ "
COLS, CW, CH = 8, 25, 36
CHUNK = COLS * 6           # characters that fit on a screen
WSCRIPT = """
top = '.'
out = 'build'
def options(ctx): ctx.load('pebble_sdk')
def configure(ctx): ctx.load('pebble_sdk')
def build(ctx):
    ctx.load('pebble_sdk')
    ctx.set_env(ctx.all_envs['emery'])
    ctx.set_group(ctx.env.PLATFORM_NAME)
    elf = '{}/pebble-app.elf'.format(ctx.env.BUILD_DIR)
    ctx.pbl_build(source=ctx.path.ant_glob('src/c/*.c'), target=elf, bin_type='app')
    ctx.set_group('bundle')
    ctx.pbl_bundle(binaries=[{'platform': 'emery', 'app_elf': elf}])
"""
APP = r"""
#include <pebble.h>
static const char *const C[] = {%s};
static GFont f;
static int w(const char *s) {
  return graphics_text_layout_get_content_size(s, f, GRect(0, 0, 200, 80), GTextOverflowModeFill, GTextAlignmentLeft).w;
}
static int h(const char *s) {
  return graphics_text_layout_get_content_size(s, f, GRect(0, 0, 200, 80), GTextOverflowModeFill, GTextAlignmentLeft).h;
}
static void up(Layer *l, GContext *ctx) {
  graphics_context_set_fill_color(ctx, GColorWhite);
  graphics_fill_rect(ctx, layer_get_bounds(l), 0, GCornerNone);
  graphics_context_set_text_color(ctx, GColorBlack);
  for (unsigned i = 0; i < ARRAY_LENGTH(C); i++) {
    graphics_draw_text(ctx, C[i], f, GRect(2 + (i %% %d) * %d, (i / %d) * %d, 40, 40), GTextOverflowModeFill,
                       GTextAlignmentLeft, NULL);
  }
}
static void log_all(void *data) {
  char s[8], out[100];
  int n = snprintf(out, sizeof out, "ADV 0");
  for (unsigned i = 0; i < ARRAY_LENGTH(C); i++) {
    snprintf(s, sizeof s, "0%%s0", C[i]);
    n += snprintf(out + n, sizeof out - n, " %%d", w(s) - w("00"));
    if (i %% 20 == 19 || i == ARRAY_LENGTH(C) - 1) {
      APP_LOG(APP_LOG_LEVEL_INFO, "%%s", out);
      n = snprintf(out, sizeof out, "ADV %%d", i + 1);
    }
  }
  APP_LOG(APP_LOG_LEVEL_INFO, "HEIGHT %%d", h("0"));
}
int main(void) {
  f = fonts_get_system_font(FONT_KEY_%s);
  Window *win = window_create();
  window_stack_push(win, false);
  Layer *r = window_get_root_layer(win), *l = layer_create(layer_get_bounds(r));
  layer_set_update_proc(l, up);
  layer_add_child(r, l);
  app_timer_register(4000, log_all, NULL);
  app_event_loop();
}
"""


def capture_chunk(key, chars):
    with tempfile.TemporaryDirectory() as tmp:
        os.makedirs(tmp + "/src/c")
        strings = ", ".join('"%s"' % c.replace("\u00b0", "\\u00b0") for c in chars)
        open(tmp + "/src/c/main.c", "w").write(APP % (strings, COLS, CW, COLS, CH, key))
        open(tmp + "/wscript", "w").write(WSCRIPT)
        json.dump({"name": "glyphs", "author": "LogFace", "version": "1.0.0", "private": True, "dependencies": {},
                   "pebble": {"displayName": "glyphs", "uuid": "0b2a7c1e-5d1f-4e2a-9c3b-1a2b3c4d5e70", "sdkVersion": "3",
                              "enableMultiJS": False, "targetPlatforms": ["emery"], "watchapp": {"watchface": True},
                              "resources": {"media": []}}}, open(tmp + "/package.json", "w"))
        run = lambda *a: subprocess.run(["pebble", *a], cwd=tmp, check=True, stdout=subprocess.DEVNULL)
        run("build")
        run("install", "--emulator", "emery", "--vnc")
        logs = subprocess.Popen(["pebble", "logs", "--emulator", "emery", "--vnc"], cwd=tmp, stdout=subprocess.PIPE, text=True)
        run("install", "--emulator", "emery", "--vnc")
        time.sleep(7)
        run("screenshot", "--emulator", "emery", "--vnc", "--no-open", tmp + "/s.png")
        logs.terminate()
        text = logs.communicate()[0]
        shot = Image.open(tmp + "/s.png").convert("L").copy()
    adv = {}
    for start, values in re.findall(r"ADV (\d+)((?: -?\d+)+)", text):
        for i, v in enumerate(values.split()):
            adv[int(start) + i] = int(v)
    height = int(re.findall(r"HEIGHT (\d+)", text)[-1])
    glyphs = {}
    for i, c in enumerate(chars):
        x0, y0 = 2 + (i % COLS) * CW, (i // COLS) * CH
        ink = {(x, y) for y in range(CH) for x in range(-2, CW - 2)
               if x0 + x < shot.width and shot.getpixel((x0 + x, y0 + y)) < 128}
        g = {"left": 0, "width": 0, "advance": adv[i], "top": 0, "height": 0, "bits": ""}
        if ink:
            xs, ys = [p[0] for p in ink], [p[1] for p in ink]
            g.update(left=min(xs), width=max(xs) - min(xs) + 1, top=min(ys), height=max(ys) - min(ys) + 1)
            bits = [(g["left"] + x, g["top"] + y) in ink for y in range(g["height"]) for x in range(g["width"])]
            g["bits"] = base64.b64encode(bytes(sum(b << (7 - k) for k, b in enumerate(bits[j:j + 8]))
                                               for j in range(0, len(bits), 8))).decode()
        glyphs[c] = g
    return height, glyphs


def capture(key):
    glyphs = {}
    for at in range(0, len(CHARS), CHUNK):
        height, part = capture_chunk(key, CHARS[at:at + CHUNK])
        glyphs.update(part)
    return {"height": height, "inkTop": glyphs["H"]["top"], "inkHeight": glyphs["H"]["height"],
            "glyphs": glyphs}


if __name__ == "__main__":
    path = os.path.join(ROOT, "src", "preview", "text_glyphs.json")
    out = json.load(open(path)) if sys.argv[1:] else {}
    out.update((name, capture(FONTS[name])) for name in sys.argv[1:] or FONTS)
    with open(path, "w") as f:
        json.dump(out, f, ensure_ascii=False, separators=(",", ":"))
        f.write("\n")
    for name, f in out.items():
        print(name, {k: v for k, v in f.items() if k != "glyphs"}, "M", f["glyphs"]["M"]["advance"])
