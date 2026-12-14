/*
 * link_parser.c - reads the text frames the ESP8266 sends. See link_parser.h.
 */
#include "link_parser.h"

#include <string.h>

#define SEEN_P 0x01u
#define SEEN_F 0x02u
#define SEEN_B 0x04u

void gh_parser_init(gh_parser_t *p)
{
    memset(p, 0, sizeof *p);
}

int gh_parser_feed(gh_parser_t *p, uint8_t c, gh_frame_t *out)
{
    if (c == '$') {                 /* a new frame always starts here */
        if (p->in_frame)
            p->bad++;               /* the previous one never finished */
        p->in_frame = 1;
        p->len = 0;
        return 0;
    }
    if (!p->in_frame)
        return 0;                   /* noise or line endings between frames */

    if (c == '#') {
        p->in_frame = 0;
        if (gh_parse_frame(p->buf, p->len, out) == 0) {
            p->good++;
            return 1;
        }
        p->bad++;
        return 0;
    }
    if (c < 0x20u || c > 0x7Eu || p->len >= GH_MAX_FRAME) {
        p->in_frame = 0;            /* not text, or far too long: drop it */
        p->bad++;
        return 0;
    }
    p->buf[p->len++] = (char)c;
    return 0;
}

static int hex_digit(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

/* Decimal number with an optional sign and decimals, e.g. "27.5", "-3", "55".
 * Result is in tenths (27.5 -> 275); digits after the first decimal are dropped. */
static int parse_tenths(const char *s, uint32_t n, int32_t *out)
{
    uint32_t i = 0;
    int neg = 0, digits = 0;
    int32_t whole = 0, tenth = 0;

    if (i < n && (s[i] == '-' || s[i] == '+')) {
        neg = (s[i] == '-');
        i++;
    }
    while (i < n && s[i] >= '0' && s[i] <= '9') {
        if (++digits > 5)
            return -1;
        whole = whole * 10 + (s[i] - '0');
        i++;
    }
    if (digits == 0)
        return -1;
    if (i < n && s[i] == '.') {
        int decimals = 0;
        i++;
        while (i < n && s[i] >= '0' && s[i] <= '9') {
            if (decimals == 0)
                tenth = s[i] - '0';
            decimals++;
            i++;
        }
        if (decimals == 0)
            return -1;
    }
    if (i != n)
        return -1;
    *out = neg ? -(whole * 10 + tenth) : whole * 10 + tenth;
    return 0;
}

/* One "K=V" field. Returns 0 if it is well formed and in range. */
static int parse_field(const char *s, uint32_t n, gh_frame_t *f, uint8_t *seen)
{
    const char *v;
    uint32_t vn;
    int32_t x;

    if (n < 3 || s[1] != '=')
        return -1;
    v = s + 2;
    vn = n - 2;

    if (vn == 1 && v[0] == '-')     /* not measured */
        return (s[0] == 'P' || s[0] == 'F' || s[0] == 'B') ? -1 : 0;

    switch (s[0]) {
    case 'T':
        if (parse_tenths(v, vn, &x) || x < -400 || x > 850) return -1;
        f->temp_x10 = (int16_t)x;
        f->valid |= GH_HAS_TEMP;
        return 0;
    case 'H':
        if (parse_tenths(v, vn, &x) || x < 0 || x > 1000) return -1;
        f->humidity = (int16_t)(x / 10);
        f->valid |= GH_HAS_HUM;
        return 0;
    case 'S':
        if (parse_tenths(v, vn, &x) || x < 0 || x > 1000) return -1;
        f->moisture = (int16_t)(x / 10);
        f->valid |= GH_HAS_MOIST;
        return 0;
    case 'D': case 'P': case 'F': case 'B':
        if (parse_tenths(v, vn, &x) || (x != 0 && x != 10)) return -1;
        if (s[0] == 'D') { f->dark = (uint8_t)(x / 10); f->valid |= GH_HAS_LIGHT; }
        if (s[0] == 'P') { f->pump = (uint8_t)(x / 10); *seen |= SEEN_P; }
        if (s[0] == 'F') { f->fan  = (uint8_t)(x / 10); *seen |= SEEN_F; }
        if (s[0] == 'B') { f->bulb = (uint8_t)(x / 10); *seen |= SEEN_B; }
        return 0;
    default:
        return 0;                   /* unknown field from a newer sketch: ignore */
    }
}

int gh_parse_frame(const char *s, uint32_t len, gh_frame_t *out)
{
    gh_frame_t f;
    uint32_t body = len, i, start;
    uint8_t seen = 0;
    int first = 1;

    memset(&f, 0, sizeof f);

    /* optional "*HH" checksum at the end */
    for (i = 0; i < len; i++) {
        if (s[i] == '*') {
            int hi, lo;
            uint8_t sum = 0;
            uint32_t k;
            if (len != i + 3)
                return -1;
            hi = hex_digit(s[i + 1]);
            lo = hex_digit(s[i + 2]);
            if (hi < 0 || lo < 0)
                return -1;
            for (k = 0; k < i; k++)
                sum ^= (uint8_t)s[k];
            if (sum != (uint8_t)(hi * 16 + lo))
                return -1;
            body = i;
            break;
        }
    }

    /* comma-separated: type first, then K=V fields */
    start = 0;
    for (i = 0; i <= body; i++) {
        if (i < body && s[i] != ',')
            continue;
        if (first) {
            uint32_t n = i - start;
            if (!((n == 2 && memcmp(s, "GH", 2) == 0) ||
                  (n == 3 && memcmp(s, "ACT", 3) == 0)))
                return -1;
            first = 0;
        } else if (parse_field(s + start, i - start, &f, &seen)) {
            return -1;
        }
        start = i + 1;
    }

    if (seen != (SEEN_P | SEEN_F | SEEN_B))
        return -1;                  /* every frame must say what the relays do */

    *out = f;
    return 0;
}
