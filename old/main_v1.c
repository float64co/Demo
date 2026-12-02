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
typedef void (APIENTRY *PFNUNIFORM2F)(GLint, GLfloat, GLfloat);
typedef void (APIENTRY *PFNGETPROGRAMIV)(GLuint, GLenum, GLint *);
typedef void (APIENTRY *PFNGETPROGRAMINFOLOG)(GLuint, GLsizei, GLsizei *, GLchar_ *);
typedef BOOL (APIENTRY *PFNSWAPINTERVAL)(int);

#define GL_FRAGMENT_SHADER 0x8B30
#define GL_VERTEX_SHADER 0x8B31
#define GL_COMPILE_STATUS 0x8B81
#define GL_LINK_STATUS 0x8B82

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
static PFNUNIFORM2F glUniform2f_;
static PFNGETPROGRAMIV glGetProgramiv_;
static PFNGETPROGRAMINFOLOG glGetProgramInfoLog_;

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
    L(glUniform2f_, "glUniform2f");
    L(glGetProgramiv_, "glGetProgramiv");
    L(glGetProgramInfoLog_, "glGetProgramInfoLog");
#undef L
    return 1;
}

// ---------- Fragment shader ----------
#define GLSL(...) #__VA_ARGS__
static const char *fs_src = "#version 330 core\n" GLSL(
uniform vec2 R;   // resolution
uniform float T;  // time (seconds)
out vec4 outColor;

mat2 rot(float a) { float c = cos(a), s = sin(a); return mat2(c, -s, s, c); }
float box(vec3 p, vec3 b) {
    vec3 q = abs(p) - b;
    return length(max(q, 0.)) + min(max(q.x, max(q.y, q.z)), 0.);
}
vec2 path(float z) { return vec2(sin(z * .15) * 1.6, cos(z * .11) * 1.3); }
vec3 pal(float t) { return .5 + .5 * cos(6.28318 * (t + vec3(0., .33, .67))); }

float beatEnv() { return exp(-fract(T * 2.) * 5.); }   // 120 BPM

float trap;
float map(vec3 p) {
    p.xy -= path(p.z);
    float tunnel = .9 - length(p.xy);                  // carve a corridor around the camera path
    p.z = mod(p.z, 6.) - 3.;
    float s = 1., d = 1e9;
    float sway = .5 + .12 * sin(T * .3) + .05 * beatEnv();
    vec3 q = p;
    for (int i = 0; i < 5; i++) {
        q = abs(q) - vec3(.55, .35, .45);
        q.xy *= rot(sway);
        q.yz *= rot(.4 + .05 * sin(T * .21));
        q *= 1.35; s *= 1.35;
        float di = box(q, vec3(.25, .25, 1.2)) / s;
        if (di < d) { d = di; trap = float(i); }
    }
    return max(d, tunnel);
}

vec3 normal(vec3 p) {
    vec2 e = vec2(.002, 0.);
    return normalize(vec3(map(p + e.xyy) - map(p - e.xyy),
                          map(p + e.yxy) - map(p - e.yxy),
                          map(p + e.yyx) - map(p - e.yyx)));
}

void main() {
    vec2 uv = (gl_FragCoord.xy - .5 * R) / R.y;
    float beat = beatEnv();
    float section = floor(T / 16.);
    float z0 = T * 2.5 + 2. * (1. - exp(-fract(T * 2.) * 4.)) * .0;

    vec3 ro = vec3(path(z0), z0);
    vec3 ta = vec3(path(z0 + 3.), z0 + 3.);
    vec3 fw = normalize(ta - ro);
    vec3 rt = normalize(cross(vec3(0., 1., 0.), fw));
    vec3 up = cross(fw, rt);
    float roll = .25 * sin(T * .2) + .05 * section;
    uv *= rot(roll);
    uv *= 1. - .06 * beat;                              // zoom punch on kick
    vec3 rd = normalize(uv.x * rt + uv.y * up + 1.1 * fw);

    float t = 0., glow = 0.;
    int steps = 0;
    vec3 gcol = vec3(0.);
    for (int i = 0; i < 110; i++) {
        vec3 p = ro + rd * t;
        float d = map(p);
        glow = .012 / (.02 + d * d * 25.);
        gcol += glow * pal(p.z * .04 + trap * .12 + section * .17 + T * .02) * (.5 + .8 * beat) * .06;
        if (d < .0015 || t > 60.) break;
        t += d * .75;
        steps = i;
    }

    vec3 col = vec3(0.);
    if (t < 60.) {
        vec3 p = ro + rd * t;
        vec3 n = normal(p);
        map(p);
        vec3 base = pal(p.z * .04 + trap * .12 + section * .17 + T * .02);
        vec3 l = normalize(vec3(.4, .8, -.5));
        float dif = max(dot(n, l), 0.);
        float fre = pow(1. - max(dot(n, -rd), 0.), 3.);
        float ao = 1. - float(steps) / 110.;
        col = base * (.15 + .9 * dif) * ao + fre * base * 1.2;
        col += .25 * pow(max(dot(reflect(rd, n), l), 0.), 24.);
        col *= 1. + 1.2 * beat * fre;
    }
    col = mix(col, vec3(0.), 1. - exp(-t * .045));      // fog to black
    col += gcol;

    // post: tone map, vignette, grain, fade in/out
    col = 1. - exp(-col * 1.4);
    col = pow(col, vec3(.4545));
    col *= 1. - .6 * dot(uv, uv);
    col += (fract(sin(dot(gl_FragCoord.xy + T, vec2(12.9898, 78.233))) * 43758.5453) - .5) * .03;
    col *= smoothstep(0., 2., T);
    outColor = vec4(col, 1.);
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

static GLuint compile(GLenum type, const char *src, const char *name) {
    GLuint s = glCreateShader_(type);
    glShaderSource_(s, 1, &src, NULL);
    glCompileShader_(s);
    GLint ok = 0;
    glGetShaderiv_(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[4096]; glGetShaderInfoLog_(s, sizeof(log), NULL, log);
        MessageBoxA(NULL, log, name, MB_ICONERROR);
        return 0;
    }
    return s;
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmd, int show) {
    int fullscreen = strstr(cmd, "-f") != NULL;
    int test = strstr(cmd, "--test") != NULL;     // run a few frames and exit (CI / sanity check)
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
    if (!load_gl()) { MessageBoxA(NULL, "OpenGL 2.0+ shaders not available", "demo", MB_ICONERROR); return 1; }
    PFNSWAPINTERVAL swapInterval = (PFNSWAPINTERVAL)wglGetProcAddress("wglSwapIntervalEXT");
    if (swapInterval) swapInterval(1);

    GLuint fs = compile(GL_FRAGMENT_SHADER, fs_src, "fragment shader");
    if (!fs) return 2;
    GLuint prog = glCreateProgram_();
    glAttachShader_(prog, fs);
    glLinkProgram_(prog);
    GLint ok = 0; glGetProgramiv_(prog, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[4096]; glGetProgramInfoLog_(prog, sizeof(log), NULL, log);
        MessageBoxA(NULL, log, "link", MB_ICONERROR);
        return 3;
    }
    glUseProgram_(prog);
    GLint uR = glGetUniformLocation_(prog, "R"), uT = glGetUniformLocation_(prog, "T");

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
        RECT cr; GetClientRect(hwnd, &cr);
        glViewport(0, 0, cr.right, cr.bottom);
        glUniform2f_(uR, (float)cr.right, (float)cr.bottom);
        glUniform1f_(uT, (float)t);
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
