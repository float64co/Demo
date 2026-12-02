// GLSL for the four scenes, shared helpers and the post chain.
// Stringified with GLSL(...), so: no #directives and no // comments inside the shader text.
#define GLSL(...) #__VA_ARGS__

// ---------------------------------------------------------------- common ----
static const char *glsl_common = "#version 330 core\n" GLSL(
uniform vec2 R;
uniform float T;      // global time (s)
uniform float ST;     // time inside this scene (s)
uniform float kick;   // 0..1 envelopes driven by the music
uniform float snare;
uniform float wob;    // wobble-bass LFO 0..1
uniform float flash;  // scene-cut flash
uniform float scn;    // scene index 0..3
uniform sampler2D txt;
out vec4 outColor;

const float PI = 3.14159265;
const float SECLEN = 27.428571;
const float ENDT = 109.714286;

mat2 rot(float a) { float c = cos(a), s = sin(a); return mat2(c, -s, s, c); }
float hash21(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float ign(vec2 p) { return fract(52.9829189 * fract(dot(p, vec2(.06711056, .00583715)))); }
float hash31(vec3 p) { return fract(sin(dot(p, vec3(127.1, 311.7, 74.7))) * 43758.5453); }
float smin(float a, float b, float k) { float h = max(k - abs(a - b), 0.) / k; return min(a, b) - h * h * k * .25; }
float smax(float a, float b, float k) { return -smin(-a, -b, k); }
float rbox(vec3 p, vec3 b, float r) {
    vec3 q = abs(p) - (b - r);
    return length(max(q, 0.)) + min(max(q.x, max(q.y, q.z)), 0.) - r;
}
vec3 pal(float t) { return .5 + .5 * cos(6.28318 * (t + vec3(0., .33, .67))); }

vec3 camRd(vec2 uv, vec3 ro, vec3 ta, float roll, float zoom) {
    vec3 fw = normalize(ta - ro);
    vec3 rt = normalize(cross(vec3(0., 1., 0.), fw));
    vec3 up = cross(fw, rt);
    uv *= rot(roll);
    return normalize(uv.x * rt + uv.y * up + zoom * fw);
}

float label(vec2 uv, vec2 c, vec2 sz, vec4 rc) {
    vec2 l = (uv - c) / sz + .5;
    if (l.x < 0. || l.x > 1. || l.y < 0. || l.y > 1.) return 0.;
    return texture(txt, vec2(mix(rc.x, rc.z, l.x), mix(rc.y, rc.w, 1. - l.y))).r;
}

vec3 finish(vec3 col, vec2 uv, float ar) {
    float a1 = smoothstep(2.5, 4.5, T) * (1. - smoothstep(8.5, 10.5, T));
    col += vec3(.75, .88, 1.) * label(uv, vec2(0., -.25), vec2(.5, .125), vec4(0., 0., 1., .5)) * a1 * 5.;
    float a2 = smoothstep(ENDT - 3.4, ENDT - 2.2, T) * (1. - smoothstep(ENDT - 1.0, ENDT - .1, T));
    col += vec3(.8, .9, 1.) * label(uv, vec2(0., 0.), vec2(.84, .21), vec4(0., 0., 1., .5)) * a2 * 6.;
    float ca = smoothstep(1., 1.8, ST) * (1. - smoothstep(4.5, 5.5, ST));
    vec4 rc = vec4(0., .5 + .125 * scn, 1., .5 + .125 * (scn + 1.));
    col += vec3(.9) * label(uv, vec2(-.5 * ar + .34, -.32), vec2(.56, .035), rc) * ca * 1.1;
    col += flash * vec3(1., .93, .85) * 2.5;
    if (any(isnan(col)) || any(isinf(col))) col = vec3(0.);
    return max(col, 0.);
}
);

// ------------------------------------------------- scene 1: horizon / halo ----
static const char *glsl_s1 = GLSL(
vec3 RC;

float ringSDF(vec3 p) {
    vec3 q = p - RC;
    float d = length(vec2(length(q.xy) - 44., q.z)) - .7;
    d = min(d, length(vec2(length(q.xy) - 37., q.z)) - .15);
    return max(d, -p.y);
}

vec3 sky(vec3 ro, vec3 rd) {
    float h = max(rd.y, 0.);
    vec3 col = mix(vec3(.85, .34, .30), vec3(.2, .1, .32), smoothstep(0., .2, h));
    col = mix(col, vec3(.01, .02, .06), smoothstep(.12, .8, h));
    col *= .55;
    vec3 dc = normalize(RC - ro);
    float cd = max(dot(rd, dc), 0.);
    col += vec3(1., .5, .3) * (pow(cd, 40.) * .3 + pow(cd, 400.) * .6);
    if (rd.y > .12) {
        vec2 g = rd.xz / (rd.y + .2) * 180.;
        vec2 id = floor(g);
        col += vec3(.8, .9, 1.) * step(.9975, hash21(id)) * (.3 + .7 * hash21(id + 3.)) * smoothstep(.12, .4, rd.y);
    }
    if (rd.z > .001) {
        float tz = (RC.z - ro.z) / rd.z;
        if (tz > 0.) {
            vec3 hp = ro + rd * tz;
            float r = length(hp.xy - RC.xy);
            if (hp.y > 0.) col += vec3(1., .6, .35) * (1. - smoothstep(10., 44., r)) * .16;
        }
    }
    float t = 0.;
    vec3 acc = vec3(0.);
    for (int i = 0; i < 64; i++) {
        vec3 p = ro + rd * t;
        float d = ringSDF(p);
        float st = max(d * .85, .2);
        acc += vec3(1., .8, .55) * st * .02 / (1. + d * d * .5);
        if (d < .03) { acc += vec3(1., .85, .6) * 6.; break; }
        t += st;
        if (t > 420.) break;
    }
    return col + acc;
}

float waveH(vec2 p, float tm) {
    float h = 0., a = .22, f = .09;
    for (int i = 0; i < 6; i++) {
        float an = float(i) * 2.1 + .7;
        vec2 d = vec2(cos(an), sin(an));
        h += a * sin(dot(p, d) * f + tm * (.5 + f * 4.) + float(i));
        a *= .55; f *= 1.8;
    }
    return h;
}

void main() {
    vec2 uv = (gl_FragCoord.xy - .5 * R) / R.y;
    float ar = R.x / R.y;
    RC = vec3(0., -16. + ST * .95, 125.);
    float tm = ST * .9;
    vec3 ro = vec3(sin(ST * .11) * 2.5, 2.8 + ST * .045 + .12 * sin(ST * .8), ST * 1.1);
    vec3 ta = ro + vec3(sin(ST * .07) * 6., 12. + sin(ST * .2) * 1.5, 100.);
    vec3 rd = camRd(uv * (1. - .02 * kick), ro, ta, .03 * sin(ST * .13), 1.3);
    vec3 col;
    if (rd.y >= -.002) {
        col = sky(ro, rd);
    } else {
        float t = (.6 - ro.y) / rd.y;
        vec3 p = ro + rd * t;
        for (int i = 0; i < 24; i++) {
            float d = p.y - waveH(p.xz, tm);
            if (d < .02 || t > 900.) break;
            t += d / (-rd.y + .15) * .8;
            p = ro + rd * t;
        }
        float e = .1;
        float h0 = waveH(p.xz, tm);
        vec3 n = vec3((h0 - waveH(p.xz + vec2(e, 0.), tm)) / e, 1., (h0 - waveH(p.xz + vec2(0., e), tm)) / e);
        n.xz *= 1. / (1. + t * .012);
        n = normalize(n);
        float fr = .02 + .98 * pow(1. - max(dot(n, -rd), 0.), 5.);
        vec3 rr = reflect(rd, n);
        rr.y = abs(rr.y);
        vec3 refl = sky(p, rr);
        vec3 deep = vec3(.005, .014, .028) + vec3(0., .02, .025) * smoothstep(-.1, .3, h0);
        col = mix(deep, refl, fr);
        col = mix(col, vec3(.3, .14, .16), 1. - exp(-t * .0022));
    }
    col = finish(col, uv, ar);
    outColor = vec4(col, 1.);
}
);

// ------------------------------------------------------ scene 2: nave -------
static const char *glsl_s2 = GLSL(
const float L = 9.;
vec3 SUN;

float map(vec3 p) {
    vec3 q = p;
    q.x = abs(q.x);
    q.z = mod(q.z + L * .5, L) - L * .5;
    vec3 c = q - vec3(6., 0., 0.);
    float r = .8;
    if (length(c.xz) < 1.15) r += .04 * cos(atan(c.z, c.x) * 14.);
    float d = max(length(c.xz) - r, c.y - 13.);
    if (p.y < 1.6) d = min(d, rbox(c - vec3(0., .45, 0.), vec3(1.3, .45, 1.3), .08));
    if (p.y > 11.) {
        d = min(d, rbox(c - vec3(0., 13.2, 0.), vec3(1.5, .4, 1.5), .08));
        d = min(d, rbox(q - vec3(0., 14.2, 0.), vec3(7.6, .75, .7), .12));
        d = min(d, rbox(q - vec3(6., 14.2, 0.), vec3(.8, .75, L), .12));
    }
    d = min(d, 24.5 - q.x);
    d = min(d, rbox(q - vec3(23.4, 6., 0.), vec3(1.2, 10., .6), .05));
    return min(d, p.y);
}

vec3 nrm(vec3 p) {
    vec2 e = vec2(1., -1.) * .0015;
    return normalize(e.xyy * map(p + e.xyy) + e.yyx * map(p + e.yyx) + e.yxy * map(p + e.yxy) + e.xxx * map(p + e.xxx));
}

float shadow(vec3 p, float jit) {
    float t = .08 + jit * .3;
    for (int i = 0; i < 9; i++) {
        vec3 q = p + SUN * t;
        if (q.y > 15.6) return 1.;
        float d = map(q);
        if (d < .01) return 0.;
        t += clamp(d, .25, 3.5);
    }
    return 1.;
}

vec3 skyCol(vec3 rd) {
    float cs = max(dot(rd, SUN), 0.);
    return vec3(.012, .018, .035) + pow(cs, 700.) * vec3(1., .8, .55) * 60. + pow(cs, 24.) * vec3(.12, .08, .05);
}

vec3 surf(vec3 p, vec3 n, float jit) {
    vec3 alb;
    if (p.y < .06) {
        float e = max(abs(fract(p.x / 3.) - .5), abs(fract(p.z / 3.) - .5));
        alb = vec3(.035, .035, .045) * (.8 + .4 * hash21(floor(p.xz / 3.))) * (1. - .7 * smoothstep(.485, .5, e));
    } else {
        alb = vec3(.36, .37, .42) * .5;
    }
    float sh = shadow(p + n * .02, jit);
    float dif = max(dot(n, SUN), 0.) * sh;
    vec3 amb = vec3(.035, .055, .09) * (.6 + .4 * n.y);
    return alb * (vec3(1., .78, .52) * 3. * dif + amb * 1.5);
}

void main() {
    vec2 uv = (gl_FragCoord.xy - .5 * R) / R.y;
    float ar = R.x / R.y;
    SUN = normalize(vec3(.33, .62, .7));
    float jit = fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233)) + T) * 43758.5453);
    vec3 ro = vec3(sin(ST * .2) * 1.2, 1.6 + .5 * sin(ST * .17) + ST * .02, ST * 2.2);
    float pit = mix(.04, .5, smoothstep(8., 26., ST));
    vec3 ta = ro + vec3(sin(ST * .1) * 2., 30. * pit, 30.);
    vec3 rd = camRd(uv * (1. - .015 * kick), ro, ta, .02 * sin(ST * .2), 1.25);

    float t = 0.;
    bool hit = false;
    vec3 p = ro;
    for (int i = 0; i < 110; i++) {
        p = ro + rd * t;
        float d = map(p);
        if (d < .002 * t + .001) { hit = true; break; }
        t += d;
        if (t > 90. || (p.y > 16. && rd.y > 0.)) break;
    }

    vec3 col;
    if (hit) {
        vec3 n = nrm(p);
        col = surf(p, n, jit);
        if (p.y < .06) {
            float fr = .2 + .8 * pow(1. - max(dot(n, -rd), 0.), 5.);
            vec3 rr = reflect(rd, n);
            vec3 ro2 = p + n * .01;
            float t2 = 0.;
            bool h2 = false;
            vec3 p2 = ro2;
            for (int i = 0; i < 48; i++) {
                p2 = ro2 + rr * t2;
                float d = map(p2);
                if (d < .003 * t2 + .002) { h2 = true; break; }
                t2 += d;
                if (t2 > 70. || (p2.y > 16.)) break;
            }
            vec3 rc = skyCol(rr);
            if (h2) rc = surf(p2, nrm(p2), jit);
            col = mix(col * .5, rc, fr);
        }
    } else {
        col = skyCol(rd);
    }

    float tE = min(t, 80.);
    vec3 vol = vec3(0.);
    for (int i = 0; i < 16; i++) {
        float u = (float(i) + jit) / 16.;
        float ts = tE * u * u;
        float ds = tE * 2. * u / 16.;
        vec3 q = ro + rd * ts;
        float lit = shadow(q, jit);
        float dens = .005 * (.7 + .3 * sin(q.x * .7 + q.z * .3 + ST * .2) * sin(q.y * .9));
        vol += lit * dens * ds * exp(-ts * .02);
    }
    float cs = dot(rd, SUN);
    float ph = .64 / (12.566 * pow(1.36 - 1.2 * cs, 1.5));
    col = col * exp(-tE * .01) + vec3(.012, .02, .035) * (1. - exp(-tE * .04)) + vol * ph * vec3(1., .8, .55) * 9.;
    col = finish(col, uv, ar);
    outColor = vec4(col, 1.);
}
);

// ------------------------------------------------------ scene 3: bloom ------
static const char *glsl_s3 = GLSL(
vec3 BP[7];
float BR[7];
vec3 TCn[6];
vec3 TDr[6];

float blobD(vec3 p) {
    float d = 1e9;
    for (int i = 0; i < 7; i++) d = smin(d, length(p - BP[i]) - BR[i], .75);
    float amp = .02 + .05 * wob + .02 * kick;
    return d + amp * sin(p.x * 6. + ST * 2.) * sin(p.y * 7. - ST * 1.7) * sin(p.z * 5. + ST * 1.3);
}
float tubeD(vec3 p, out int idx) {
    float d = 1e9;
    idx = 0;
    for (int i = 0; i < 6; i++) {
        vec3 q = p - TCn[i];
        float h = clamp(dot(q, TDr[i]), -3.5, 3.5);
        float di = length(q - TDr[i] * h) - .06;
        if (di < d) { d = di; idx = i; }
    }
    return d;
}
vec3 tubeCol(int i) { return (i % 2 == 0) ? vec3(.1, .75, 1.) : vec3(1., .12, .55); }

vec3 tubeEnv(vec3 p, vec3 r) {
    vec3 acc = vec3(0.);
    for (int i = 0; i < 6; i++) {
        for (int j = 0; j < 7; j++) {
            float s = (float(j) / 6. - .5) * 7.;
            vec3 q = TCn[i] + TDr[i] * s - p;
            float tt = dot(q, r);
            if (tt > 0.) {
                float dd = length(q - r * tt);
                acc += tubeCol(i) * .3 / (1. + dd * dd * 1.5);
            }
        }
    }
    return acc;
}

vec3 nrmB(vec3 p) {
    vec2 e = vec2(1., -1.) * .002;
    return normalize(e.xyy * blobD(p + e.xyy) + e.yyx * blobD(p + e.yyx) + e.yxy * blobD(p + e.yxy) + e.xxx * blobD(p + e.xxx));
}

vec3 bokeh(vec2 uv, float ar) {
    vec3 acc = vec3(0.);
    for (int k = 0; k < 3; k++) {
        float fk = float(k);
        float sc = 5. + fk * 4.;
        vec2 g = uv * sc + vec2(ST * (.05 + .03 * fk), -ST * .04 * (fk + 1.)) + fk * 7.;
        vec2 id = floor(g);
        vec2 f = fract(g) - .5;
        float h = hash21(id + fk * 31.);
        if (h > .75) {
            vec2 c = (vec2(hash21(id + 1.3), hash21(id + 7.7)) - .5) * .5;
            float rad = .08 + .12 * hash21(id + 4.1);
            float dd = length(f - c);
            float disc = 1. - smoothstep(rad * .7, rad, dd);
            float rim = smoothstep(rad * .5, rad * .9, dd) * disc;
            vec3 bc = (h > .88) ? vec3(.2, .7, 1.) : vec3(1., .25, .6);
            acc += bc * (disc * .05 + rim * .03) * (.3 + h) * (1. + .8 * kick) * (.6 + .4 * fk);
        }
    }
    return acc;
}

void main() {
    vec2 uv = (gl_FragCoord.xy - .5 * R) / R.y;
    float ar = R.x / R.y;
    float pump = 1. + .28 * kick + .25 * wob;
    for (int i = 0; i < 7; i++) {
        float fi = float(i);
        BP[i] = vec3(sin(ST * .6 + fi * 1.7) * 1.1, cos(ST * .5 + fi * 2.3), sin(ST * .4 + fi * 3.1) * 1.1) * pump;
        BR[i] = .55 + .12 * sin(fi * 5. + ST * 1.5) + .06 * kick;
    }
    for (int i = 0; i < 6; i++) {
        float a = float(i) * 1.0472 + ST * .12;
        TCn[i] = vec3(cos(a) * 7.5, (mod(float(i), 3.) - 1.) * 2.4 + sin(ST * .3 + float(i)), sin(a) * 7.5);
        TDr[i] = vec3(-sin(a), 0., cos(a));
    }
    float ang = ST * .22;
    float rad = 6.6 - 1.0 * sin(ST * .3) - .4 * kick;
    vec3 ro = vec3(cos(ang) * rad, 1.2 * sin(ST * .4), sin(ang) * rad);
    ro += .03 * snare * vec3(hash21(vec2(T, 1.)) - .5, hash21(vec2(T, 2.)) - .5, hash21(vec2(T, 3.)) - .5) * 4.;
    vec3 rd = camRd(uv * (1. - .05 * kick), ro, vec3(0.), .1 * sin(ST * .17), 1.05);

    float t = 0.;
    vec3 haze = vec3(0.);
    int hitK = 0;
    int ti = 0;
    vec3 p = ro;
    for (int i = 0; i < 110; i++) {
        p = ro + rd * t;
        float db = blobD(p);
        int idx;
        float dt = tubeD(p, idx);
        haze += tubeCol(idx) * (.045 / (1. + dt * dt * 3.)) * (.4 + .6 * wob + .5 * kick) * max(min(db, dt), .1);
        float d = min(db, dt);
        if (d < .002) { hitK = (dt < db) ? 2 : 1; ti = idx; break; }
        t += d * .7;
        if (t > 40.) break;
    }
    vec3 bg = vec3(.003, .004, .01) + vec3(.012, .004, .02) * (.5 + .5 * rd.y);
    vec3 col = bg;
    if (hitK == 2) {
        col = tubeCol(ti) * 9.;
    } else if (hitK == 1) {
        vec3 n = nrmB(p);
        float inner = 0.;
        for (int i = 1; i <= 5; i++) {
            float h = .15 * float(i);
            inner += clamp(-blobD(p - n * h) / h, 0., 1.);
        }
        inner /= 5.;
        float ndv = max(dot(n, -rd), 0.);
        float fre = pow(1. - ndv, 3.);
        vec3 l1 = normalize(vec3(.5, .7, .2)), l2 = normalize(vec3(-.6, -.4, .5));
        vec3 base = vec3(.04, .01, .03);
        vec3 lit = base * (max(dot(n, l1), 0.) * vec3(.3, .8, 1.) + max(dot(n, l2), 0.) * vec3(1., .2, .5) + .05);
        vec3 sss = vec3(1., .2, .08) * (1. - inner * .85) * (.08 + .7 * kick + .3 * wob);
        vec3 env = tubeEnv(p, reflect(rd, n));
        col = lit * .3 + sss * .35 + env * (.5 + 1.2 * fre) + vec3(.1, .6, .8) * fre * .5;
    }
    col += haze * .45;
    col += bokeh(uv, ar);
    col = finish(col, uv, ar);
    outColor = vec4(col, 1.);
}
);

// ------------------------------------------------------ scene 4: core -------
static const char *glsl_s4 = GLSL(
mat2 RA[7];
mat2 RB[7];

vec3 rq(vec3 p, int i) {
    vec3 q = p;
    q.xz = RA[i] * q.xz;
    q.xy = RB[i] * q.xy;
    return q;
}
float ringsD(vec3 p, out int rid) {
    float d = 1e9;
    rid = 0;
    float lp = length(p);
    float bs = lp - 7.2;
    if (bs > 1.) return bs;
    for (int i = 0; i < 7; i++) {
        float fi = float(i);
        float Rr = 1.7 + .72 * fi;
        float w = .14 + .05 * mod(fi, 3.);
        if (abs(lp - Rr) - w - .1 > d) continue;
        vec3 q = rq(p, i);
        float rr = length(q.xz);
        float band = max(abs(q.y) - .02, abs(rr - Rr) - w);
        float lip = length(vec2(abs(rr - Rr) - w, q.y)) - .03;
        float di = min(band, lip);
        if (di < d) { d = di; rid = i; }
    }
    return d;
}
float shadowPt(vec3 p) {
    vec3 l = -p;
    float dist = length(l);
    l /= dist;
    float t = .05;
    for (int i = 0; i < 6; i++) {
        int id;
        float d = ringsD(p + l * t, id);
        if (d < .01) return 0.;
        t += clamp(d, .15, 2.5);
        if (t > dist - .5) break;
    }
    return 1.;
}
vec3 nrmR(vec3 p) {
    vec2 e = vec2(1., -1.) * .0012;
    int id;
    return normalize(e.xyy * ringsD(p + e.xyy, id) + e.yyx * ringsD(p + e.yyx, id) + e.yxy * ringsD(p + e.yxy, id) + e.xxx * ringsD(p + e.xxx, id));
}

void main() {
    vec2 uv = (gl_FragCoord.xy - .5 * R) / R.y;
    float ar = R.x / R.y;
    for (int i = 0; i < 7; i++) {
        float fi = float(i);
        RA[i] = rot(ST * .07 * (fi + 1.) * (mod(fi, 2.) * 2. - 1.) + fi);
        RB[i] = rot(1.2 * sin(ST * (.05 + .02 * fi) + fi * 1.7) + fi * .9);
    }
    float jit = fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233)) + T) * 43758.5453);
    float r = mix(13., 2.4, smoothstep(0., 22., ST));
    r = mix(r, .35, smoothstep(21.5, 23., ST));
    float ang = ST * .2;
    vec3 ro = vec3(cos(ang) * r, (3.2 * sin(ST * .23) + 1.) * (r / 13.), sin(ang) * r);
    vec3 rd = camRd(uv * (1. - .04 * kick), ro, vec3(0.), .08 * sin(ST * .15), 1.3);
    vec3 gold = vec3(1., .62, .28);

    float t = 0.;
    vec3 haze = vec3(0.);
    bool hit = false, hitCore = false;
    int rid = 0;
    vec3 p = ro;
    for (int i = 0; i < 100; i++) {
        p = ro + rd * t;
        int id;
        float dr = ringsD(p, id);
        float dc = length(p) - .3;
        haze += gold * (.001 / (.05 + dot(p, p) * .25)) * max(min(dr, dc), .08) * (.6 + .6 * kick);
        float d = min(dr, dc);
        if (d < .0015 + t * .0003) { hit = true; hitCore = dc < dr; rid = id; break; }
        t += d * .8;
        if (t > 45.) break;
    }
    vec3 col = vec3(.004, .01, .014);
    if (hit && hitCore) {
        col = gold * 10.;
    } else if (hit) {
        vec3 n = nrmR(p);
        vec3 L = -p;
        float dist = length(L);
        L /= dist;
        float sh = shadowPt(p + n * .02);
        float att = 1. / (.3 + dist * dist * .06);
        float dif = max(dot(n, L), 0.);
        float spc = pow(max(dot(reflect(rd, n), L), 0.), 30.);
        vec3 base = vec3(.8, .55, .3);
        col = base * (dif * .5 + spc * .9) * att * sh * 10.;
        col += vec3(.005, .014, .02) * (.5 + .5 * n.y) * 2. + vec3(.01, .03, .04) * pow(1. - max(dot(n, -rd), 0.), 3.);
        vec3 q = rq(p, rid);
        float Rr = 1.7 + .72 * float(rid);
        float w = .14 + .05 * mod(float(rid), 3.);
        float rr = length(q.xz);
        float tick = step(abs(rr - Rr), w * .55) * step(fract(atan(q.z, q.x) * (10. + float(rid) * 3.) / 6.2832), .12);
        col += gold * tick * (1.4 + 3.5 * kick);
    }
    float tE = min(t, 40.);
    vec3 vol = vec3(0.);
    for (int i = 0; i < 16; i++) {
        float u = (float(i) + jit) / 16.;
        float ts = tE * u * u;
        float ds = tE * 2. * u / 16.;
        vec3 q = ro + rd * ts;
        float lit = (dot(q, q) > 70.) ? 1. : shadowPt(q);
        float dq = dot(q, q);
        vol += gold * lit * ds * .006 * exp(-dq * .03) / (.3 + dq * .2);
    }
    col += vol * (.8 + .6 * kick) + haze;
    float wf = smoothstep(22., 23.2, ST);
    col = mix(col, vec3(1., .85, .6) * 7., wf);
    col *= 1. - smoothstep(23.4, 24.6, ST);
    col = finish(col, uv, ar);
    outColor = vec4(col, 1.);
}
);

// --------------------------------------------------------------- post -------
static const char *fs_bright = "#version 330 core\n" GLSL(
uniform sampler2D tex;
uniform vec2 R;
out vec4 outColor;
void main() {
    vec2 uv = gl_FragCoord.xy / R;
    vec2 px = .5 / R;
    vec3 c = (texture(tex, uv + vec2(-px.x, -px.y)).rgb + texture(tex, uv + vec2(px.x, -px.y)).rgb +
              texture(tex, uv + vec2(-px.x, px.y)).rgb + texture(tex, uv + vec2(px.x, px.y)).rgb) * .25;
    float l = max(c.r, max(c.g, c.b));
    c *= smoothstep(2.4, 4.8, l);
    outColor = vec4(min(c, vec3(8.)), 1.);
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
    outColor = vec4(sum * .022, 1.);
}
);

static const char *fs_comp = "#version 330 core\n" GLSL(
uniform sampler2D scene;
uniform sampler2D streak;
uniform sampler2D bloomSrc;
uniform vec2 R;
uniform float T;
uniform float fade;
uniform float cutB;
uniform float glitch;
out vec4 outColor;

vec3 aces(vec3 x) { return clamp((x * (2.51 * x + .03)) / (x * (2.43 * x + .59) + .14), 0., 1.); }
float h11(float p) { return fract(sin(p * 127.1) * 43758.5453); }

void main() {
    vec2 uv = gl_FragCoord.xy / R;
    float bar = max(0., (R.y - R.x / 2.39) * .5 / R.y);
    if (uv.y < bar || uv.y > 1. - bar) { outColor = vec4(0., 0., 0., 1.); return; }
    if (glitch > 0.) {
        float row = floor(uv.y * 28.) + floor(T * 40.);
        float h = h11(row);
        if (h > .65) uv.x += (h - .8) * .1 * glitch;
    }
    vec2 d = uv - .5;
    float ca = .0012 * dot(d, d) * 4. + .0002 + .003 * glitch;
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
    c += bl * .7;
    c += st * vec3(.35, .6, 1.2) * 1.1;
    c += st.r * .15;
    c = aces(c * 1.1);
    c = pow(c, vec3(.4545));
    c *= 1. - .8 * dot(d, d);
    c += (fract(sin(dot(gl_FragCoord.xy + T, vec2(12.9898, 78.233))) * 43758.5453) - .5) * .025;
    c *= fade * (1. - cutB);
    outColor = vec4(c, 1.);
}
);
