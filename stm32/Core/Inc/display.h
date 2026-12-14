/*
 * display.h - draws the greenhouse readings on the board's 2.4" screen.
 */
#ifndef DISPLAY_H
#define DISPLAY_H

#include <stdint.h>
#include "link_parser.h"

/* Start the screen and draw the parts that never change. Returns 0 on success. */
int display_init(void);

/* Draw a reading. stale = 1 greys the values out (no recent data). */
void display_show(const gh_frame_t *f, int stale);

/* Bottom line and the dot in the header.
 * have_data: 0 until the first frame arrives. age_ms: time since the last one. */
void display_status(int have_data, int stale, uint32_t age_ms,
                    uint32_t good, uint32_t bad);

#endif
