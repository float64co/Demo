// Float64 - demo. Four raymarched scenes + procedural UK garage / dubstep score.
// Win32 + OpenGL 3.3 + winmm, no external libraries.
//   demo.exe            windowed 1280x720
//   demo.exe -f         borderless fullscreen
//   demo.exe -q         render scenes at 70% resolution (slower GPUs)
//   (build.bat dev adds: --wav f writes the soundtrack, --shot t f renders a frame, --test)
//   Esc / Q quits
#define WIN32_LEAN_AND_MEAN
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <mmsystem.h>
#include <GL/gl.h>
#include <math.h>
#ifdef DEV
#include <stdio.h>
#endif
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

#define GL_BGRA 0x80E1

#include "shaders.h"
#include "song.h"

// ---------- audio playback ----------
static HWAVEOUT g_wave;
static WAVEHDR g_hdr;
static int g_audio_ok;

static void start_audio(short *pcm, int n) {
    WAVEFORMATEX fmt = { WAVE_FORMAT_PCM, 1, SR, SR * 2, 2, 16, 0 };
    if (waveOutOpen(&g_wave, WAVE_MAPPER, &fmt, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) return;
    memset(&g_hdr, 0, sizeof(g_hdr));
    g_hdr.lpData = (LPSTR)pcm;
    g_hdr.dwBufferLength = n * sizeof(short);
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
#ifdef DEV
static void write_wav(const char *path, short *pcm, int n) {
    FILE *f = fopen(path, "wb"); if (!f) return;
    unsigned dl = n * 2, rl = 36 + dl, sr = SR, br = SR * 2; unsigned short fmt = 1, ch = 1, ba = 2, bits = 16; unsigned fl = 16;
    fwrite("RIFF", 1, 4, f); fwrite(&rl, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f); fwrite(&fl, 4, 1, f);
    fwrite(&fmt, 2, 1, f); fwrite(&ch, 2, 1, f); fwrite(&sr, 4, 1, f); fwrite(&br, 4, 1, f); fwrite(&ba, 2, 1, f); fwrite(&bits, 2, 1, f);
    fwrite("data", 1, 4, f); fwrite(&dl, 4, 1, f); fwrite(pcm, 2, n, f); fclose(f);
}

#endif

// ---------- music-driven uniforms ----------
static float env_since(double t, int (*pat)(int, int), double decay) {
    int g = (int)floor(t / STEP);
    for (int s = g; s >= 0 && s > g - 24; s--)
        if (pat(s / 16, s % 16)) return (float)exp(-(t - s * STEP) * decay);
    return 0.f;
}
static float wob_vis(double t) {
    int bar = (int)(t / BAR);
    return wob_active(bar) ? wob_lfo(t) : 0.25f + 0.1f * sinf((float)t * 1.3f);
}
static float flash_at(double t) {
    float f = 0.f;
    for (int k = 1; k <= 3; k++) {
        double dt = t - k * SECLEN;
        if (dt >= 0) f = fmaxf(f, (float)exp(-dt * (k == 2 ? 4.0 : 6.0)) * (k == 2 ? 1.4f : 1.f));
    }
    return f;
}
static float glitch_at(double t) {
    for (int k = 1; k <= 3; k++) { double dt = t - k * SECLEN; if (dt >= 0 && dt < .16) return 1.f; }
    return 0.f;
}

// ---------- window ----------
static int g_quit, g_test;
static LRESULT CALLBACK wndproc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_CLOSE: case WM_DESTROY: g_quit = 1; return 0;
    case WM_KEYDOWN: if (w == VK_ESCAPE || w == 'Q') g_quit = 1; return 0;
    case WM_SETCURSOR: SetCursor(NULL); return TRUE;
    }
    return DefWindowProcA(h, m, w, l);
}

static void report(const char *title, const char *log) {
#ifdef DEV
    if (g_test) { FILE *f = fopen("shader_log.txt", "a"); if (f) { fprintf(f, "[%s]\n%s\n", title, log); fclose(f); } return; }
#endif
    MessageBoxA(NULL, log, title, MB_ICONERROR);
}
static GLuint make_program(const char **srcs, int n, const char *name) {
    GLuint s = glCreateShader_(GL_FRAGMENT_SHADER);
    glShaderSource_(s, n, srcs, NULL);
    glCompileShader_(s);
    GLint ok = 0;
    glGetShaderiv_(s, GL_COMPILE_STATUS, &ok);
    if (!ok) { char log[8192]; glGetShaderInfoLog_(s, sizeof(log), NULL, log); report(name, log); return 0; }
    GLuint p = glCreateProgram_();
    glAttachShader_(p, s);
    glLinkProgram_(p);
    glGetProgramiv_(p, GL_LINK_STATUS, &ok);
    if (!ok) { char log[8192]; glGetProgramInfoLog_(p, sizeof(log), NULL, log); report(name, log); return 0; }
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
static void bind_target(const Target *t) { glBindFramebuffer_(GL_FRAMEBUFFER, t ? t->fbo : 0); }
static void bind_tex(int unit, GLuint tex) { glActiveTexture_(GL_TEXTURE0 + unit); glBindTexture(GL_TEXTURE_2D, tex); }
#define U(p, n) glGetUniformLocation_(p, n)

// Text atlas drawn with GDI: top half = crew name, bottom half = four 64px caption rows.
static GLuint make_text_texture(void) {
    const int W = 1024, H = 512;
    BITMAPINFO bi; memset(&bi, 0, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER); bi.bmiHeader.biWidth = W; bi.bmiHeader.biHeight = -H;
    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
    HDC dc = CreateCompatibleDC(NULL);
    void *bits = NULL;
    HBITMAP bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    SelectObject(dc, bmp);
    memset(bits, 0, W * H * 4);
    SetBkMode(dc, TRANSPARENT); SetTextColor(dc, RGB(255, 255, 255));
    HFONT f1 = CreateFontA(-170, 0, 0, 0, FW_LIGHT, 0, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, "Segoe UI Light");
    SelectObject(dc, f1); SetTextCharacterExtra(dc, 8);
    RECT r1 = { 0, 0, W, 256 };
    DrawTextA(dc, "Float64", -1, &r1, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    HFONT f2 = CreateFontA(-38, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, "Segoe UI");
    SelectObject(dc, f2); SetTextCharacterExtra(dc, 6);
    static const char *cap[4] = { "i.  horizon", "ii.  nave", "iii.  bloom", "iv.  core" };
    for (int i = 0; i < 4; i++) {
        RECT r = { 6, 256 + 64 * i, W, 256 + 64 * (i + 1) };
        DrawTextA(dc, cap[i], -1, &r, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }
    GdiFlush();
    GLuint tex;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, W, H, 0, GL_BGRA, GL_UNSIGNED_BYTE, bits);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    DeleteObject(f1); DeleteObject(f2); DeleteObject(bmp); DeleteDC(dc);
    return tex;
}

typedef struct { GLuint p; GLint R, T, ST, kick, snare, wob, flash, scn, txt; } SceneProg;

#ifdef DEV
static void save_bmp(const char *path, int w, int h) {
    unsigned char *px = (unsigned char *)malloc(w * h * 3);
    glReadBuffer(GL_BACK);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, px);
    for (int i = 0; i < w * h; i++) { unsigned char t = px[i * 3]; px[i * 3] = px[i * 3 + 2]; px[i * 3 + 2] = t; }
    BITMAPFILEHEADER fh = { 0x4D42, 54 + w * h * 3, 0, 0, 54 };
    BITMAPINFOHEADER ih = { sizeof(ih), w, h, 1, 24, BI_RGB, w * h * 3, 0, 0, 0, 0 };
    FILE *f = fopen(path, "wb");
    if (f) { fwrite(&fh, sizeof(fh), 1, f); fwrite(&ih, sizeof(ih), 1, f); fwrite(px, 1, w * h * 3, f); fclose(f); }
    free(px);
}

#endif

int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmd, int show) {
    int fullscreen = strstr(cmd, "-f") != NULL && strstr(cmd, "--") == NULL;
    float scale = (strstr(cmd, "-q") != NULL) ? 0.7f : 1.0f;
    double shotT = -1;
#ifdef DEV
    char shotFile[260] = "shot.bmp";
    char wavFile[260] = "";
    const char *sp = strstr(cmd, "--shot ");
    if (sp) { sscanf(sp + 7, "%lf %259s", &shotT, shotFile); g_test = 1; }
    const char *wp = strstr(cmd, "--wav ");
    if (wp) sscanf(wp + 6, "%259s", wavFile);
    if (strstr(cmd, "--test")) g_test = 1;
    if (wavFile[0]) {
        int n; short *pcm = make_song(&n);
        if (!pcm) return 1;
        write_wav(wavFile, pcm, n);
        return 0;
    }
#endif

    int w = 1280, h = 720;
    DWORD style = WS_OVERLAPPEDWINDOW & ~(WS_THICKFRAME | WS_MAXIMIZEBOX);
    int x = CW_USEDEFAULT, y = CW_USEDEFAULT;
    if (fullscreen) { w = GetSystemMetrics(SM_CXSCREEN); h = GetSystemMetrics(SM_CYSCREEN); style = WS_POPUP; x = 0; y = 0; }
    WNDCLASSA wc = { 0 };
    wc.lpfnWndProc = wndproc; wc.hInstance = inst; wc.lpszClassName = "float64demo";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClassA(&wc);
    RECT r = { 0, 0, w, h };
    if (!fullscreen) AdjustWindowRect(&r, style, FALSE);
    HWND hwnd = CreateWindowA("float64demo", "Float64", style | WS_VISIBLE, x, y, r.right - r.left, r.bottom - r.top, NULL, NULL, inst, NULL);
    if (fullscreen) ShowCursor(FALSE);

    HDC dc = GetDC(hwnd);
    PIXELFORMATDESCRIPTOR pfd = { sizeof(pfd), 1, PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER,
                                  PFD_TYPE_RGBA, 32, 0,0,0,0,0,0,0,0,0,0,0,0,0, 24, 8, 0, PFD_MAIN_PLANE };
    SetPixelFormat(dc, ChoosePixelFormat(dc, &pfd), &pfd);
    HGLRC rc = wglCreateContext(dc);
    wglMakeCurrent(dc, rc);
    if (!load_gl()) { MessageBoxA(NULL, "OpenGL 3.0 features not available", "demo", MB_ICONERROR); return 1; }
    PFNSWAPINTERVAL swapInterval = (PFNSWAPINTERVAL)wglGetProcAddress("wglSwapIntervalEXT");
    if (swapInterval) swapInterval(shotT >= 0 ? 0 : 1);

    const char *scn_src[4] = { glsl_s1, glsl_s2, glsl_s3, glsl_s4 };
    SceneProg sc[4];
    for (int i = 0; i < 4; i++) {
        const char *srcs[2] = { glsl_common, scn_src[i] };
        sc[i].p = make_program(srcs, 2, "scene");
        if (!sc[i].p) return 2;
        GLuint p = sc[i].p;
        sc[i].R = U(p, "R"); sc[i].T = U(p, "T"); sc[i].ST = U(p, "ST"); sc[i].kick = U(p, "kick"); sc[i].snare = U(p, "snare");
        sc[i].wob = U(p, "wob"); sc[i].flash = U(p, "flash"); sc[i].scn = U(p, "scn"); sc[i].txt = U(p, "txt");
    }
    const char *b1[1] = { fs_bright }, *b2[1] = { fs_streak }, *b3[1] = { fs_comp };
    GLuint pBright = make_program(b1, 1, "bright"), pStreak = make_program(b2, 1, "streak"), pComp = make_program(b3, 1, "composite");
    if (!pBright || !pStreak || !pComp) return 2;

    GLuint texText = make_text_texture();

    RECT cr; GetClientRect(hwnd, &cr);
    int W = cr.right, H = cr.bottom;
    int SW = (int)(W * scale), SH = (int)(H * scale);
    int QW = W / 4 > 1 ? W / 4 : 1, QH = H / 4 > 1 ? H / 4 : 1;
    Target tScene, tBright, tStreak;
    if (!make_target(&tScene, SW, SH) || !make_target(&tBright, QW, QH) || !make_target(&tStreak, QW, QH)) {
        report("demo", "Could not create floating-point framebuffers");
        return 3;
    }
    GLint uBrTex = U(pBright, "tex"), uBrR = U(pBright, "R");
    GLint uStTex = U(pStreak, "tex"), uStR = U(pStreak, "R");
    GLint uCScene = U(pComp, "scene"), uCStreak = U(pComp, "streak"), uCBloom = U(pComp, "bloomSrc");
    GLint uCR = U(pComp, "R"), uCT = U(pComp, "T"), uCFade = U(pComp, "fade"), uCCut = U(pComp, "cutB"), uCGl = U(pComp, "glitch");

    if (!g_test) {
        int n; short *pcm = make_song(&n);
        if (pcm) start_audio(pcm, n);
    }
    LARGE_INTEGER freq, t0, now;
    QueryPerformanceFrequency(&freq); QueryPerformanceCounter(&t0);

    int frames = 0;
    LARGE_INTEGER benchStart = { 0 };
    MSG msg;
    while (!g_quit) {
        while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageA(&msg); }
        QueryPerformanceCounter(&now);
        double t = (double)(now.QuadPart - t0.QuadPart) / freq.QuadPart;
        if (g_audio_ok) { double a = audio_time(); if (a >= 0) t = a; }
        if (shotT >= 0) t = shotT;
        else if (g_test) t = 0.5 + frames * 0.1;
        if (t >= SONGLEN + 0.05 && !g_test) break;

        int idx = (int)(t / SECLEN); if (idx > 3) idx = 3;
        double st = t - idx * SECLEN;
        float fk = env_since(t, kick_at, 6.0), fs = env_since(t, snare_at, 7.0);
        float fw = wob_vis(t), fl = flash_at(t), gl = glitch_at(t);
        double cutStart = 2 * SECLEN - BEAT;
        float cutB = (t >= cutStart && t < 2 * SECLEN) ? 1.f : 0.f;
        float fade = (float)fmin(fmin(t / 1.5, 1.0), fmax(0.0, (SONGLEN - t) / 1.2));

        // 1. scene -> HDR
        SceneProg *s = &sc[idx];
        bind_target(&tScene); glViewport(0, 0, SW, SH);
        glUseProgram_(s->p);
        bind_tex(3, texText);
        glUniform1i_(s->txt, 3);
        glUniform2f_(s->R, (float)SW, (float)SH); glUniform1f_(s->T, (float)t); glUniform1f_(s->ST, (float)st);
        glUniform1f_(s->kick, fk); glUniform1f_(s->snare, fs); glUniform1f_(s->wob, fw); glUniform1f_(s->flash, fl);
        glUniform1f_(s->scn, (float)idx);
        glRects(-1, -1, 1, 1);

        // 2. bright pass, 3. anamorphic streak
        bind_target(&tBright); glViewport(0, 0, QW, QH);
        glUseProgram_(pBright); bind_tex(0, tScene.tex);
        glUniform1i_(uBrTex, 0); glUniform2f_(uBrR, (float)QW, (float)QH);
        glRects(-1, -1, 1, 1);
        bind_target(&tStreak); glViewport(0, 0, QW, QH);
        glUseProgram_(pStreak); bind_tex(0, tBright.tex);
        glUniform1i_(uStTex, 0); glUniform2f_(uStR, (float)QW, (float)QH);
        glRects(-1, -1, 1, 1);

        // 4. composite
        bind_target(NULL); glViewport(0, 0, W, H);
        glUseProgram_(pComp);
        bind_tex(0, tScene.tex); bind_tex(1, tStreak.tex); bind_tex(2, tBright.tex);
        glUniform1i_(uCScene, 0); glUniform1i_(uCStreak, 1); glUniform1i_(uCBloom, 2);
        glUniform2f_(uCR, (float)W, (float)H); glUniform1f_(uCT, (float)t);
        glUniform1f_(uCFade, (shotT >= 0 || g_test) ? 1.f : fade); glUniform1f_(uCCut, cutB); glUniform1f_(uCGl, gl);
        glRects(-1, -1, 1, 1);

#ifdef DEV
        if (shotT >= 0) {
            if (frames == 0) { glFinish(); QueryPerformanceCounter(&benchStart); }
            if (++frames == 31) {
                glFinish(); QueryPerformanceCounter(&now);
                double ms = (double)(now.QuadPart - benchStart.QuadPart) * 1000.0 / freq.QuadPart / 30.0;
                save_bmp(shotFile, W, H);
                char tf[300]; sprintf(tf, "%s.txt", shotFile);
                FILE *f = fopen(tf, "w"); if (f) { fprintf(f, "t=%.2f scene=%d avg %.2f ms/frame (%.1f fps) glerr=%u\n", shotT, idx + 1, ms, 1000.0 / ms, glGetError()); fclose(f); }
                return 0;
            }
            continue;
        }
#endif
        SwapBuffers(dc);
#ifdef DEV
        if (g_test && ++frames >= 12) { glFinish(); return glGetError() == GL_NO_ERROR ? 0 : 4; }
#endif
    }
    if (g_audio_ok) { waveOutReset(g_wave); waveOutUnprepareHeader(g_wave, &g_hdr, sizeof(g_hdr)); waveOutClose(g_wave); }
    ExitProcess(0);
    return 0;
}
