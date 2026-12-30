/* The library's calls around the signal: weights from memory, how an over
 * ended, whose callsign it is, two receivers side by side, and clicks that
 * are no signal.
 * usage: api_test WEIGHTS speech16k.raw(f32) */
#include "mondrian.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static float speech[16000 * 10], air[2][8000 * 24], got[3][16000 * 26];
static int bad;
static void expect(int ok, const char *what) { printf("%s  %s\n", ok ? "ok  " : "FAIL", what); bad += !ok; }

/* One over of `sec` seconds; the end marker is left out when `cut`. */
static int over(mondrian_t *m, const char *call, int sec, int cut, long ns, float *out) {
    int n = 0;
    mondrian_tx_set_id(m, call, "FN31");
    mondrian_tx_reset(m);
    for (long i = 0; i < 16000L * sec; i += 160) n += mondrian_tx(m, speech + i % (ns - 160), 160, out + n);
    return n + (cut ? 0 : mondrian_tx_end(m, out + n));
}

int main(int argc, char **argv) {
    if (argc < 3) return 1;
    FILE *f = fopen(argv[1], "rb");
    if (!f) return 1;
    fseek(f, 0, SEEK_END);
    size_t size = (size_t)ftell(f);
    rewind(f);
    unsigned char *w = malloc(size);
    if (!w || fread(w, 1, size, f) != size) return 1;
    fclose(f);
    if (!(f = fopen(argv[2], "rb"))) return 1;
    long ns = (long)fread(speech, sizeof(float), 16000 * 10, f);
    fclose(f);

    mondrian_t *a = mondrian_open(argv[1]), *b = mondrian_open_memory(w, size);
    expect(a && b, "weights open from a file and from memory");
    expect(!mondrian_open_memory(w, size - 1) && !mondrian_open_memory(w, 20) && !mondrian_open_memory(w, 0), "weights cut short are refused");
    free(w);
    if (!a || !b) return 1;

    /* a: an over with its end marker. b: one cut off, with another station's straight after it. */
    static float out[MONDRIAN_RX_MAX_OUT(80)];
    memset(air, 0, sizeof air);
    int na = 4000 + over(a, "W1AW", 7, 0, ns, air[0] + 4000);
    int cut = 4000 + over(b, "K1ABC", 7, 1, ns, air[1] + 4000), nb = cut + over(b, "N0XYZ", 7, 0, ns, air[1] + cut);
    const int end = 8000 * 24;
    mondrian_status_t s;
    int g[3] = {0}, ended = 0, call_a = 0, first = 0, wrong = 0, second = 0;
    for (int i = 0; i < end; i += 80) {       /* a alone */
        int k = mondrian_rx(a, air[0] + i, 80, out);
        memcpy(got[0] + g[0], out, sizeof(float) * (size_t)k); g[0] += k;
    }
    expect(mondrian_rx_ended(a) == 1, "an over with its end marker ended");
    int times = mondrian_rx_id_times(a);
    mondrian_rx_reset(a);
    expect(mondrian_rx_ended(a) == 0, "a reset forgets it");
    expect(times >= 2 && mondrian_rx_id_times(a) == 0, "a callsign read again and again is counted, until a reset");
    for (int i = 0; i < end; i += 80) {       /* and with b between its calls */
        int k = mondrian_rx(a, air[0] + i, 80, out);
        memcpy(got[1] + g[1], out, sizeof(float) * (size_t)k); g[1] += k;
        mondrian_rx_status(a, &s);
        call_a |= !strcmp(s.callsign, "W1AW");
        if (s.sync && mondrian_rx_ended(a)) ended = 1;
        g[2] += mondrian_rx(b, air[1] + i, 80, out);
        mondrian_rx_status(b, &s);
        if (i < cut) first |= !strcmp(s.callsign, "K1ABC");
        else if (i > cut + 12000) { wrong |= !strcmp(s.callsign, "K1ABC"); second |= !strcmp(s.callsign, "N0XYZ"); }
    }
    expect(!ended, "an over does not count as ended while it lasts");
    expect(g[0] == g[1] && g[0] > 16000 * 6 && !memcmp(got[0], got[1], sizeof(float) * (size_t)g[0]), "a second receiver changes nothing in the first");
    expect(call_a && first, "both callsigns are read");
    expect(!wrong && second, "an over that follows a cut-off one is not put on its station");
    mondrian_rx_reset(b);
    for (int i = 0; i < cut; i += 80) mondrian_rx(b, air[1] + i, 80, out);
    memset(air[1], 0, sizeof air[1]);
    for (int i = 0; i < 8000 * 4; i += 80) mondrian_rx(b, air[1] + i, 80, out);
    mondrian_rx_status(b, &s);
    expect(!s.sync && !mondrian_rx_ended(b), "an over cut off did not end");

    /* Clicks of noise, 10 ms every 0.3 s: silence between them makes any match stand out. */
    float heard = 0;
    for (unsigned t = 1; t <= 10; t++) {
        unsigned rnd = t;
        mondrian_rx_reset(b);
        for (int i = 0; i < 8000 * 6; i += 80) {
            float x[80] = {0};
            for (int k = 0; k < 80 && i % 2400 == 0; k++) {
                rnd = (rnd * 1664525u + 1013904223u) & 0xffffffffu;
                x[k] = 0.3f * ((float)(rnd >> 8) / 8388608.0f - 1.0f);
            }
            heard += (float)mondrian_rx(b, x, 80, out) / 16000.0f;
        }
    }
    printf("      %.1f s of speech from 60 s of clicks\n", heard);
    expect(heard < 6.0f, "clicks of noise are not taken for a signal");
    (void)na; (void)nb;
    mondrian_close(a); mondrian_close(b);
    puts(bad ? "FAIL" : "PASS");
    return bad != 0;
}
