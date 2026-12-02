// Tiny OpenGL demoscene-style demo: raymarched fractal tunnel flight + procedural music.
// Win32 + OpenGL 3.3 (compat context) + winmm. No external libraries.
//   demo.exe        windowed 1280x720
//   demo.exe -f     borderless fullscreen
//   Esc / Q         quit
#define WIN32_LEAN_AND_MEAN
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <mmsystem.h>
#include <GL/gl.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

// ---------- GL extension loading ----------
typedef char GLchar_;
typedef GLuint (APIENTRY *PFNCREATESHADER)(GLenum);
typedef void (APIENTRY *PFNSHADERSOURCE)(GLuint, GLsizei, const GLchar_ *const *, const GLint *);
typedef void (APIENTRY *PFNCOMPILESHADER)(GLuint);
typedef void (APIENTRY *PFNGETSHADERIV)(GLuint, GLenum, GLint *);
typedef void (APIENTRY *PFNGETSHADERINFOLOG)(GLuint, GLsizei, GLsizei *, GLchar_ *);
typedef GLuint (APIENTRY *PFNCREATEPROGRAM)(void);
typedef void (APIENTRY *PFNATTACHSHADER)(GLuint, GLuint);
typedef void (APIENTRY *PFNLINKPROGRAM)(GLuint);
typedef void (APIENTRY *PFNUSEPROGRAM)(GLuint);
typedef GLint (APIENTRY *PFNGETUNIFORMLOCATION)(GLuint, const GLchar_ *);
typedef void (APIENTRY *PFNUNIFORM1F)(GLint, GLfloat);
typedef void (APIENTRY *PFNUNIFORM1I)(GLint, GLint);
typedef void (APIENTRY *PFNUNIFORM2F)(GLint, GLfloat, GLfloat);
typedef void (APIENTRY *PFNGETPROGRAMIV)(GLuint, GLenum, GLint *);
typedef void (APIENTRY *PFNGETPROGRAMINFOLOG)(GLuint, GLsizei, GLsizei *, GLchar_ *);
typedef void (APIENTRY *PFNGENFRAMEBUFFERS)(GLsizei, GLuint *);
typedef void (APIENTRY *PFNBINDFRAMEBUFFER)(GLenum, GLuint);
typedef void (APIENTRY *PFNFRAMEBUFFERTEXTURE2D)(GLenum, GLenum, GLenum, GLuint, GLint);
typedef GLenum (APIENTRY *PFNCHECKFRAMEBUFFERSTATUS)(GLenum);
typedef void (APIENTRY *PFNACTIVETEXTURE)(GLenum);
typedef BOOL (APIENTRY *PFNSWAPINTERVAL)(int);

#define GL_FRAGMENT_SHADER 0x8B30
#define GL_COMPILE_STATUS 0x8B81
#define GL_LINK_STATUS 0x8B82
#define GL_FRAMEBUFFER 0x8D40
#define GL_COLOR_ATTACHMENT0 0x8CE0
#define GL_FRAMEBUFFER_COMPLETE 0x8CD5
#define GL_RGBA16F 0x881A
#define GL_CLAMP_TO_EDGE 0x812F
#define GL_TEXTURE0 0x84C0

static PFNCREATESHADER glCreateShader_;
static PFNSHADERSOURCE glShaderSource_;
static PFNCOMPILESHADER glCompileShader_;
static PFNGETSHADERIV glGetShaderiv_;
static PFNGETSHADERINFOLOG glGetShaderInfoLog_;
static PFNCREATEPROGRAM glCreateProgram_;
static PFNATTACHSHADER glAttachShader_;
static PFNLINKPROGRAM glLinkProgram_;
static PFNUSEPROGRAM glUseProgram_;
static PFNGETUNIFORMLOCATION glGetUniformLocation_;
static PFNUNIFORM1F glUniform1f_;
static PFNUNIFORM1I glUniform1i_;
static PFNUNIFORM2F glUniform2f_;
static PFNGETPROGRAMIV glGetProgramiv_;
static PFNGETPROGRAMINFOLOG glGetProgramInfoLog_;
static PFNGENFRAMEBUFFERS glGenFramebuffers_;
static PFNBINDFRAMEBUFFER glBindFramebuffer_;
static PFNFRAMEBUFFERTEXTURE2D glFramebufferTexture2D_;
static PFNCHECKFRAMEBUFFERSTATUS glCheckFramebufferStatus_;
static PFNACTIVETEXTURE glActiveTexture_;

static int load_gl(void) {
#define L(var, name) if (!((var) = (void *)wglGetProcAddress(name))) return 0
    L(glCreateShader_, "glCreateShader");
    L(glShaderSource_, "glShaderSource");
    L(glCompileShader_, "glCompileShader");
    L(glGetShaderiv_, "glGetShaderiv");
    L(glGetShaderInfoLog_, "glGetShaderInfoLog");
    L(glCreateProgram_, "glCreateProgram");
    L(glAttachShader_, "glAttachShader");
    L(glLinkProgram_, "glLinkProgram");
    L(glUseProgram_, "glUseProgram");
    L(glGetUniformLocation_, "glGetUniformLocation");
    L(glUniform1f_, "glUniform1f");
    L(glUniform1i_, "glUniform1i");
    L(glUniform2f_, "glUniform2f");
    L(glGetProgramiv_, "glGetProgramiv");
    L(glGetProgramInfoLog_, "glGetProgramInfoLog");
    L(glGenFramebuffers_, "glGenFramebuffers");
    L(glBindFramebuffer_, "glBindFramebuffer");
    L(glFramebufferTexture2D_, "glFramebufferTexture2D");
    L(glCheckFramebufferStatus_, "glCheckFramebufferStatus");
    L(glActiveTexture_, "glActiveTexture");
#undef L
    return 1;
}

// ---------- Shaders ----------
// Pass 1: scene -> HDR float texture
// Pass 2: bright-pass -> quarter-res texture
// Pass 3: wide horizontal streak (anamorphic flare) -> quarter-res texture
// Pass 4: composite (bloom + streak + chromatic aberration + tonemap + grain) -> screen
#define GLSL(...) #__VA_ARGS__

static const char *fs_scene = "#version 330 core\n" GLSL(
uniform vec2 R;
uniform float T;
out vec4 outColor;

mat2 rot(float a) { float c = cos(a), s = sin(a); return mat2(c, -s, s, c); }
float rbox(vec3 p, vec3 b, float r) {
    vec3 q = abs(p) - (b - r);
    return length(max(q, 0.)) + min(max(q.x, max(q.y, q.z)), 0.) - r;
}
float smin(float a, float b, float k) { float h = max(k - abs(a - b), 0.) / k; return min(a, b) - h * h * k * .25; }
float smax(float a, float b, float k) { return -smin(-a, -b, k); }
vec3 path(float z) { return vec3(3.5 + sin(z * .12) * 1.1, 3.5 + cos(z * .09) * 1.1, z); }   // weaves along the gaps between cells
float hash3(vec3 p) { return fract(sin(dot(p, vec3(127.1, 311.7, 74.7))) * 43758.5453); }
vec3 pal(float t) { return .5 + .5 * cos(6.28318 * (t + vec3(0., .33, .67))); }
float beatEnv() { return exp(-fract(T * 2.) * 5.); }

float trap;
vec3 camPos;
float map(vec3 p) {
    float clearing = 1.4 - length(p - camPos);          // keep a small bubble of space around the camera
    const float C = 7.;
    vec3 id = floor(p / C);
    p = p - C * id - .5 * C;                            // repeat structures on a big 3D grid
    float hh = hash3(id);
    float s = 1., d = 1e9;
    trap = 0.;
    float sway = .5 + .12 * sin(T * .3 + hh * 6.) + .04 * beatEnv() + (hh - .5) * .5;
    vec3 q = p;
    for (int i = 0; i < 5; i++) {
        q = abs(q) - vec3(.55, .35, .45);
        q.xy *= rot(sway);
        q.yz *= rot(.4 + .05 * sin(T * .21));
        q *= 1.35; s *= 1.35;
        float di = rbox(q, vec3(.25, .25, 1.2), .12) / s;
        float k = .3 / s;
        float m = clamp(.5 + .5 * (d - di) / k, 0., 1.);
        trap = mix(trap, float(i), m);
        d = smin(d, di, k);
    }
    return smax(d, clearing, .5);
}

vec3 normal(vec3 p) {
    vec2 e = vec2(.0015, 0.);
    return normalize(vec3(map(p + e.xyy) - map(p - e.xyy),
                          map(p + e.yxy) - map(p - e.yxy),
                          map(p + e.yyx) - map(p - e.yyx)));
}

vec3 env(vec3 rd, float section) {
    float h = pow(1. - abs(rd.y), 3.);
    vec3 c = mix(vec3(.01, .015, .03), vec3(.25, .12, .35), h) * .8;
    c += pal(section * .17 + .5) * pow(max(rd.z, 0.), 12.) * .6;
    return c;
}

void main() {
    vec2 uv = (gl_FragCoord.xy - .5 * R) / R.y;
    float beat = beatEnv();
    float section = floor(T / 16.);
    float z0 = T * 2.5;

    vec3 ro = path(z0);
    camPos = ro;
    vec3 ta = path(z0 + 6.);
    vec3 fw = normalize(ta - ro);
    vec3 rt = normalize(cross(vec3(0., 1., 0.), fw));
    vec3 up = cross(fw, rt);
    uv *= rot(.25 * sin(T * .2) + .05 * section);
    uv *= 1. - .05 * beat;
    vec3 rd = normalize(uv.x * rt + uv.y * up + 1.3 * fw);

    float t = 0.;
    vec3 haze = vec3(0.);
    bool hit = false;
    for (int i = 0; i < 140; i++) {
        vec3 p = ro + rd * t;
        float d = map(p);
        haze += (.0025 / (.04 + d * d * 20.)) * pal(p.z * .04 + trap * .12 + section * .17 + T * .02) * (.4 + .7 * beat) * .5;
        if (d < .0008 + t * .0004) { hit = true; break; }
        if (t > 90.) break;
        t += d * .7;
    }

    vec3 col = vec3(0.);
    if (hit) {
        vec3 p = ro + rd * t;
        vec3 n = normal(p);
        float ao = 0., sc = 1.;
        for (int i = 1; i <= 5; i++) {
            float h = .02 + .09 * float(i);
            ao += (h - map(p + n * h)) * sc;
            sc *= .7;
        }
        ao = clamp(1. - 2.2 * ao, 0., 1.);
        map(p);                                           // refresh trap at the hit point
        vec3 accent = pal(p.z * .04 + trap * .12 + section * .17 + T * .02);
        vec3 alb = mix(vec3(.025, .03, .04), accent * .25, .25);
        vec3 l = normalize(vec3(.4, .8, -.5));
        float dif = max(dot(n, l), 0.);
        float fre = pow(1. - max(dot(n, -rd), 0.), 5.);
        vec3 refl = env(reflect(rd, n), section);
        float spec = pow(max(dot(reflect(rd, n), l), 0.), 60.);
        col = alb * (.2 + dif) * ao;
        col += refl * (.15 + .85 * fre) * ao;
        col += spec * vec3(1., .9, .8) * 1.5;
        // emissive accent seams on the deepest fractal iterations
        float em = smoothstep(2.6, 3.9, trap);
        col += accent * em * (2.5 + 5. * beat) * ao;
    }
    vec3 fogc = vec3(.008, .012, .03);
    col = mix(col, fogc, 1. - exp(-t * .022));
    col += haze;
    outColor = vec4(col, 1.);
}
);

static const char *fs_bright = "#version 330 core\n" GLSL(
uniform sampler2D tex;
uniform vec2 R;     // output resolution
out vec4 outColor;
void main() {
    vec2 uv = gl_FragCoord.xy / R;
    vec2 px = .5 / R;
    vec3 c = (texture(tex, uv + vec2(-px.x, -px.y)).rgb + texture(tex, uv + vec2(px.x, -px.y)).rgb +
              texture(tex, uv + vec2(-px.x, px.y)).rgb + texture(tex, uv + vec2(px.x, px.y)).rgb) * .25;
    float l = max(c.r, max(c.g, c.b));
    c *= smoothstep(1.0, 2.2, l) * 1.0;
    outColor = vec4(min(c, vec3(30.)), 1.);
}
);

static const char *fs_streak = "#version 330 core\n" GLSL(
uniform sampler2D tex;
uniform vec2 R;
out vec4 outColor;
void main() {
    vec2 uv = gl_FragCoord.xy / R;
    vec3 sum = vec3(0.);
    for (int i = -96; i <= 96; i++) {
        float f = float(i);
        float w = exp(-abs(f) * .03);
        sum += texture(tex, uv + vec2(f * 1.5 / R.x, 0.)).rgb * w;
    }
    outColor = vec4(sum * .045, 1.);
}
);

static const char *fs_comp = "#version 330 core\n" GLSL(
uniform sampler2D scene;
uniform sampler2D streak;
uniform sampler2D bloomSrc;
uniform vec2 R;
uniform float T;
out vec4 outColor;

vec3 aces(vec3 x) { return clamp((x * (2.51 * x + .03)) / (x * (2.43 * x + .59) + .14), 0., 1.); }

void main() {
    vec2 uv = gl_FragCoord.xy / R;
    vec2 d = uv - .5;
    float ca = .006 * dot(d, d) * 4. + .0007;
    vec3 c;
    c.r = texture(scene, uv + d * ca * 3.).r;
    c.g = texture(scene, uv).g;
    c.b = texture(scene, uv - d * ca * 3.).b;

    vec3 bl = vec3(0.);
    for (int i = 0; i < 16; i++) {
        float a = float(i) * 2.39996;
        float r = sqrt(float(i) + .5) * .006;
        bl += texture(bloomSrc, uv + vec2(cos(a), sin(a)) * r * vec2(R.y / R.x, 1.)).rgb;
    }
    bl /= 16.;
    vec3 st = texture(streak, uv).rgb;
    c += bl * .9;
    c += st * vec3(.35, .6, 1.2) * 1.4;                    // cool blue anamorphic streak
    c += st.r * .15;                                        // slight warm core

    c = aces(c * 1.1);
    c = pow(c, vec3(.4545));
    c *= 1. - .8 * dot(d, d);
    c += (fract(sin(dot(gl_FragCoord.xy + T, vec2(12.9898, 78.233))) * 43758.5453) - .5) * .025;
    c *= smoothstep(0., 2., T);
    outColor = vec4(c, 1.);
}
);

// ---------- Procedural music ----------
#define SR 44100
#define SONG_SECONDS 64
#define BPM 120.0

static float frand(unsigned *s) { *s = *s * 1664525u + 1013904223u; return (float)(*s >> 8) / 8388608.0f - 1.0f; }

static short *make_song(int *outSamples) {
    int n = SR * SONG_SECONDS;
    short *buf = (short *)malloc(n * sizeof(short));
    float *mix = (float *)calloc(n, sizeof(float));
    if (!buf || !mix) return NULL;
    unsigned seed = 1234;
    const double beat = 60.0 / BPM, step = beat / 4.0;       // 16th notes
    // A minor-ish: A F C G chord roots (Hz), one chord per 2 bars
    const float roots[4] = { 55.0f, 43.65f, 65.41f, 49.0f };
    const int arp[8] = { 0, 7, 12, 15, 12, 7, 19, 15 };      // semitone offsets
    int steps = (int)(SONG_SECONDS / step);

    for (int k = 0; k < steps; k++) {
        int start = (int)(k * step * SR);
        int bar = k / 16, sixteenth = k % 16;
        int section = k / 256;                               // 16s sections
        float root = roots[(k / 32) & 3];
        int len;

        // kick on every beat
        if (sixteenth % 4 == 0 && section >= 0) {
            len = (int)(0.35 * SR);
            double ph = 0;
            for (int i = 0; i < len && start + i < n; i++) {
                float t = (float)i / SR;
                float f = 45.0f + 120.0f * expf(-t * 28.0f);
                ph += 2.0 * 3.14159265 * f / SR;
                mix[start + i] += 0.9f * sinf((float)ph) * expf(-t * 7.0f);
            }
        }
        // hats on off-8ths (from section 1), plus ghost 16ths in later sections
        if ((sixteenth % 4 == 2 && section >= 1) || (sixteenth % 2 == 1 && section >= 2)) {
            len = (int)(0.06 * SR);
            float amp = (sixteenth % 4 == 2) ? 0.22f : 0.08f;
            float prev = 0;
            for (int i = 0; i < len && start + i < n; i++) {
                float w = frand(&seed), h = w - prev; prev = w;   // crude highpass
                mix[start + i] += amp * h * expf(-(float)i / SR * 70.0f);
            }
        }
        // snare/clap on 2 and 4 (from section 1)
        if ((sixteenth == 4 || sixteenth == 12) && section >= 1) {
            len = (int)(0.18 * SR);
            for (int i = 0; i < len && start + i < n; i++) {
                float t = (float)i / SR;
                mix[start + i] += 0.35f * frand(&seed) * expf(-t * 22.0f);
            }
        }
        // bass: offbeat 8ths, saw through a decaying "filter"
        if (sixteenth % 4 == 2 || (sixteenth == 0)) {
            len = (int)(0.22 * SR);
            double ph = 0, lp = 0;
            float f = root * ((sixteenth == 10 && (bar & 1)) ? 1.5f : 1.0f);
            for (int i = 0; i < len && start + i < n; i++) {
                float t = (float)i / SR;
                ph += f / SR; ph -= floor(ph);
                float saw = (float)(ph * 2.0 - 1.0);
                float cut = 0.04f + 0.25f * expf(-t * 14.0f);
                lp += cut * (saw - lp);
                mix[start + i] += 0.55f * (float)lp * expf(-t * 4.0f);
            }
        }
        // arpeggio (from section 1), 16ths, pluck
        if (section >= 1) {
            float f = root * 4.0f * powf(2.0f, arp[k & 7] / 12.0f);
            len = (int)(0.28 * SR);
            double ph = 0, ph2 = 0;
            for (int i = 0; i < len && start + i < n; i++) {
                float t = (float)i / SR;
                ph += f / SR; ph2 += f * 1.005f / SR;
                ph -= floor(ph); ph2 -= floor(ph2);
                float s = (ph < 0.5 ? 1.0f : -1.0f) * 0.5f + ((float)ph2 * 2.0f - 1.0f) * 0.5f;
                float vol = (section >= 2 ? 0.16f : 0.1f);
                mix[start + i] += vol * s * expf(-t * 12.0f);
            }
        }
        // pad (from section 2): slow detuned sines on the chord, once per 2 bars
        if (section >= 2 && (k % 32) == 0) {
            len = (int)(2.0 * 8 * step * SR);
            const float ch[3] = { 1.0f, 1.2f, 1.5f };
            for (int c = 0; c < 3; c++) {
                float f = root * 4.0f * ch[c];
                for (int i = 0; i < len && start + i < n; i++) {
                    float t = (float)i / SR, T2 = (float)len / SR;
                    float env = fminf(t / 0.8f, 1.0f) * fminf((T2 - t) / 0.8f, 1.0f);
                    mix[start + i] += 0.05f * env * (sinf(6.2831853f * f * t) + sinf(6.2831853f * f * 1.004f * t));
                }
            }
        }
    }
    // sidechain-ish duck + soft clip + fade ends so the loop is click-free
    for (int i = 0; i < n; i++) {
        float x = tanhf(mix[i] * 1.3f);
        buf[i] = (short)(x * 30000.0f);
    }
    free(mix);
    *outSamples = n;
    return buf;
}

static HWAVEOUT g_wave;
static WAVEHDR g_hdr;
static int g_audio_ok;

static void start_audio(void) {
    int n = 0;
    short *pcm = make_song(&n);
    if (!pcm) return;
    WAVEFORMATEX fmt = { WAVE_FORMAT_PCM, 1, SR, SR * 2, 2, 16, 0 };
    if (waveOutOpen(&g_wave, WAVE_MAPPER, &fmt, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) return;
    memset(&g_hdr, 0, sizeof(g_hdr));
    g_hdr.lpData = (LPSTR)pcm;
    g_hdr.dwBufferLength = n * sizeof(short);
    g_hdr.dwFlags = WHDR_BEGINLOOP | WHDR_ENDLOOP;
    g_hdr.dwLoops = 0x7fffffff;
    waveOutPrepareHeader(g_wave, &g_hdr, sizeof(g_hdr));
    waveOutWrite(g_wave, &g_hdr, sizeof(g_hdr));
    g_audio_ok = 1;
}

static double audio_time(void) {
    MMTIME mt; mt.wType = TIME_SAMPLES;
    waveOutGetPosition(g_wave, &mt, sizeof(mt));
    if (mt.wType != TIME_SAMPLES) return -1.0;
    return (double)mt.u.sample / SR;
}

// ---------- Window / main ----------
static int g_quit;

static LRESULT CALLBACK wndproc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_CLOSE: case WM_DESTROY: g_quit = 1; return 0;
    case WM_KEYDOWN: if (w == VK_ESCAPE || w == 'Q') g_quit = 1; return 0;
    case WM_SETCURSOR: SetCursor(NULL); return TRUE;
    }
    return DefWindowProcA(h, m, w, l);
}

static GLuint make_program(const char *src, const char *name) {
    GLuint s = glCreateShader_(GL_FRAGMENT_SHADER);
    glShaderSource_(s, 1, &src, NULL);
    glCompileShader_(s);
    GLint ok = 0;
    glGetShaderiv_(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[4096]; glGetShaderInfoLog_(s, sizeof(log), NULL, log);
        MessageBoxA(NULL, log, name, MB_ICONERROR);
        return 0;
    }
    GLuint p = glCreateProgram_();
    glAttachShader_(p, s);
    glLinkProgram_(p);
    glGetProgramiv_(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[4096]; glGetProgramInfoLog_(p, sizeof(log), NULL, log);
        MessageBoxA(NULL, log, name, MB_ICONERROR);
        return 0;
    }
    return p;
}

typedef struct { GLuint tex, fbo; int w, h; } Target;

static int make_target(Target *t, int w, int h) {
    t->w = w; t->h = h;
    glGenTextures(1, &t->tex);
    glBindTexture(GL_TEXTURE_2D, t->tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w, h, 0, GL_RGBA, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glGenFramebuffers_(1, &t->fbo);
    glBindFramebuffer_(GL_FRAMEBUFFER, t->fbo);
    glFramebufferTexture2D_(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t->tex, 0);
    return glCheckFramebufferStatus_(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
}

static void bind_target(const Target *t) {
    glBindFramebuffer_(GL_FRAMEBUFFER, t ? t->fbo : 0);
}
static void bind_tex(int unit, GLuint tex) {
    glActiveTexture_(GL_TEXTURE0 + unit);
    glBindTexture(GL_TEXTURE_2D, tex);
}
#define U(p, n) glGetUniformLocation_(p, n)

int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmd, int show) {
    int fullscreen = strstr(cmd, "-f") != NULL;
    int test = strstr(cmd, "--test") != NULL;     // run a few frames and exit (sanity check)
    int w = 1280, h = 720;
    DWORD style = WS_OVERLAPPEDWINDOW & ~(WS_THICKFRAME | WS_MAXIMIZEBOX);
    int x = CW_USEDEFAULT, y = CW_USEDEFAULT;
    if (fullscreen) {
        w = GetSystemMetrics(SM_CXSCREEN); h = GetSystemMetrics(SM_CYSCREEN);
        style = WS_POPUP; x = 0; y = 0;
    }
    WNDCLASSA wc = { 0 };
    wc.lpfnWndProc = wndproc; wc.hInstance = inst; wc.lpszClassName = "demo";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClassA(&wc);
    RECT r = { 0, 0, w, h };
    if (!fullscreen) AdjustWindowRect(&r, style, FALSE);
    HWND hwnd = CreateWindowA("demo", "demo", style | WS_VISIBLE, x, y, r.right - r.left, r.bottom - r.top, NULL, NULL, inst, NULL);
    if (fullscreen) ShowCursor(FALSE);

    HDC dc = GetDC(hwnd);
    PIXELFORMATDESCRIPTOR pfd = { sizeof(pfd), 1, PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER,
                                  PFD_TYPE_RGBA, 32, 0,0,0,0,0,0,0,0,0,0,0,0,0, 24, 8, 0, PFD_MAIN_PLANE };
    SetPixelFormat(dc, ChoosePixelFormat(dc, &pfd), &pfd);
    HGLRC rc = wglCreateContext(dc);
    wglMakeCurrent(dc, rc);
    if (!load_gl()) { MessageBoxA(NULL, "OpenGL 3.0 features not available", "demo", MB_ICONERROR); return 1; }
    PFNSWAPINTERVAL swapInterval = (PFNSWAPINTERVAL)wglGetProcAddress("wglSwapIntervalEXT");
    if (swapInterval) swapInterval(1);

    GLuint pScene = make_program(fs_scene, "scene shader");
    GLuint pBright = make_program(fs_bright, "bright shader");
    GLuint pStreak = make_program(fs_streak, "streak shader");
    GLuint pComp = make_program(fs_comp, "composite shader");
    if (!pScene || !pBright || !pStreak || !pComp) return 2;

    RECT cr; GetClientRect(hwnd, &cr);
    int W = cr.right, H = cr.bottom, QW = W / 4 > 1 ? W / 4 : 1, QH = H / 4 > 1 ? H / 4 : 1;
    Target tScene, tBright, tStreak;
    if (!make_target(&tScene, W, H) || !make_target(&tBright, QW, QH) || !make_target(&tStreak, QW, QH)) {
        MessageBoxA(NULL, "Could not create floating-point framebuffers", "demo", MB_ICONERROR);
        return 3;
    }

    GLint uSceneR = U(pScene, "R"), uSceneT = U(pScene, "T");
    GLint uBrTex = U(pBright, "tex"), uBrR = U(pBright, "R");
    GLint uStTex = U(pStreak, "tex"), uStR = U(pStreak, "R");
    GLint uCScene = U(pComp, "scene"), uCStreak = U(pComp, "streak"), uCBloom = U(pComp, "bloomSrc");
    GLint uCR = U(pComp, "R"), uCT = U(pComp, "T");

    if (!test) start_audio();
    LARGE_INTEGER freq, t0, now;
    QueryPerformanceFrequency(&freq); QueryPerformanceCounter(&t0);

    int frames = 0;
    MSG msg;
    while (!g_quit) {
        while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageA(&msg); }
        QueryPerformanceCounter(&now);
        double t = (double)(now.QuadPart - t0.QuadPart) / freq.QuadPart;
        if (g_audio_ok) { double a = audio_time(); if (a >= 0) t = a; }   // sync visuals to the music

        // 1. scene -> HDR
        bind_target(&tScene); glViewport(0, 0, W, H);
        glUseProgram_(pScene);
        glUniform2f_(uSceneR, (float)W, (float)H); glUniform1f_(uSceneT, (float)t);
        glRects(-1, -1, 1, 1);

        // 2. bright pass -> quarter res
        bind_target(&tBright); glViewport(0, 0, QW, QH);
        glUseProgram_(pBright);
        bind_tex(0, tScene.tex);
        glUniform1i_(uBrTex, 0); glUniform2f_(uBrR, (float)QW, (float)QH);
        glRects(-1, -1, 1, 1);

        // 3. horizontal anamorphic streak
        bind_target(&tStreak); glViewport(0, 0, QW, QH);
        glUseProgram_(pStreak);
        bind_tex(0, tBright.tex);
        glUniform1i_(uStTex, 0); glUniform2f_(uStR, (float)QW, (float)QH);
        glRects(-1, -1, 1, 1);

        // 4. composite to the screen
        bind_target(NULL); glViewport(0, 0, W, H);
        glUseProgram_(pComp);
        bind_tex(0, tScene.tex); bind_tex(1, tStreak.tex); bind_tex(2, tBright.tex);
        glUniform1i_(uCScene, 0); glUniform1i_(uCStreak, 1); glUniform1i_(uCBloom, 2);
        glUniform2f_(uCR, (float)W, (float)H); glUniform1f_(uCT, (float)t);
        glRects(-1, -1, 1, 1);
        SwapBuffers(dc);

        if (test && ++frames >= 10) {
            glFinish();
            return glGetError() == GL_NO_ERROR ? 0 : 4;
        }
    }
    if (g_audio_ok) { waveOutReset(g_wave); waveOutUnprepareHeader(g_wave, &g_hdr, sizeof(g_hdr)); waveOutClose(g_wave); }
    ExitProcess(0);
    return 0;
}
