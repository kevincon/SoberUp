/*********************************************************************/
/* Simple alert mechanism for Pebble apps                            */
/* Author: Chris Lewis                                               */
/* Modified: 21/02/14                                                */
/* Freely available to use with link to https://github.com/C-D-Lewis */
/*********************************************************************/

#include "alert.h"

//Library constants
#define MAX_ALERT_STRLEN_LENGTH 64	//For safety - largest string allowed in buffers

//Library buffers
static char alert_lib_title_buffer[32];
static char alert_lib_body_buffer[64];

//State
static bool alert_lib_is_visible;

//Library objects
static AppTimer *alert_lib_timer = NULL;
static TextLayer *alert_lib_title_layer, *alert_lib_body_layer;
static Layer *alert_lib_background_layer;

#if defined(PBL_ROUND) || defined(PBL_PLATFORM_EMERY) || defined(PBL_PLATFORM_FLINT)
#define ALERT_CENTERED
#endif

#ifdef ALERT_CENTERED
//On the newer displays, the alert is a box centered on the screen; on round ones, in the largest square that fits the circle
#ifdef PBL_PLATFORM_FLINT
#define ALERT_TITLE_FONT FONT_KEY_GOTHIC_18
#define ALERT_BODY_FONT FONT_KEY_GOTHIC_14
#define ALERT_TITLE_HEIGHT 26
#define ALERT_CENTERED_HEIGHT 96
//A little lower, so the box doesn't cover the drinks row on the small display
#define ALERT_CENTERED_OFFSET 8
#else
#define ALERT_TITLE_FONT FONT_KEY_GOTHIC_24
#define ALERT_BODY_FONT FONT_KEY_GOTHIC_18
#define ALERT_TITLE_HEIGHT 34
#define ALERT_CENTERED_HEIGHT 130
#endif
#ifndef ALERT_CENTERED_OFFSET
#define ALERT_CENTERED_OFFSET 0
#endif
#define ALERT_BORDER_INSET 5

static GRect alert_centered_frame(Window *window)
{
	const GRect bounds = layer_get_bounds(window_get_root_layer(window));
	const int16_t inset = PBL_IF_ROUND_ELSE(bounds.size.w * 15 / 100 + 1, 8);
	return GRect(inset, (bounds.size.h - ALERT_CENTERED_HEIGHT) / 2 + ALERT_CENTERED_OFFSET, bounds.size.w - inset * 2, ALERT_CENTERED_HEIGHT);
}
#endif

//Function prototypes
static int alert_strlen(const char *string);
static void alert_end(void *data);
static void alert_bg_update_proc(Layer *layer, GContext *ctx);

/*
 * Get length of a string
 *
 * Arguments:
 * const char *string: The string to measure
 *
 * Returns:
 * Length of the string
 */
static int alert_strlen(const char *string)
{
	int length = 0;
	for(int i = 0; i < MAX_ALERT_STRLEN_LENGTH; i++)
	{
		if(!string[i])
		{
			break;
		}
		else
		{
			length++;
		}
	}

	return length;
}

/*
 * Cancel an alert currently showing
 *
 * Arguments:
 * void *data: Nothing. A callback requirement
 */
static void alert_end(void *data)
{
	//Dissapear
	layer_remove_from_parent(alert_lib_background_layer);
	layer_remove_from_parent(text_layer_get_layer(alert_lib_title_layer));
	layer_remove_from_parent(text_layer_get_layer(alert_lib_body_layer));

	//Incase of repeat
	if (alert_lib_timer) {
		app_timer_cancel(alert_lib_timer);
		alert_lib_timer = NULL;
	}

	alert_lib_is_visible = false;
}

/*
 * Alert background drawing procedure
 *
 * Arguments:
 * Layer    *layer: The layer to draw to
 * GContext   *ctx: Graphics context provided by Pebble OS
 */
static void alert_bg_update_proc(Layer *layer, GContext *ctx)
{
	//Setup context
	graphics_context_set_fill_color(ctx, GColorWhite);
	graphics_context_set_stroke_color(ctx, GColorBlack);

#ifdef ALERT_CENTERED
	const GRect bounds = layer_get_bounds(layer);
	const GRect border = grect_inset(bounds, GEdgeInsets(ALERT_BORDER_INSET));
	graphics_fill_rect(ctx, bounds, 5, GCornersAll);
	graphics_draw_round_rect(ctx, border, 5);

	const int16_t line_y = border.origin.y + ALERT_TITLE_HEIGHT;
	graphics_draw_line(ctx, GPoint(border.origin.x, line_y), GPoint(border.origin.x + border.size.w - 1, line_y));
#else
	graphics_fill_rect(ctx, GRect(5, 5, 129, 132), 5, GCornersAll);
	graphics_draw_round_rect(ctx, GRect(10, 10, 114, 117), 5);

	GPoint start = GPoint(10, 35);
	GPoint finish = GPoint(123, 35);
	graphics_draw_line(ctx, start, finish);
#endif
}

/*
 * Create and show an alert 
 *
 * Arguments:
 * Window     *window: The parent window from the Pebble application
 * const char  *title: The alert title
 * const char   *body: The alert body message
 * const int duration: The duration until the message dissapears. Use alert_update to manage this.
 */
void alert_show(Window *window, const char *title, const char *body, const int duration)
{	
	//Prevent dereferencing on multiple spawns
	if(alert_lib_is_visible == false)
	{
#ifdef ALERT_CENTERED
		const GRect frame = alert_centered_frame(window);
		const int16_t content_x = frame.origin.x + ALERT_BORDER_INSET * 2;
		const int16_t content_w = frame.size.w - ALERT_BORDER_INSET * 4;
		const int16_t body_y = frame.origin.y + ALERT_BORDER_INSET + ALERT_TITLE_HEIGHT + 4;
		const GRect background_frame = frame;
		const GRect title_frame = GRect(content_x, frame.origin.y + ALERT_BORDER_INSET + 2, content_w, ALERT_TITLE_HEIGHT);
		const GRect body_frame = GRect(content_x, body_y, content_w, frame.origin.y + frame.size.h - ALERT_BORDER_INSET - body_y);
		const char *title_font = ALERT_TITLE_FONT;
		const char *body_font = ALERT_BODY_FONT;
		const GTextAlignment body_alignment = GTextAlignmentCenter;
#else
		const GRect background_frame = GRect(5, 5, 129, 132);
		const GRect title_frame = GRect(10, 15, 124, 30);
		const GRect body_frame = GRect(20, 40, 104, 112);
		const char *title_font = FONT_KEY_GOTHIC_18;
		const char *body_font = FONT_KEY_GOTHIC_14;
		const GTextAlignment body_alignment = GTextAlignmentLeft;
#endif

		//Show background
		alert_lib_background_layer = layer_create(background_frame);
		layer_set_update_proc(alert_lib_background_layer, alert_bg_update_proc);
		layer_add_child(window_get_root_layer(window), alert_lib_background_layer);

		//Show title
		alert_lib_title_layer = text_layer_create(title_frame);
		text_layer_set_text_color(alert_lib_title_layer, GColorBlack);
		text_layer_set_background_color(alert_lib_title_layer, GColorClear);
		text_layer_set_font(alert_lib_title_layer, fonts_get_system_font(title_font));
		text_layer_set_text_alignment(alert_lib_title_layer, GTextAlignmentCenter);
		layer_add_child(window_get_root_layer(window), text_layer_get_layer(alert_lib_title_layer));

		//Show body
		alert_lib_body_layer = text_layer_create(body_frame);
		text_layer_set_text_color(alert_lib_body_layer, GColorBlack);
		text_layer_set_font(alert_lib_body_layer, fonts_get_system_font(body_font));
		text_layer_set_background_color(alert_lib_body_layer, GColorClear);
		text_layer_set_text_alignment(alert_lib_body_layer, body_alignment);
		layer_add_child(window_get_root_layer(window), text_layer_get_layer(alert_lib_body_layer));

		//Set text
		snprintf(alert_lib_title_buffer, (alert_strlen(title) * sizeof(char) + 1), "%s", title);
		text_layer_set_text(alert_lib_title_layer, alert_lib_title_buffer);

		snprintf(alert_lib_body_buffer, (alert_strlen(body) * sizeof(char) + 1), "%s", body);
		text_layer_set_text(alert_lib_body_layer, alert_lib_body_buffer);

		//Register timer if applicable
		if (duration != 0) {
			alert_lib_timer = app_timer_register(duration, alert_end, NULL);
		}

		alert_lib_is_visible = true;
	}
}

/*
 * Update an existing alert with more details
 *
 * Arguments:
 * const char    *new_title: Updated alert title
 * const char     *new_body: Updated alert body message
 * const  int *new_duration: The new duration until the alert dissapears
 */
void alert_update(const char *new_title, const char *new_body, const int new_duration)
{
	if(alert_lib_is_visible == true)
	{
		//Set text
		snprintf(alert_lib_title_buffer, (alert_strlen(new_title) * sizeof(char) + 1), "%s", new_title);
		text_layer_set_text(alert_lib_title_layer, alert_lib_title_buffer);

		snprintf(alert_lib_body_buffer, (alert_strlen(new_body) * sizeof(char) + 1), "%s", new_body);
		text_layer_set_text(alert_lib_body_layer, alert_lib_body_buffer);

		//New duration
		app_timer_cancel(alert_lib_timer);
		alert_lib_timer = app_timer_register(new_duration, alert_end, NULL);
	}
}

/*
 * Cancel an existing alert. Convenience due to callback argument
 */
void alert_cancel()
{
	if(alert_lib_is_visible == true)
	{
		alert_end(NULL);	//NULL - signature requirement
	}
}

/*
 * Tell the parent app if the alert is currently visible
 *
 * Returns
 * bool: True if the alert is still visible
 */
bool alert_is_visible()
{
	return alert_lib_is_visible;
}
