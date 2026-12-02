// Procedural music: 64 bars @ 140 BPM, F minor.
//   bars  0-15  intro: pads, soft 2-step creeping in
//   bars 16-31  UK garage: 2-step kicks, shuffled hats, organ stabs, chops, plucks, sub
//   bars 32-47  dubstep drop: half-time snare, wobble bass (after a one-beat silence)
//   bars 48-63  garage + dubstep combined, outro
#define SR 44100
#define BPM 140.0
#define BEAT (60.0 / BPM)
#define STEP (BEAT / 4.0)
#define BAR (BEAT * 4.0)
#define NBARS 64
#define SECLEN (16 * BAR)
#define SONGLEN (NBARS * BAR)

// ---- patterns shared by audio and visuals ----
static int kick_at(int bar, int st) {
    if (bar >= NBARS) return 0;
    int sec = bar / 16, b = bar % 16;
    switch (sec) {
    case 0: if (b < 4) return 0; if (b < 8) return st == 0 && (b & 1) == 0; return st == 0 || st == 10;
    case 3: if (b >= 14) return 0; return st == 0 || st == 10;
    default: return st == 0 || st == 10;
    }
}
static int snare_at(int bar, int st) {
    if (bar >= NBARS) return 0;
    int sec = bar / 16, b = bar % 16;
    switch (sec) {
    case 0: return b >= 12 && st == 12;
    case 1: return st == 4 || st == 12;
    case 2: return st == 8;
    default: return b < 14 && st == 8;
    }
}
static double wob_rate_c(int bar) { static const double r[8] = { .5, .5, 1, 1, .5, 1, 1.5, 2 }; return r[bar & 7]; }
static float wob_lfo(double t) {
    int bar = (int)(t / BAR);
    double bib = (t - bar * BAR) / BEAT;
    return 0.5f - 0.5f * cosf((float)(6.28318530718 * wob_rate_c(bar) * bib));
}
static int wob_active(int bar) { int sec = bar / 16, b = bar % 16; return sec == 2 || (sec == 3 && b < 14); }

// ---- synthesis ----
static float *g_drums, *g_duck, *g_verb;
static int g_n;
static unsigned g_seed = 1;
static int g_kicks[4096], g_nk;
static float frand(void) { g_seed = g_seed * 1664525u + 1013904223u; return (float)(g_seed >> 8) / 8388608.0f - 1.0f; }
#define ADD(b, i, v) do { int _i = (i); if (_i >= 0 && _i < g_n) (b)[_i] += (v); } while (0)
static float mtof(int m) { return 440.0f * powf(2.0f, (m - 69) / 12.0f); }
#define TWO_PI 6.28318530718

static void s_kick(int s, float v) {
    int len = SR / 2; double ph = 0;
    for (int i = 0; i < len; i++) {
        float t = (float)i / SR, f = 44.f + 150.f * expf(-t * 42.f);
        ph += TWO_PI * f / SR;
        float x = sinf((float)ph) * expf(-t * 7.f) + 0.25f * frand() * expf(-t * 500.f);
        ADD(g_drums, s + i, 0.95f * v * tanhf(x * 1.6f));
    }
}
static void s_snare(int s, float v, int heavy) {
    int len = (int)(0.5 * SR); float prev = 0;
    for (int i = 0; i < len; i++) {
        float t = (float)i / SR, n = frand(), hp = n - prev * .6f; prev = n;
        float body = sinf(6.28318f * (heavy ? 170.f : 200.f) * t) * expf(-t * (heavy ? 16.f : 24.f));
        float x = hp * expf(-t * (heavy ? 11.f : 20.f)) * .7f + body * .7f;
        ADD(g_drums, s + i, .7f * v * x); ADD(g_verb, s + i, .4f * v * x);
    }
}
static void s_clap(int s, float v) {
    int len = (int)(.3 * SR); float prev = 0;
    for (int i = 0; i < len; i++) {
        float t = (float)i / SR, n = frand(), hp = n - prev * .5f; prev = n;
        float b = (fmodf(t, .011f) < .003f && t < .035f) ? 1.f : 0.f;
        float x = hp * (expf(-t * 16.f) * .5f + b * .6f);
        ADD(g_drums, s + i, .5f * v * x); ADD(g_verb, s + i, .35f * v * x);
    }
}
static void s_hat(int s, float v, float dec) {
    int len = (int)(SR * (dec > 50.f ? 0.08 : 0.35)); float prev = 0;
    for (int i = 0; i < len; i++) {
        float t = (float)i / SR, n = frand(), hp = n - prev; prev = n;
        ADD(g_drums, s + i, .28f * v * hp * expf(-t * dec));
    }
}
static void s_crash(int s, float v) {
    int len = (int)(2.2 * SR); float prev = 0;
    for (int i = 0; i < len; i++) {
        float t = (float)i / SR, n = frand(), hp = n - prev * .8f; prev = n;
        float x = hp * expf(-t * 2.4f) * .35f * v;
        ADD(g_drums, s + i, x); ADD(g_verb, s + i, x * .5f);
    }
}
static void s_boom(int s) {
    int len = (int)(1.4 * SR); double ph = 0;
    for (int i = 0; i < len; i++) {
        float t = (float)i / SR, f = 28.f + 90.f * expf(-t * 6.f);
        ph += TWO_PI * f / SR;
        ADD(g_drums, s + i, 1.1f * tanhf(1.4f * sinf((float)ph)) * expf(-t * 2.2f));
    }
}
static void s_riser(int s, int len) {
    float lp = 0; double ph = 0;
    for (int i = 0; i < len; i++) {
        float u = (float)i / len, n = frand();
        lp += (.02f + .6f * u * u) * (n - lp);
        ph += TWO_PI * (200.f + 1800.f * u * u) / SR;
        float x = lp * u * u * 1.6f + sinf((float)ph) * .12f * u;
        ADD(g_drums, s + i, .4f * x); ADD(g_verb, s + i, .25f * x);
    }
}
static void s_sub(int s, int len, float f, float v) {
    double ph = 0;
    for (int i = 0; i < len; i++) {
        float t = (float)i / SR, tr = (float)(len - i) / SR;
        float env = fminf(t / .006f, 1.f) * fminf(tr / .02f, 1.f);
        ph += TWO_PI * f / SR;
        ADD(g_duck, s + i, v * env * tanhf(sinf((float)ph) * 1.8f) * .8f);
    }
}
// Drop bass: a pure sine sub, nothing above ~90 Hz (roots are 17-26 Hz; the pitch dive peaks at 1.6x).
// The wobble LFO moves its level and nudges its pitch; there is no distortion, folding or filtering.
static void s_wobble(int s, int len, float f, float v) {
    double ph = 0;
    for (int i = 0; i < len; i++) {
        float t = (float)i / SR, tr = (float)(len - i) / SR;
        float env = fminf(t / .012f, 1.f) * fminf(tr / .03f, 1.f);
        float lfo = wob_lfo((double)(s + i) / SR);
        float ff = f * (1.f + .6f * expf(-t * 14.f) + .25f * lfo);   // dive into the note + pitch wobble
        ph += TWO_PI * ff / SR;
        ADD(g_duck, s + i, v * env * (.45f + .55f * lfo) * sinf((float)ph) * 1.1f);
    }
}
static const int CH_ROOT[4] = { 29, 25, 32, 27 };  // F1 Db1 Ab1 Eb1
static const int CH_TONES[4][4] = { { 0, 3, 7, 10 }, { 0, 4, 7, 11 }, { 0, 4, 7, 11 }, { 0, 4, 7, 14 } };

static void s_stab(int s, int chord, float v) {
    int len = (int)(.3 * SR);
    for (int k = 0; k < 4; k++) {
        float f = mtof(CH_ROOT[chord] + 24 + CH_TONES[chord][k]); double p = 0; float lp = 0;
        for (int i = 0; i < len; i++) {
            float t = (float)i / SR;
            p += f / SR; p -= floor(p);
            float x = (float)(2 * p - 1) * .6f + (p < .5 ? .4f : -.4f);
            lp += (.12f + .25f * expf(-t * 20.f)) * (x - lp);
            float e = fminf(t / .003f, 1.f) * expf(-t * 10.f);
            ADD(g_duck, s + i, v * .09f * lp * e); ADD(g_verb, s + i, v * .05f * lp * e);
        }
    }
}
static void s_pad(int s, int len, int chord, float v) {
    for (int k = 0; k < 4; k++) {
        float f = mtof(CH_ROOT[chord] + 24 + CH_TONES[chord][k]);
        double ph[3] = { 0, 0, 0 }; static const double dt[3] = { 1.0, 1.006, .994 }; float lp = 0;
        for (int i = 0; i < len; i++) {
            float t = (float)i / SR, tr = (float)(len - i) / SR, sum = 0;
            for (int j = 0; j < 3; j++) { ph[j] += f * dt[j] / SR; ph[j] -= floor(ph[j]); sum += (float)(2 * ph[j] - 1); }
            lp += .04f * (sum - lp);
            float env = fminf(t / 1.2f, 1.f) * fminf(tr / 1.5f, 1.f);
            ADD(g_duck, s + i, v * .05f * lp * env); ADD(g_verb, s + i, v * .03f * lp * env);
        }
    }
}
static void s_pluck(int s, float f, float v) {
    int len = (int)(.35 * SR); double ph = 0;
    for (int i = 0; i < len; i++) {
        float t = (float)i / SR; ph += TWO_PI * f / SR;
        float x = (sinf((float)ph) + .4f * sinf(2.f * (float)ph) + .15f * sinf(3.f * (float)ph)) * expf(-t * 9.f);
        ADD(g_duck, s + i, v * .16f * x); ADD(g_verb, s + i, v * .1f * x);
    }
}
static void s_chop(int s, float f, float v) {
    int len = (int)(.22 * SR); double p = 0; float l1 = 0, b1 = 0, l2 = 0, b2 = 0;
    float F1 = 2.f * sinf(3.14159f * 650.f / SR), F2 = 2.f * sinf(3.14159f * 1150.f / SR);
    for (int i = 0; i < len; i++) {
        float t = (float)i / SR;
        p += f * (1.f + .004f * sinf(t * 40.f)) / SR; p -= floor(p);
        float in = (float)(2 * p - 1);
        float h1 = in - l1 - .12f * b1; b1 += F1 * h1; l1 += F1 * b1;
        float h2 = in - l2 - .12f * b2; b2 += F2 * h2; l2 += F2 * b2;
        float x = (b1 * .8f + b2 * .6f) * .25f * fminf(t / .01f, 1.f) * expf(-t * 8.f);
        ADD(g_duck, s + i, v * .5f * x); ADD(g_verb, s + i, v * .5f * x);
    }
}

static short *make_song(int *outSamples) {
    g_n = (int)(SONGLEN * SR) + SR;
    g_drums = (float *)calloc(g_n, sizeof(float));
    g_duck = (float *)calloc(g_n, sizeof(float));
    g_verb = (float *)calloc(g_n, sizeof(float));
    float *out = (float *)calloc(g_n, sizeof(float));
    short *pcm = (short *)malloc(g_n * sizeof(short));
    if (!g_drums || !g_duck || !g_verb || !out || !pcm) return NULL;
    g_seed = 1; g_nk = 0;

    for (int bar = 0; bar < NBARS; bar++) {
        int sec = bar / 16, b = bar % 16, chord = (bar / 4) & 3;
        double t0 = bar * BAR; int sb = (int)(t0 * SR);
        int stp = (int)(STEP * SR);
        if (bar % 4 == 0) s_pad(sb, (int)(4 * BAR * SR), chord, sec == 0 ? 1.f : sec == 1 ? .8f : sec == 2 ? .5f : .9f);
        if (b == 0 && bar > 0 && bar != 32) s_crash(sb, .7f);
        if (bar == 32) { s_crash(sb, 1.f); s_boom(sb); }
        if (b == 14 && sec < 3) s_riser(sb, (int)(2 * BAR * SR));
        int rm = CH_ROOT[chord];
        if ((sec == 0 && b >= 8) || sec == 1) {
            float f = mtof(rm + 12);
            s_sub(sb, 6 * stp, f, .9f); s_sub(sb + 10 * stp, 4 * stp, f, .8f);
        }
        if (wob_active(bar)) {
            float f = mtof(rm - 12);                      // 21.8 / 17.3 / 26.0 / 19.4 Hz
            s_wobble(sb, 10 * stp, f, 1.f);
            s_wobble(sb + 10 * stp, 6 * stp, (b & 1) ? f * 1.1225f : f, 1.f);
        }
        for (int st = 0; st < 16; st++) {
            double ts = t0 + st * STEP; int s = (int)(ts * SR);
            if (kick_at(bar, st)) { s_kick(s, 1.f); if (g_nk < 4096) g_kicks[g_nk++] = s; }
            if (snare_at(bar, st)) { if (sec >= 2) s_snare(s, 1.f, 1); else { s_clap(s, .8f); s_snare(s, .5f, 0); } }
            int sh = (int)((ts + ((st & 1) ? STEP * .2 : 0.)) * SR);
            float hv = 0.f, dec = 110.f;
            if (sec == 0 && b >= 8) hv = (st % 2 == 0) ? .5f : 0.f;
            else if (sec == 1 || (sec == 3 && b < 14)) { hv = (st % 4 == 2) ? .9f : (st & 1) ? .45f : .6f; if (st == 6) { dec = 18.f; hv = .8f; } }
            else if (sec == 2) hv = (st == 4 || st == 12) ? .6f : (st & 1) ? .3f : 0.f;
            if (hv > 0.f) s_hat(sh, hv, dec);
            if ((((sec == 1) || (sec == 3 && b < 14)) && (st == 3 || st == 6 || st == 10 || st == 13)) || (sec == 0 && b >= 8 && (st == 3 || st == 10)))
                s_stab(s, chord, sec == 0 ? .5f : 1.f);
            if (((sec == 1 && b >= 4) || (sec == 3 && b < 14)) && (st == 0 || st == 3 || st == 6 || st == 8 || st == 11 || st == 14))
                s_pluck(s, mtof(rm + 36 + CH_TONES[chord][(st / 2 + bar) & 3]), 1.f);
            if (((sec == 1 && b >= 8) || (sec == 3 && b < 14)) && (st == 6 || st == 11))
                s_chop(s, mtof(rm + 36 + CH_TONES[chord][st == 6 ? 1 : 2]), 1.f);
        }
    }

    // reverb on the send bus (in place), then mix with kick-sidechained music bus
    {
        static const int cd[6] = { 1557, 1617, 1491, 1422, 1277, 1356 };
        static float cb[6][1700], ds[6], ap[2][600]; int ci[6] = { 0 }, ai[2] = { 0 };
        static const int ad[2] = { 556, 441 };
        for (int i = 0; i < g_n; i++) {
            float in = g_verb[i], y = 0;
            for (int k = 0; k < 6; k++) {
                float o = cb[k][ci[k]]; ds[k] = o * .7f + ds[k] * .3f;
                cb[k][ci[k]] = in + ds[k] * .84f; if (++ci[k] >= cd[k]) ci[k] = 0; y += o;
            }
            y *= .25f;
            for (int a = 0; a < 2; a++) { float v = ap[a][ai[a]]; float o = -y + v; ap[a][ai[a]] = y + v * .5f; if (++ai[a] >= ad[a]) ai[a] = 0; y = o; }
            g_verb[i] = y;
        }
    }
    int kp = 0; float peak = 1e-6f;
    for (int i = 0; i < g_n; i++) {
        while (kp + 1 < g_nk && g_kicks[kp + 1] <= i) kp++;
        float dg = 1.f;
        if (g_nk && g_kicks[kp] <= i) dg = 1.f - .8f * expf(-(float)(i - g_kicks[kp]) / SR * 10.f);
        out[i] = g_drums[i] + dg * g_duck[i] + g_verb[i] * .5f;
    }
    // one-beat silence before the drop
    int dropS = (int)(2 * SECLEN * SR), cutS = dropS - (int)(BEAT * SR);
    for (int i = cutS; i < dropS && i < g_n; i++) { float r = (float)(i - cutS) / (.004f * SR); out[i] *= r < 1.f ? 1.f - r : 0.f; }
    for (int i = 0; i < g_n; i++) peak = fmaxf(peak, fabsf(out[i]));
    float gain = 1.25f / peak;
    int endS = (int)(SONGLEN * SR);
    for (int i = 0; i < g_n; i++) {
        float x = tanhf(out[i] * gain * 1.2f) * .97f;
        float tl = (float)(endS - i) / SR;
        if (tl < 3.f) x *= tl < 0.f ? 0.f : tl / 3.f;
        pcm[i] = (short)(x * 32000.f);
    }
    free(g_drums); free(g_duck); free(g_verb); free(out);
    *outSamples = g_n;
    return pcm;
}
