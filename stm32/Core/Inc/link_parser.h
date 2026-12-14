/*
 * link_parser.h - reads the text frames the ESP8266 sends over UART.
 *
 * Frame sent by the new ESP8266 sketch (every 2 s, 9600 baud):
 *
 *   $GH,T=27.5,H=55,S=62,D=0,P=1,F=0,B=1*5B#
 *
 *   T  temperature in C (one decimal)     H  humidity in %
 *   S  soil moisture in % (100 = wet)     D  1 when it is dark
 *   P  pump on/off   F  fan on/off   B  bulb on/off
 *   *5B  optional checksum: XOR of every character between '$' and '*', in hex
 *
 * A value the ESP8266 could not measure is sent as "-" (for example T=- after a
 * failed DHT11 read). The older sketch's frame, $ACT,P=1,F=0,B=1#, is still
 * accepted; it only carries the three on/off states.
 *
 * Plain C99 with no hardware access, so it can be tested on a PC.
 */
#ifndef LINK_PARSER_H
#define LINK_PARSER_H

#include <stdint.h>

#define GH_HAS_TEMP   0x01u
#define GH_HAS_HUM    0x02u
#define GH_HAS_MOIST  0x04u
#define GH_HAS_LIGHT  0x08u

#define GH_MAX_FRAME  80u   /* characters between '$' and '#' */

typedef struct {
    int16_t temp_x10;   /* temperature in tenths of a degree C */
    int16_t humidity;   /* % RH, 0..100 */
    int16_t moisture;   /* soil moisture %, 0 dry .. 100 wet */
    uint8_t dark;       /* 1 dark, 0 light */
    uint8_t pump;       /* 1 on, 0 off */
    uint8_t fan;
    uint8_t bulb;
    uint8_t valid;      /* GH_HAS_* bits for the measured values */
} gh_frame_t;

typedef struct {
    char     buf[GH_MAX_FRAME];
    uint8_t  len;
    uint8_t  in_frame;
    uint32_t good;      /* frames accepted */
    uint32_t bad;       /* frames rejected (bad checksum, garbage, too long) */
} gh_parser_t;

void gh_parser_init(gh_parser_t *p);

/* Feed one received byte. Returns 1 when a complete, valid frame has been
 * written to *out, otherwise 0. */
int gh_parser_feed(gh_parser_t *p, uint8_t c, gh_frame_t *out);

/* Parse the text between '$' and '#'. Returns 0 if valid. */
int gh_parse_frame(const char *s, uint32_t len, gh_frame_t *out);

#endif
