/*
 * Tests for the frame parser, run on a PC:
 *   gcc -std=c99 -Wall -Wextra -I stm32/Core/Inc tests/test_link_parser.c stm32/Core/Src/link_parser.c -o test_link_parser
 */
#include "link_parser.h"

#include <stdio.h>
#include <string.h>

static int failures, checks;

#define CHECK(cond) do { checks++; if (!(cond)) { failures++; \
    printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

/* Feed a whole string; return how many frames came out, keep the last one. */
static int feed(gh_parser_t *p, const char *s, gh_frame_t *last)
{
    int frames = 0;
    while (*s)
        frames += gh_parser_feed(p, (uint8_t)*s++, last);
    return frames;
}

static int parse(const char *body, gh_frame_t *f)
{
    return gh_parse_frame(body, (uint32_t)strlen(body), f);
}

int main(void)
{
    gh_parser_t p;
    gh_frame_t f;

    /* full frame with checksum */
    gh_parser_init(&p);
    CHECK(feed(&p, "$GH,T=27.5,H=55,S=62,D=0,P=1,F=0,B=1*5B#\r\n", &f) == 1);
    CHECK(f.temp_x10 == 275 && f.humidity == 55 && f.moisture == 62);
    CHECK(f.dark == 0 && f.pump == 1 && f.fan == 0 && f.bulb == 1);
    CHECK(f.valid == (GH_HAS_TEMP | GH_HAS_HUM | GH_HAS_MOIST | GH_HAS_LIGHT));
    CHECK(p.good == 1 && p.bad == 0);

    /* second example, other values */
    CHECK(feed(&p, "$GH,T=24.0,H=61,S=58,D=1,P=0,F=0,B=1*53#", &f) == 1);
    CHECK(f.temp_x10 == 240 && f.dark == 1 && f.pump == 0 && f.bulb == 1);

    /* wrong checksum is rejected and counted */
    CHECK(feed(&p, "$GH,T=27.5,H=55,S=62,D=0,P=1,F=0,B=1*5C#", &f) == 0);
    CHECK(p.bad == 1);

    /* one changed character with the old checksum is rejected */
    CHECK(feed(&p, "$GH,T=27.5,H=56,S=62,D=0,P=1,F=0,B=1*5B#", &f) == 0);

    /* no checksum is allowed */
    CHECK(parse("GH,T=27.5,H=55,S=62,D=0,P=1,F=0,B=1", &f) == 0);

    /* the old sketch's frame: states only */
    gh_parser_init(&p);
    CHECK(feed(&p, "UART->STM32: $ACT,P=1,F=0,B=1#", &f) == 1);
    CHECK(f.pump == 1 && f.fan == 0 && f.bulb == 1 && f.valid == 0);

    /* failed DHT11 read: T and H sent as "-" */
    CHECK(parse("GH,T=-,H=-,S=40,D=1,P=0,F=0,B=1", &f) == 0);
    CHECK((f.valid & GH_HAS_TEMP) == 0 && (f.valid & GH_HAS_HUM) == 0);
    CHECK((f.valid & GH_HAS_MOIST) && f.moisture == 40);

    /* negative and long decimals */
    CHECK(parse("GH,T=-3.25,P=0,F=0,B=0", &f) == 0 && f.temp_x10 == -32);
    CHECK(parse("GH,T=-0.5,P=0,F=0,B=0", &f) == 0 && f.temp_x10 == -5);
    CHECK(parse("GH,H=55.0,P=0,F=0,B=0", &f) == 0 && f.humidity == 55);

    /* every frame must carry all three states */
    CHECK(parse("GH,T=20.0,P=1,F=0", &f) != 0);
    CHECK(parse("ACT,P=1,F=0,B=-", &f) != 0);

    /* out of range or malformed values */
    CHECK(parse("GH,H=101,P=0,F=0,B=0", &f) != 0);
    CHECK(parse("GH,S=-1,P=0,F=0,B=0", &f) != 0);
    CHECK(parse("GH,T=99.0,P=0,F=0,B=0", &f) != 0);
    CHECK(parse("GH,P=2,F=0,B=0", &f) != 0);
    CHECK(parse("GH,T=2x,P=0,F=0,B=0", &f) != 0);
    CHECK(parse("GH,T=.5,P=0,F=0,B=0", &f) != 0);
    CHECK(parse("GH,T=5.,P=0,F=0,B=0", &f) != 0);
    CHECK(parse("GH,T=,P=0,F=0,B=0", &f) != 0);
    CHECK(parse("GH,P=1,F=0,B=0,", &f) != 0);
    CHECK(parse("XX,P=1,F=0,B=0", &f) != 0);
    CHECK(parse("", &f) != 0);
    CHECK(parse("GH,P=1,F=0,B=0*5", &f) != 0);
    CHECK(parse("GH,P=1,F=0,B=0*ZZ", &f) != 0);

    /* unknown fields from a newer sketch are ignored */
    CHECK(parse("GH,X=12,P=1,F=1,B=0", &f) == 0 && f.fan == 1);

    /* a frame cut off by a new '$' is dropped, the next one still works */
    gh_parser_init(&p);
    CHECK(feed(&p, "$GH,T=27.5,H=5$ACT,P=0,F=1,B=0#", &f) == 1);
    CHECK(f.fan == 1 && p.bad == 1 && p.good == 1);

    /* noise and control characters inside a frame */
    gh_parser_init(&p);
    CHECK(feed(&p, "$ACT,P=1\x01,F=0,B=0#", &f) == 0 && p.bad == 1);
    CHECK(feed(&p, "garbage#without start", &f) == 0);
    CHECK(feed(&p, "$ACT,P=0,F=0,B=0#", &f) == 1);

    /* a frame longer than the buffer is dropped */
    {
        char longf[200] = "$GH";
        int i;
        for (i = 0; i < 30; i++)
            strcat(longf, ",X=1");
        strcat(longf, ",P=1,F=0,B=0#");
        gh_parser_init(&p);
        CHECK(feed(&p, longf, &f) == 0 && p.bad == 1);
        CHECK(feed(&p, "$ACT,P=1,F=1,B=1#", &f) == 1);
    }

    printf("%d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
