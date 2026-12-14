/*
 * display.c - the greenhouse screen, drawn with ST's BSP LCD driver for the
 * STM32F429I-DISC1 (240 x 320, portrait). Layout numbers: display_layout.h.
 *
 *   +------------------------------+
 *   | GREENHOUSE                 o |   o = green: data arriving, red: none
 *   | TEMPERATURE     HUMIDITY     |
 *   | 27.5 C          55 %         |
 *   | SOIL MOISTURE   LIGHT        |
 *   | 62 %            DARK         |
 *   | [==========          ]       |
 *   | ---------------------------- |
 *   | [#] P: ON        pump        |
 *   | [ ] B: OFF       bulb        |
 *   | [ ] F: OFF       fan         |
 *   | RX 120  ERR 0  1s ago        |
 *   +------------------------------+
 *
 * Text is always drawn padded to a fixed width with the background colour, so
 * a shorter new value fully covers the old one and nothing has to be cleared.
 */
#include "display.h"
#include "display_layout.h"
#include "stm32f429i_discovery_lcd.h"

#include <stdio.h>
#include <string.h>

static void text(uint16_t x, uint16_t y, sFONT *font, uint32_t fg, uint32_t bg,
                 const char *s, int width)
{
    char line[40];
    int n = (int)strlen(s);

    if (width > (int)sizeof line - 1)
        width = (int)sizeof line - 1;
    if (n > width)
        n = width;
    memcpy(line, s, (size_t)n);
    memset(line + n, ' ', (size_t)(width - n));
    line[width] = '\0';

    BSP_LCD_SetFont(font);
    BSP_LCD_SetTextColor(fg);
    BSP_LCD_SetBackColor(bg);
    BSP_LCD_DisplayStringAt(x, y, (uint8_t *)line, LEFT_MODE);
}

static void box(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint32_t color)
{
    BSP_LCD_SetTextColor(color);
    BSP_LCD_FillRect(x, y, w, h);
}

static void label(uint16_t x, uint16_t y, const char *s)
{
    text(x, y, &Font12, COL_MUTED, COL_BG, s, (int)strlen(s));
}

int display_init(void)
{
    if (BSP_LCD_Init() != LCD_OK)
        return -1;
    BSP_LCD_LayerDefaultInit(LCD_BACKGROUND_LAYER, LCD_FRAME_BUFFER);
    BSP_LCD_SelectLayer(LCD_BACKGROUND_LAYER);
    BSP_LCD_DisplayOn();
    BSP_LCD_Clear(COL_BG);

    box(0, 0, 240, HDR_H, COL_PANEL);
    text(TITLE_X, TITLE_Y, &Font16, COL_TEXT, COL_PANEL, "GREENHOUSE", 10);

    label(TEMP_LABEL_X, TEMP_LABEL_Y, "TEMPERATURE");
    label(HUM_LABEL_X, HUM_LABEL_Y, "HUMIDITY");
    label(MOIST_LABEL_X, MOIST_LABEL_Y, "SOIL MOISTURE");
    label(LIGHT_LABEL_X, LIGHT_LABEL_Y, "LIGHT");

    BSP_LCD_SetTextColor(COL_LINE);
    BSP_LCD_DrawRect(BAR_X, BAR_Y, BAR_W, BAR_H);
    BSP_LCD_DrawHLine(12, DIVIDER_Y, 216);

    label(ROW_NAME_X, ROW_Y0 + 0 * ROW_STEP + 10, "pump");
    label(ROW_NAME_X, ROW_Y0 + 1 * ROW_STEP + 10, "bulb");
    label(ROW_NAME_X, ROW_Y0 + 2 * ROW_STEP + 10, "fan");

    /* nothing received yet */
    {
        gh_frame_t none;
        memset(&none, 0, sizeof none);
        display_show(&none, 1);
    }
    display_status(0, 0, 0, 0, 0);
    return 0;
}

static void state_row(int row, char letter, uint8_t on, int stale)
{
    uint16_t y = (uint16_t)(ROW_Y0 + row * ROW_STEP);
    char s[8];

    box(ROW_BOX_X, y, ROW_BOX_SIZE, ROW_BOX_SIZE, on ? COL_ON : COL_OFF);
    snprintf(s, sizeof s, "%c: %s", letter, on ? "ON" : "OFF");
    text(ROW_TEXT_X, (uint16_t)(y + 3), &Font24, stale ? COL_MUTED : COL_TEXT, COL_BG, s, 6);
}

void display_show(const gh_frame_t *f, int stale)
{
    uint32_t fg = stale ? COL_MUTED : COL_TEXT;
    char s[16];

    if (f->valid & GH_HAS_TEMP) {
        int t = f->temp_x10 < 0 ? -f->temp_x10 : f->temp_x10;
        snprintf(s, sizeof s, "%s%d.%d C", f->temp_x10 < 0 ? "-" : "", t / 10, t % 10);
    } else {
        strcpy(s, "--.- C");
    }
    text(TEMP_X, TEMP_Y, &Font24, fg, COL_BG, s, 7);

    if (f->valid & GH_HAS_HUM)
        snprintf(s, sizeof s, "%d %%", f->humidity);
    else
        strcpy(s, "-- %");
    text(HUM_X, HUM_Y, &Font24, fg, COL_BG, s, 5);

    if (f->valid & GH_HAS_MOIST)
        snprintf(s, sizeof s, "%d %%", f->moisture);
    else
        strcpy(s, "-- %");
    text(MOIST_X, MOIST_Y, &Font24, fg, COL_BG, s, 5);

    text(LIGHT_X, LIGHT_Y, &Font24, fg, COL_BG,
         (f->valid & GH_HAS_LIGHT) ? (f->dark ? "DARK" : "LIGHT") : "--", 5);

    /* moisture bar: filled part, then the empty rest in background colour */
    {
        uint16_t inner = BAR_W - 4;
        uint16_t fill = 0;
        uint32_t col = COL_ACCENT;
        if (f->valid & GH_HAS_MOIST) {
            fill = (uint16_t)((uint32_t)inner * (uint32_t)f->moisture / 100u);
            if (f->moisture < MOIST_DRY_PCT)
                col = COL_WARN;
        }
        if (stale)
            col = COL_MUTED;
        if (fill)
            box(BAR_X + 2, BAR_Y + 2, fill, BAR_H - 4, col);
        if (fill < inner)
            box((uint16_t)(BAR_X + 2 + fill), BAR_Y + 2, (uint16_t)(inner - fill), BAR_H - 4, COL_BG);
    }

    state_row(0, 'P', f->pump, stale);
    state_row(1, 'B', f->bulb, stale);
    state_row(2, 'F', f->fan, stale);
}

void display_status(int have_data, int stale, uint32_t age_ms, uint32_t good, uint32_t bad)
{
    char s[40];
    uint32_t col;

    if (!have_data) {
        strcpy(s, "WAITING FOR ESP8266 ON PD2");
        col = COL_WARN;
    } else if (stale) {
        snprintf(s, sizeof s, "NO DATA FOR %lus - CHECK PD2", (unsigned long)(age_ms / 1000u));
        col = COL_BAD;
    } else {
        snprintf(s, sizeof s, "RX %lu  ERR %lu  %lus ago", (unsigned long)good,
                 (unsigned long)bad, (unsigned long)(age_ms / 1000u));
        col = COL_MUTED;
    }
    text(FOOT_X, FOOT_Y, &Font12, col, COL_BG, s, 32);

    BSP_LCD_SetTextColor(have_data && !stale ? COL_ON : (have_data ? COL_BAD : COL_WARN));
    BSP_LCD_FillCircle(DOT_X, DOT_Y, DOT_R);
}
