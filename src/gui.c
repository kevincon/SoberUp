#include "gui.h"
#include "alert.h"

static Window *window;
static StatusBarLayer *status_bar;

/* Action bar */
static ActionBarLayer *action_bar;
static GBitmap *action_icon_plus;
static GBitmap *action_icon_minus;

/* Top bar */
static Layer *top_bar;
static TextLayer *header_text_layer;
static BitmapLayer *beer_layer;
static GBitmap *menu_icon_beer;
static TextLayer *drink_counter_text_layer;

/* Body */
static TextLayer *body_text_layer;
static TextLayer *label_text_layer;
static TextLayer *effects_text_layer;

/* Bottom bar */
static Layer *bottom_bar;
static BitmapLayer *stopwatch_layer;
static GBitmap *bottom_icon_stopwatch;
static TextLayer *countdown_label_layer;
static TextLayer *countdown_text_layer;

#if defined(PBL_ROUND) || defined(PBL_PLATFORM_EMERY) || defined(PBL_PLATFORM_FLINT)
#define COLUMN_LAYOUT
#endif

#ifdef COLUMN_LAYOUT
/*
 * Pebble Round 2 (gabbro), Pebble Time 2 (emery) and Pebble 2 Duo (flint): everything is stacked in a single centered
 * column to the left of the action bar, so nothing gets cut off by the edges of a round display.
 */

#if defined(PBL_ROUND)
// Vertical positions of the rows on a 260x260 display
#define COLUMN_TOP_ROW_Y 38
#define COLUMN_EBAC_Y 72
#define COLUMN_LABEL_Y 106
#define COLUMN_EFFECTS_Y 126
#define COLUMN_COUNTDOWN_LABEL_Y 166
#define COLUMN_COUNTDOWN_Y 186
#elif defined(PBL_PLATFORM_EMERY)
// 200x228
#define COLUMN_TOP_ROW_Y 22
#define COLUMN_EBAC_Y 56
#define COLUMN_LABEL_Y 90
#define COLUMN_EFFECTS_Y 110
#define COLUMN_COUNTDOWN_LABEL_Y 158
#define COLUMN_COUNTDOWN_Y 178
#else
// 144x168
#define COLUMN_TOP_ROW_Y 18
#define COLUMN_EBAC_Y 42
#define COLUMN_LABEL_Y 68
#define COLUMN_EFFECTS_Y 84
#define COLUMN_COUNTDOWN_LABEL_Y 116
#define COLUMN_COUNTDOWN_Y 132
#endif
#define COLUMN_ICON_GAP 4

#if defined(PBL_PLATFORM_FLINT)
#define COLUMN_FONT_HEADER FONT_KEY_GOTHIC_18
#define COLUMN_FONT_EBAC FONT_KEY_GOTHIC_24_BOLD
#define COLUMN_FONT_LABEL FONT_KEY_GOTHIC_14
#define COLUMN_FONT_EFFECTS FONT_KEY_GOTHIC_18_BOLD
#define COLUMN_FONT_COUNTDOWN_LABEL FONT_KEY_GOTHIC_14
#define COLUMN_FONT_COUNTDOWN FONT_KEY_GOTHIC_18
#else
#define COLUMN_FONT_HEADER FONT_KEY_GOTHIC_24
#define COLUMN_FONT_EBAC FONT_KEY_GOTHIC_28_BOLD
#define COLUMN_FONT_LABEL FONT_KEY_GOTHIC_18
#define COLUMN_FONT_EFFECTS FONT_KEY_GOTHIC_24_BOLD
#define COLUMN_FONT_COUNTDOWN_LABEL FONT_KEY_GOTHIC_18
#define COLUMN_FONT_COUNTDOWN FONT_KEY_GOTHIC_24
#endif

static char drinks_header_text[20];

// Horizontal center and width of the content column (the area left of the action bar)
static int16_t column_content_center_x(void) {
    const int16_t width = layer_get_frame(window_get_root_layer(window)).size.w;
    // On a round display the column moves a little right, where the circle is wider
    return (width - ACTION_BAR_WIDTH) / 2 + PBL_IF_ROUND_ELSE(ACTION_BAR_WIDTH / 4, 0);
}

static int16_t column_content_width(void) {
    const int16_t width = layer_get_frame(window_get_root_layer(window)).size.w;
    return width - ACTION_BAR_WIDTH - PBL_IF_ROUND_ELSE(ACTION_BAR_WIDTH / 2, 4);
}

static TextLayer *column_create_centered_text(const int16_t y, const int16_t height, const char *font_key) {
    const int16_t width = column_content_width();
    TextLayer *layer = text_layer_create(GRect(column_content_center_x() - width / 2, y, width, height));
    text_layer_set_font(layer, fonts_get_system_font(font_key));
    text_layer_set_background_color(layer, GColorClear);
    text_layer_set_text_alignment(layer, GTextAlignmentCenter);
    return layer;
}

/*
 * Lays out an [icon][gap][text] group, centered on the content column. Needs to be called again whenever the text
 * changes, as the width of the group depends on it.
 */
static void column_layout_icon_and_text(BitmapLayer *icon_layer, TextLayer *text_layer, const char *font_key,
                                       const int16_t y, const int16_t height, const int16_t icon_y_offset) {
    const GRect icon_frame = layer_get_frame(bitmap_layer_get_layer(icon_layer));
    const GSize text_size = graphics_text_layout_get_content_size(
        text_layer_get_text(text_layer),
        fonts_get_system_font(font_key),
        GRect(0, 0, column_content_width(), height),
        GTextOverflowModeTrailingEllipsis,
        GTextAlignmentLeft
    );
    const int16_t group_width = icon_frame.size.w + COLUMN_ICON_GAP + text_size.w;
    const int16_t start_x = column_content_center_x() - group_width / 2;

    layer_set_frame(bitmap_layer_get_layer(icon_layer),
                    GRect(start_x, y + icon_y_offset, icon_frame.size.w, icon_frame.size.h));
    // Leave a few pixels of slack so text never gets wrapped because of rounding
    layer_set_frame(text_layer_get_layer(text_layer),
                    GRect(start_x + icon_frame.size.w + COLUMN_ICON_GAP, y, text_size.w + 4, height));
}

static void column_layout_top_bar(void) {
    column_layout_icon_and_text(beer_layer, header_text_layer, COLUMN_FONT_HEADER, COLUMN_TOP_ROW_Y, 30, 2);
}

static void column_layout_bottom_bar(void) {
    column_layout_icon_and_text(stopwatch_layer, countdown_text_layer, COLUMN_FONT_COUNTDOWN, COLUMN_COUNTDOWN_Y, 30, 7);
}
#endif

static void load_action_bar() {
    action_bar = action_bar_layer_create();
    action_bar_layer_add_to_window(action_bar, window);

    action_icon_plus = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_ACTION_ICON_PLUS);
    action_icon_minus = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_ACTION_ICON_MINUS);
}

static void unload_action_bar() {
    gbitmap_destroy(action_icon_plus);
    gbitmap_destroy(action_icon_minus);

    action_bar_layer_destroy(action_bar);
}

static void load_status_bar() {
    Layer *root_layer = window_get_root_layer(window);
    status_bar = status_bar_layer_create();
    layer_add_child(root_layer, status_bar_layer_get_layer(status_bar));
}

static void unload_status_bar() {
    status_bar_layer_destroy(status_bar);
}

#ifdef COLUMN_LAYOUT
static void load_top_bar() {
    Layer *root_layer = window_get_root_layer(window);

    // Single line: [beer icon] Std. drinks: N
    top_bar = layer_create(layer_get_frame(root_layer));
    layer_add_child(root_layer, top_bar);

    menu_icon_beer = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_MENU_ICON_BEER);
    beer_layer = bitmap_layer_create(gbitmap_get_bounds(menu_icon_beer));
    bitmap_layer_set_bitmap(beer_layer, menu_icon_beer);
    bitmap_layer_set_alignment(beer_layer, GAlignCenter);
    bitmap_layer_set_compositing_mode(beer_layer, GCompOpSet);
    layer_add_child(top_bar, bitmap_layer_get_layer(beer_layer));

    header_text_layer = text_layer_create(GRect(0, COLUMN_TOP_ROW_Y, 0, 30));
    text_layer_set_font(header_text_layer, fonts_get_system_font(COLUMN_FONT_HEADER));
    text_layer_set_background_color(header_text_layer, GColorClear);
    layer_add_child(top_bar, text_layer_get_layer(header_text_layer));

    // The counter is merged into the header text in the column layout
    drink_counter_text_layer = NULL;
    gui_update_drink_counter("0");
}

static void unload_top_bar() {
    gbitmap_destroy(menu_icon_beer);
    bitmap_layer_destroy(beer_layer);
    text_layer_destroy(header_text_layer);
    layer_destroy(top_bar);
}
#else
static void load_top_bar() {
    Layer *root_layer = window_get_root_layer(window);
    const int16_t width = layer_get_frame(root_layer).size.w - ACTION_BAR_WIDTH - 6;

    top_bar = layer_create(GRect(3, 18, width, 28));
    layer_add_child(root_layer, top_bar);

    header_text_layer = text_layer_create(GRect(0, 4, 80, 56));
    text_layer_set_font(header_text_layer, fonts_get_system_font(FONT_KEY_GOTHIC_18));
    text_layer_set_background_color(header_text_layer, GColorClear);
    text_layer_set_text(header_text_layer, "Std. drinks:");
    layer_add_child(top_bar, text_layer_get_layer(header_text_layer));
    
    menu_icon_beer = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_MENU_ICON_BEER);
    const GRect beer_bounds = gbitmap_get_bounds(menu_icon_beer);
    const int16_t beer_width = beer_bounds.size.w;
    const int16_t beer_height = beer_bounds.size.h;
    beer_layer = bitmap_layer_create(GRect(width - beer_width, 0, beer_width, beer_height));
    bitmap_layer_set_bitmap(beer_layer, menu_icon_beer);
    bitmap_layer_set_alignment(beer_layer, GAlignCenter);
    bitmap_layer_set_compositing_mode(beer_layer, GCompOpSet);

    drink_counter_text_layer = text_layer_create(GRect(width - beer_width - 32, 4, 28, 38));
    text_layer_set_font(drink_counter_text_layer, fonts_get_system_font(FONT_KEY_GOTHIC_18));
    text_layer_set_background_color(drink_counter_text_layer, GColorClear);
    text_layer_set_text(drink_counter_text_layer, "0");
    text_layer_set_text_alignment(drink_counter_text_layer, GTextAlignmentRight);
    layer_add_child(top_bar, text_layer_get_layer(drink_counter_text_layer));   

    layer_add_child(top_bar, bitmap_layer_get_layer(beer_layer));
}

static void unload_top_bar() {
    gbitmap_destroy(menu_icon_beer);
    bitmap_layer_destroy(beer_layer);
    text_layer_destroy(header_text_layer);
    text_layer_destroy(drink_counter_text_layer);
    layer_destroy(top_bar);
}
#endif

#ifdef COLUMN_LAYOUT
static void load_body() {
    Layer *root_layer = window_get_root_layer(window);

    body_text_layer = column_create_centered_text(COLUMN_EBAC_Y, 36, COLUMN_FONT_EBAC);
    layer_add_child(root_layer, text_layer_get_layer(body_text_layer));

    label_text_layer = column_create_centered_text(COLUMN_LABEL_Y, 24, COLUMN_FONT_LABEL);
    text_layer_set_text(label_text_layer, "(Estimated BAC)");
    layer_add_child(root_layer, text_layer_get_layer(label_text_layer));

    effects_text_layer = column_create_centered_text(COLUMN_EFFECTS_Y, 30, COLUMN_FONT_EFFECTS);
    layer_add_child(root_layer, text_layer_get_layer(effects_text_layer));
}
#else
static void load_body() {
    Layer *root_layer = window_get_root_layer(window);
    const int16_t width = layer_get_frame(root_layer).size.w - ACTION_BAR_WIDTH - 3;

    body_text_layer = text_layer_create(GRect(2, 15 + 35, width, 60));
    text_layer_set_font(body_text_layer, fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD));
    text_layer_set_background_color(body_text_layer, GColorClear);
    text_layer_set_text_alignment(body_text_layer, GTextAlignmentCenter);
    layer_add_child(root_layer, text_layer_get_layer(body_text_layer));

    label_text_layer = text_layer_create(GRect(2, 15 + 35 + 28, width, 60));
    text_layer_set_font(label_text_layer, fonts_get_system_font(FONT_KEY_GOTHIC_14));
    text_layer_set_background_color(label_text_layer, GColorClear);
    text_layer_set_text_alignment(label_text_layer, GTextAlignmentCenter);
    text_layer_set_text(label_text_layer, "(Estimated BAC)");
    layer_add_child(root_layer, text_layer_get_layer(label_text_layer));

    effects_text_layer = text_layer_create(GRect(2, 15 + 35 + 28 + 12, width, 60));
    text_layer_set_font(effects_text_layer, fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD));
    text_layer_set_background_color(effects_text_layer, GColorClear);
    text_layer_set_text_alignment(effects_text_layer, GTextAlignmentCenter);
    layer_add_child(root_layer, text_layer_get_layer(effects_text_layer));
}
#endif

static void unload_body() {
    text_layer_destroy(body_text_layer);
    text_layer_destroy(label_text_layer);
    text_layer_destroy(effects_text_layer);
}

#ifdef COLUMN_LAYOUT
static void load_bottom_bar() {
    Layer *root_layer = window_get_root_layer(window);

    bottom_bar = layer_create(layer_get_frame(root_layer));
    layer_add_child(root_layer, bottom_bar);

    countdown_label_layer = column_create_centered_text(COLUMN_COUNTDOWN_LABEL_Y, 24, COLUMN_FONT_COUNTDOWN_LABEL);
    text_layer_set_text(countdown_label_layer, "Est. time to 0 BAC:");
    layer_add_child(bottom_bar, text_layer_get_layer(countdown_label_layer));

    // Second line: [stopwatch icon] 00 H 00 M
    bottom_icon_stopwatch = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_BOTTOM_ICON_STOPWATCH);
    stopwatch_layer = bitmap_layer_create(gbitmap_get_bounds(bottom_icon_stopwatch));
    bitmap_layer_set_bitmap(stopwatch_layer, bottom_icon_stopwatch);
    bitmap_layer_set_alignment(stopwatch_layer, GAlignCenter);
    layer_add_child(bottom_bar, bitmap_layer_get_layer(stopwatch_layer));

    countdown_text_layer = text_layer_create(GRect(0, COLUMN_COUNTDOWN_Y, 0, 30));
    text_layer_set_font(countdown_text_layer, fonts_get_system_font(COLUMN_FONT_COUNTDOWN));
    text_layer_set_background_color(countdown_text_layer, GColorClear);
    layer_add_child(bottom_bar, text_layer_get_layer(countdown_text_layer));
    gui_update_countdown("OO H 00 M");
}
#else
static void load_bottom_bar() {
    Layer *root_layer = window_get_root_layer(window);
    const int16_t width = layer_get_frame(root_layer).size.w - ACTION_BAR_WIDTH;
    const int16_t height = layer_get_frame(root_layer).size.h;

    bottom_icon_stopwatch = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_BOTTOM_ICON_STOPWATCH);
    const GRect stopwatch_bounds = gbitmap_get_bounds(bottom_icon_stopwatch);
    const int16_t stopwatch_width = stopwatch_bounds.size.w;
    const int16_t stopwatch_height = stopwatch_bounds.size.h;

    const int16_t bottom_bar_height = 27;
    bottom_bar = layer_create(GRect(0, height - bottom_bar_height - 3, width, bottom_bar_height));
    layer_add_child(root_layer, bottom_bar);

    stopwatch_layer = bitmap_layer_create(GRect(2, 6, stopwatch_width, stopwatch_height));
    bitmap_layer_set_bitmap(stopwatch_layer, bottom_icon_stopwatch);
    bitmap_layer_set_alignment(stopwatch_layer, GAlignCenter);
    layer_add_child(bottom_bar, bitmap_layer_get_layer(stopwatch_layer));

    countdown_label_layer = text_layer_create(GRect(17, 0, width - 14, bottom_bar_height));
    text_layer_set_font(countdown_label_layer, fonts_get_system_font(FONT_KEY_GOTHIC_14));
    text_layer_set_background_color(countdown_label_layer, GColorClear);
    text_layer_set_text(countdown_label_layer, "Est. time to 0 BAC:");
    text_layer_set_text_alignment(countdown_label_layer, GTextAlignmentCenter);
    layer_add_child(bottom_bar, text_layer_get_layer(countdown_label_layer)); 

    countdown_text_layer = text_layer_create(GRect(20, 9, width - 30, bottom_bar_height));
    text_layer_set_font(countdown_text_layer, fonts_get_system_font(FONT_KEY_GOTHIC_18));
    text_layer_set_background_color(countdown_text_layer, GColorClear);
    text_layer_set_text(countdown_text_layer, "OO H 00 M");
    text_layer_set_text_alignment(countdown_text_layer, GTextAlignmentCenter);
    layer_add_child(bottom_bar, text_layer_get_layer(countdown_text_layer)); 
}
#endif

static void unload_bottom_bar() {
    text_layer_destroy(countdown_label_layer);
    text_layer_destroy(countdown_text_layer);
    bitmap_layer_destroy(stopwatch_layer);
    layer_destroy(bottom_bar);
}

void window_load(Window *me) {
    load_action_bar();
    load_top_bar();
    load_body();
    load_bottom_bar();
    load_status_bar(); 
}

void window_unload(Window *window) {
    unload_action_bar();
    unload_top_bar();
    unload_body();
    unload_bottom_bar();
    unload_status_bar();
    gui_hide_alert();
}

void gui_update_ebac(char *ebac_text) {
    text_layer_set_text(body_text_layer, ebac_text);
}

void gui_update_countdown(char *countdown_text) {
    text_layer_set_text(countdown_text_layer, countdown_text);
#ifdef COLUMN_LAYOUT
    column_layout_bottom_bar();
#endif
}

void gui_update_drink_counter(char *drink_counter_text) {
#ifdef COLUMN_LAYOUT
    snprintf(drinks_header_text, sizeof(drinks_header_text), "Std. drinks: %s", drink_counter_text);
    text_layer_set_text(header_text_layer, drinks_header_text);
    column_layout_top_bar();
#else
    text_layer_set_text(drink_counter_text_layer, drink_counter_text);
#endif
}

void gui_update_alcohol_effects(const char *alcohol_effects_text) {
    text_layer_set_text(effects_text_layer, alcohol_effects_text);
}

void gui_setup_buttons(ClickConfigProvider click_config) {
    action_bar_layer_set_icon(action_bar, BUTTON_ID_UP, action_icon_plus);
    action_bar_layer_set_icon(action_bar, BUTTON_ID_DOWN, action_icon_minus);
    action_bar_layer_set_click_config_provider(action_bar, click_config);
}

void gui_disable_buttons(void) {
    action_bar_layer_set_icon(action_bar, BUTTON_ID_UP, NULL);
    action_bar_layer_set_icon(action_bar, BUTTON_ID_DOWN, NULL);
    action_bar_layer_set_click_config_provider(action_bar, NULL);
}

void gui_show_alert() {
    alert_show(window, "Alert", "Please configure SoberUp settings on your phone.", 0);
}

void gui_hide_alert() {
    alert_cancel();
}

void gui_init() {
    window = window_create();
    window_set_window_handlers(window, (WindowHandlers) {
            .load = window_load,
            .unload = window_unload,
            });

    window_stack_push(window, true /* Animated */);
}

void gui_destroy() {
    window_destroy(window);

    gbitmap_destroy(bottom_icon_stopwatch);
}