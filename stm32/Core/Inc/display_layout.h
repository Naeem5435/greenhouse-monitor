/*
 * display_layout.h - positions and colours for the 240 x 320 screen.
 * tools/draw_screen.py reads this file to draw the preview image, so the
 * preview and the firmware use the same numbers. Keep one #define per line.
 *
 * Fonts (from ST's BSP): Font24 is 17 x 24 px per character,
 * Font16 is 11 x 16, Font12 is 7 x 12.
 */
#ifndef DISPLAY_LAYOUT_H
#define DISPLAY_LAYOUT_H

/* colours, 0xAARRGGBB */
#define COL_BG          0xFF0B1626u   /* navy background */
#define COL_PANEL       0xFF14263Du   /* header bar */
#define COL_TEXT        0xFFFFFFFFu
#define COL_MUTED       0xFF8EA2B7u   /* labels, old values */
#define COL_LINE        0xFF2A3D55u   /* divider, bar outline */
#define COL_ACCENT      0xFF2CC4DAu   /* moisture bar */
#define COL_WARN        0xFFF5C518u   /* dry soil, waiting */
#define COL_ON          0xFF34C46Au   /* relay on */
#define COL_OFF         0xFF34465Cu   /* relay off */
#define COL_BAD         0xFFE5484Du   /* no data */

/* header */
#define HDR_H           36
#define TITLE_X         10
#define TITLE_Y         10
#define DOT_X           222
#define DOT_Y           18
#define DOT_R           6

/* upper part: temperature and humidity */
#define TEMP_LABEL_X    12
#define TEMP_LABEL_Y    46
#define TEMP_X          12
#define TEMP_Y          62
#define HUM_LABEL_X     140
#define HUM_LABEL_Y     46
#define HUM_X           140
#define HUM_Y           62

/* soil moisture and light */
#define MOIST_LABEL_X   12
#define MOIST_LABEL_Y   96
#define MOIST_X         12
#define MOIST_Y         112
#define LIGHT_LABEL_X   140
#define LIGHT_LABEL_Y   96
#define LIGHT_X         140
#define LIGHT_Y         112
#define BAR_X           12
#define BAR_Y           144
#define BAR_W           216
#define BAR_H           12
#define MOIST_DRY_PCT   30    /* bar turns amber below this */

#define DIVIDER_Y       170

/* lower part: P, B and F rows */
#define ROW_Y0          180
#define ROW_STEP        42
#define ROW_BOX_X       12
#define ROW_BOX_SIZE    30
#define ROW_TEXT_X      54
#define ROW_NAME_X      176

/* footer */
#define FOOT_X          8
#define FOOT_Y          304

#endif
