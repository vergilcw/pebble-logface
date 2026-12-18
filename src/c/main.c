// LogFace: M0 placeholder dial (hour and minute hands only).
// It proves the toolchain, emulator and CI work end to end; the real dial starts in M1.
#include <pebble.h>
#include "core/clock_math.h"

_Static_assert(LF_ANGLE_MAX == TRIG_MAX_ANGLE, "clock_math angle unit must match the SDK");

static Window *s_window;
static Layer *s_dial_layer;
static struct tm s_now;

static GPoint prv_hand_end(GPoint center, int32_t angle, int16_t length) {
  return GPoint(center.x + (int16_t)(sin_lookup(angle) * length / TRIG_MAX_RATIO),
                center.y - (int16_t)(cos_lookup(angle) * length / TRIG_MAX_RATIO));
}

static void prv_draw_hand(GContext *ctx, GPoint center, int32_t angle, int16_t length,
                          uint8_t width, GColor color) {
  graphics_context_set_stroke_color(ctx, color);
  graphics_context_set_stroke_width(ctx, width);
  graphics_draw_line(ctx, center, prv_hand_end(center, angle, length));
}

static void prv_dial_update_proc(Layer *layer, GContext *ctx) {
  const GRect bounds = layer_get_unobstructed_bounds(layer);
  const GPoint center = grect_center_point(&bounds);
  const int16_t radius = (bounds.size.w < bounds.size.h ? bounds.size.w : bounds.size.h) / 2;

  graphics_context_set_fill_color(ctx, GColorWhite);
  graphics_fill_rect(ctx, layer_get_bounds(layer), 0, GCornerNone);
  graphics_context_set_antialiased(ctx, true);

  prv_draw_hand(ctx, center, lf_hour_angle(s_now.tm_hour, s_now.tm_min),
                radius * 55 / 100, 9, GColorBlack);
  prv_draw_hand(ctx, center, lf_minute_angle(s_now.tm_min, 0), radius * 85 / 100, 7,
                PBL_IF_COLOR_ELSE(GColorCobaltBlue, GColorBlack));

  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_circle(ctx, center, 5);
}

static void prv_tick_handler(struct tm *tick_time, TimeUnits units_changed) {
  s_now = *tick_time;
  layer_mark_dirty(s_dial_layer);
}

static void prv_window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  s_dial_layer = layer_create(layer_get_bounds(root));
  layer_set_update_proc(s_dial_layer, prv_dial_update_proc);
  layer_add_child(root, s_dial_layer);
}

static void prv_window_unload(Window *window) {
  layer_destroy(s_dial_layer);
}

static void prv_init(void) {
  time_t now = time(NULL);
  s_now = *localtime(&now);

  s_window = window_create();
  window_set_window_handlers(s_window, (WindowHandlers){
    .load = prv_window_load,
    .unload = prv_window_unload,
  });
  window_stack_push(s_window, false);

  // Battery: redraw once per minute only.
  tick_timer_service_subscribe(MINUTE_UNIT, prv_tick_handler);
}

static void prv_deinit(void) {
  tick_timer_service_unsubscribe();
  window_destroy(s_window);
}

int main(void) {
  prv_init();
  app_event_loop();
  prv_deinit();
}
