// Shader für den GPU-Weg. Jeder Abschnitt beginnt mit //@Name; „common“ steht vor allen anderen.
// Farben laufen wie im CPU-Weg von 0 bis 255 und werden erst am Ende geteilt.
//@common
#version 330 core
layout(std140) uniform Globals {
    vec4 uCam;      // Kamera x, y, z, Horizont (Bildzeile)
    vec4 uAxes;     // Blickrichtung x, y, Rechtsachse x, y
    vec4 uView;     // Breite, Höhe, Brennweite in Bildpunkten, Zeit
    vec4 uMisc;     // Mündungslicht, Texturfaktor, Feinstruktur an, Karte
    vec4 uBlast;    // Explosion x, y, Stärke, draußen
    vec4 uSun, uSunC, uAmb, uFog;      // uFog.w = Dunstdichte
    vec4 uSite;     // Bombenplätze A und B
    vec4 uHouse[3]; // Mitte x, y, vorhanden
    vec4 uFig[9];   // Figurenschatten: Fuß x, y, Sonne
    vec4 uLamp[48]; // Deckenlampen x, y
    vec4 uLampC[48];
    vec4 uMap;      // Kartenmaß x, y, Kantenlänge der Schattenkarte
};
const float PI = 3.14159265, FAR = 2500., NEAR = .004;
vec4 project(float D, float S, float Z, float sc, float hor) { return vec4(S * sc * 2. / uView.x, D * (1. - 2. * hor / uView.y) + Z * sc * 2. / uView.y, (D * (FAR + NEAR) - 2. * FAR * NEAR) / (FAR - NEAR), D); }
float sst(float a, float b, float x) { return smoothstep(a, b, x); }
float fogOf(float t) { float q = t * uFog.w; return 1. - exp(-q * sqrt(q) * 1.6 - q * .35); }
vec3 foggy(vec3 c, float t) { return mix(min(c, 255.), uFog.rgb * 255., fogOf(t)); }
//@tex
vec2 pix() { return vec2(gl_FragCoord.x, uView.y - gl_FragCoord.y); }      // Bildpunkt mit y nach unten
uniform sampler2DArray uTex, uLeaf, uLabel, uDecal;
uniform sampler2D uLight, uMix, uShade, uSky;
vec4 smp(float t, vec2 uv, vec2 gx, vec2 gy) { return textureGrad(uTex, vec3(uv, t), gx * uMisc.y, gy * uMisc.y); }
float grey(float t, vec2 uv, vec2 gx, vec2 gy) { return smp(t, uv, gx, gy).g * 1.9921875; }
vec3 detail(vec3 c, float t, vec2 uv, vec2 gx, vec2 gy, float e) { return uMisc.z < .5 || e > .235 ? c : min(c * grey(t == 2. || t == 3. ? 8. : 7., uv * 5., gx * 5., gy * 5.), 255.); }
vec3 paintSite(vec3 c, vec2 p) {
    for (int k = 0; k < 2; k++) { vec2 q = (p - (k == 0 ? uSite.xy : uSite.zw) + 1.) * .5; float a = texture(uDecal, vec3(q, float(k))).r * .9375; if (q.x > 0. && q.y > 0. && q.x < 1. && q.y < 1.) c = mix(c, c / 3. + vec3(160, 70, 10), a); }
    return c;
}
vec3 blast(vec2 p) { vec2 d = p - uBlast.xy; return uBlast.z > 0. ? uBlast.z / (1. + dot(d, d)) * vec3(1, .65, .3) : vec3(0); }
//@hall_vs
layout(location = 0) in vec3 aPos; layout(location = 1) in vec3 aNrm; layout(location = 2) in float aTex;
out vec3 wp; flat out vec3 nr; flat out float tx; out float dist;
void main() { vec3 q = aPos - uCam.xyz; dist = dot(q.xy, uAxes.xy); wp = aPos; nr = aNrm; tx = aTex; gl_Position = project(dist, dot(q.xy, uAxes.zw), q.z, uView.z, uCam.w); }
//@hall_fs
in vec3 wp; flat in vec3 nr; flat in float tx; in float dist; out vec4 o;
void main() {
    vec2 uv = abs(nr.z) > .5 ? wp.xy : vec2(abs(nr.y) > .5 ? wp.x : wp.y, 1. - wp.z / 1.25), gx = dFdx(uv), gy = dFdy(uv), vv = pix() / uView.xy - .5; float vg = 1. - .75 * dot(vv, vv), ao = 1.;
    vec3 l = texture(uLight, (wp.xy + nr.xy * .1) / uMap.xy).rgb + blast(wp.xy + nr.xy * .1);
    if (abs(nr.z) < .5) { ao = .55 + .45 * min(1., min(uv.y, 1. - uv.y) * 7.); if (abs(nr.y) > .5) ao *= .82; }
    if (nr.z < -.5) for (int i = 0; i < 48; i++) { vec2 d = abs(wp.xy - uLamp[i].xy); float m = max(d.x, d.y), w = fwidth(m); if (uLamp[i].x > 0. && m < .22) { o = vec4((uLampC[i].rgb * 150. + 105.) * mix(1., .2, clamp((m - .17) / w + .5, 0., 1.)) / 255., 1); return; } }
    vec4 c = smp(tx, uv, gx, gy); vec3 q = detail(c.rgb * 255., tx, uv, gx, gy, c.a); if (nr.z > .5) q = paintSite(q, wp.xy);
    float t = dist, f = 1. / (1. + t * t * .008), fl = uMisc.x / (1. + t * t * .6), k = (1. - c.a) * f, fg = (1. - f) * 16.;
    o = vec4((q * (c.a + k * (l * ao + fl * vec3(1, .8, .5))) + fg * vec3(.7, .85, 1.3)) * vg / 255., 1);
}
//@mesh_vs
layout(location = 0) in vec3 aPos; layout(location = 1) in vec3 aNrm; layout(location = 2) in uint aMat; layout(location = 3) in vec4 aCol;
uniform mat4 uM; uniform mat3 uN; uniform vec3 uRo; uniform vec4 uF; uniform vec2 uScHor; uniform vec3 uTeam, uEye;
out vec3 n, p, c; out float ao, dist; flat out int mat;
void main() {
    vec3 q = (uM * vec4(aPos, 1)).xyz - uRo; dist = dot(q.xy, uF.xy); n = normalize(uN * aNrm); p = aPos; mat = int(aMat); c = aCol.rgb * 255. * (mat == 3 ? uTeam : mat == 4 ? uEye : vec3(1)); ao = aCol.a;
    gl_Position = project(dist, dot(q.xy, uF.zw), q.z, uScHor.x, uScHor.y);
}
//@metal
// Material: Streulicht, Glanzpunkt, Spiegelung; Texturebene, Metall
const vec3 MA[8] = vec3[8](vec3(1, .4, .1), vec3(.6, .9, .75), vec3(1, .1, .015), vec3(1, .5, .14), vec3(0), vec3(0), vec3(1, .3, .07), vec3(.4, 1.3, .8));
const float MT[8] = float[8](8., 8., 7., 8., -1., -1., 8., -1.);
vec3 shadeMesh(int m, vec3 n, vec3 p, vec3 dpx, vec3 dpy, vec3 c, float ao, vec3 rd, vec3 L, float hurt, vec3 glow) {
    float rough = m == 6 ? 1.6 : m == 3 || m >= 20 ? .18 : .75; if (m >= 20) m = m == 20 ? 2 : 0;      // 20 = Haut und Stoff, 21 = glatter Lack
    float hu = hurt * 90.; if (m == 4 || m == 5) return c + hu;
    float il = 1. / length(rd), nv = max(0., -dot(n, rd) * il), dt = 1.; vec3 r = 2. * nv * n + rd * il, a = abs(n);
    if (MT[m] >= 0.) {
        vec2 u, gx, gy; const float s = 2. / .75;
        if (m == 6) { u = vec2((p.z + p.y * .7) * 2.2, p.x * .35); gx = vec2((dpx.z + dpx.y * .7) * 2.2, dpx.x * .35); gy = vec2((dpy.z + dpy.y * .7) * 2.2, dpy.x * .35); }
        else { bool ux = a.x > a.y && a.x > a.z, vy = a.z >= a.x && a.z >= a.y; u = vec2(ux ? p.y : p.x, vy ? p.y : p.z) * s; gx = vec2(ux ? dpx.y : dpx.x, vy ? dpx.y : dpx.z) * s; gy = vec2(ux ? dpy.y : dpy.x, vy ? dpy.y : dpy.z) * s; }
        dt = 1. + (grey(MT[m], u, gx, gy) - 1.) * rough;
    }
    float df = (.3 + .38 * nv + .4 * max(0., n.z) + .12 * max(0., -n.y)) * MA[m].x * ao * dt, fr = 1. - nv; fr *= fr; fr *= fr;
    float up = clamp((r.z + .15) * 1.4, 0., 1.), env = (.1 + .9 * up * up) * (MA[m].z + fr * (MA[m].z + .05)) * ao * dt, hl = pow(max(0., dot(r, vec3(.22, -.3, .93))), 32.); bool me = m == 1;
    float sp = (hl * MA[m].y * dt * ao + (me ? 0. : env)) * 200., mm = me ? env * 1.5 : 0.;
    return (c * (df + mm) + sp) * L + hu * vec3(1, .8, .8) + glow * .34;
}
//@mesh_fs
in vec3 n, p, c; in float ao, dist; flat in int mat; out vec4 o;
uniform vec4 uF; uniform vec2 uScHor; uniform vec3 uL; uniform float uHurt, uFogOn; uniform int uND; uniform vec4 uDu[3], uDv[3], uDn[3];      // w: Versatz, Versatz, Bildnummer
void main() {
    vec2 q = pix(); float s = (q.x - uView.x * .5) / uScHor.x; vec3 rd = vec3(uF.xy + uF.zw * s, (uScHor.y - q.y) / uScHor.x), N = normalize(n), C = c, G = vec3(0), dpx = dFdx(p), dpy = dFdy(p);
    for (int i = 0; i < uND; i++) {                                 // aufgedruckte Schrift
        vec2 u = vec2(dot(uDu[i].xyz, p) + uDu[i].w, dot(uDv[i].xyz, p) + uDv[i].w), gx = vec2(dot(uDu[i].xyz, dpx), dot(uDv[i].xyz, dpx)), gy = vec2(dot(uDu[i].xyz, dpy), dot(uDv[i].xyz, dpy)); float fc = dot(N, uDn[i].xyz);
        if (fc < .2 || u.x <= 0. || u.y <= 0. || u.x >= 1. || u.y >= 1.) continue;
        vec4 e = textureGrad(uLabel, vec3(u, uDn[i].w), gx, gy) * min(1., (fc - .2) * 5.); C = C * (1. - e.a) + e.rgb * 255. * 1.12; G = G * (1. - e.a) + e.rgb * 255.;
    }
    vec3 r = shadeMesh(mat, N, p, dpx, dpy, C, ao, rd, uL, uHurt, G); if (uFogOn > .5 && dist > 3.) r = foggy(r, dist);
    o = vec4(r / 255., 1);
}
//@prim_vs
layout(location = 0) in vec3 aPos; layout(location = 1) in vec3 aNrm; layout(location = 2) in vec4 aCol;
uniform vec3 uRo; uniform vec4 uF; uniform vec2 uScHor; out vec3 n, p; flat out vec4 c;
void main() { vec3 q = aPos - uRo; n = aNrm; p = aPos; c = aCol; gl_Position = project(dot(q.xy, uF.xy), dot(q.xy, uF.zw), q.z, uScHor.x, uScHor.y); }
//@prim_fs
in vec3 n, p; flat in vec4 c; out vec4 o; uniform vec4 uF; uniform vec2 uScHor; uniform vec3 uL; uniform float uHurt, uTs;
void main() {
    vec2 q = pix(); float s = (q.x - uView.x * .5) / uScHor.x; vec3 rd = vec3(uF.xy + uF.zw * s, (uScHor.y - q.y) / uScHor.x), N = normalize(n), a = abs(N); float il = 1. / length(rd), nv = max(0., -dot(N, rd) * il);
    float df = .3 + .4 * nv + .35 * max(0., N.z), hz = max(0., (N.z - rd.z * il) * .6 + nv * .3), sp = pow(hz, 8.) * (c.a < 0. ? .042 : .35), e = abs(c.a); vec3 dx = dFdx(p) * uTs, dy = dFdy(p) * uTs, P = p * uTs + 4.3;
    bool ux = a.x > a.y && a.x > a.z, vy = a.z >= a.x && a.z >= a.y; float dt = grey(6., vec2(ux ? P.y : P.x, vy ? P.y : P.z), vec2(ux ? dx.y : dx.x, vy ? dx.y : dx.z), vec2(ux ? dy.y : dy.x, vy ? dy.y : dy.z)); if (e < .5) { df *= dt; sp *= dt * dt; }
    o = vec4(c.rgb * (e + (1. - e) * df * uL) + sp * uL * (1. - e) + uHurt * 130. / 255. * vec3(1, .8, .8), 1);
}
//@scene_vs
layout(location = 0) in vec3 aPos; layout(location = 1) in vec3 aNrm; layout(location = 2) in uint aMat; layout(location = 3) in vec4 aCol; layout(location = 4) in vec4 iPos; layout(location = 5) in vec4 iA;      // iA: Größe, Tönung, Art (1 Haus, 2 bemoost), Texturversatz
out vec3 n, p, c; out vec2 wxy; out float ao, dist; flat out int mat; flat out vec4 inst; flat out vec4 sunL;
uniform vec4 uWind; uniform vec3 uBend;      // Windrichtung x, y, Stärke; Biegung quadratisch, linear, Flattern (wie wind_at() und draw_mesh() in main.c)
void main() {
    float cy = cos(iPos.w), sy = sin(iPos.w); mat2 R = mat2(cy, sy, -sy, cy); wxy = R * (aPos.xy * iA.x) + iPos.xy; float lift = 0.;
    if (uBend.x + uBend.y > 0.) {
        float T = uView.w, ph = iPos.x * 1.7 + iPos.y * 2.3, a = .45 + .4 * sin(T * 1.1 - dot(iPos.xy, uWind.xy) * .35) + .35 * sin(T * 2.1 + ph), b = .3 * sin(T * 1.5 + ph * 1.7), h = max(0., aPos.z), k = (uBend.x * h + uBend.y) * h * iA.x;
        if (aMat >= 8u && aMat <= 11u) { float fl = uBend.z * (aCol.a - .3) * sin(T * 6.3 + aPos.x * 9. + aPos.y * 7. + h * 5. + ph); k += fl; lift = fl * .6; }
        wxy += (uWind.xy * a + vec2(-uWind.y, uWind.x) * b) * uWind.z * k;
    }
    vec3 q = vec3(wxy, aPos.z * iA.x + iPos.z + lift) - uCam.xyz;
    dist = dot(q.xy, uAxes.xy); n = aNrm; p = aPos; c = aCol.rgb * 255.; ao = aCol.a; mat = int(aMat); inst = vec4(cy, sy, iA.y, iA.z); sunL = vec4(uSun.xy * R, uSun.z, iA.w);
    if (mat >= 8 && mat <= 11) { n.x = (.42 + .58 * abs(dot(normalize(aNrm), sunL.xyz))) * (.35 + .65 * ao); c.b *= iA.y; }      // Blätter: Licht je Eckpunkt
    gl_Position = project(dist, dot(q.xy, uAxes.zw), q.z, uView.z, uCam.w);
}
//@scene_fs
in vec3 n, p, c; in vec2 wxy; in float ao, dist; flat in int mat; flat in vec4 inst; flat in vec4 sunL; out vec4 o; uniform float uA2C;
#define G2(t, s, A, B) grey(t, vec2(A(P), B(P)) * (s) , vec2(A(X), B(X)) * (s), vec2(A(Y), B(Y)) * (s))
#define GX(v) v.x
#define GY(v) v.y
#define GZ(v) v.z
void main() {
    vec3 X = dFdx(p), Y = dFdy(p), P = p, C = c; float fl = uMisc.x / (1. + dist * dist * .6);
    if (mat >= 8 && mat <= 11) {
        vec4 q = texture(uLeaf, vec3(c.rg / 255., float(mat - 8))); float w = fwidth(q.a), a = uA2C > .5 ? (q.a - .4) / max(w, .02) + .5 : q.a - .4; if (a <= 0.) discard;
        vec3 r = q.rgb / max(q.a, .05) * c.b * 2. * vec3(1, .93, 1.05) * (uAmb.rgb * ao + uSunC.rgb * n.x + blast(wxy) * .4 + fl * .45 * vec3(1, .8, .5)); o = vec4(foggy(r, dist) / 255., min(a, 1.)); return;
    }
    vec3 N = normalize(n), a = abs(N); float nl = dot(N, sunL.xyz), am = ao, lamp = 0., d = 1., sn;
    if (mat < 8) {
        vec2 q = pix(); float s = (q.x - uView.x * .5) / uView.z; vec2 w = uAxes.xy + uAxes.zw * s; vec3 rd = vec3(w.x * inst.x + w.y * inst.y, -w.x * inst.y + w.y * inst.x, (uCam.w - q.y) / uView.z);
        o = vec4(foggy(shadeMesh(mat, N, p, X, Y, c, ao, rd, uAmb.rgb + uSunC.rgb * .5, 0., vec3(0)), dist) / 255., 1); return;
    }
    bool lx = a.x > a.y; vec3 S = lx ? P.yxz : P, SX = lx ? X.yxz : X, SY = lx ? Y.yxz : Y;      // S.x: waagerecht entlang der Fläche
    if (mat == 12) {                                                // Fels
        P.xy += vec2(sunL.w, sunL.w * .7); vec3 w = a * a * a * a; float q = w.x + w.y + w.z; w *= smoothstep(.02, .12, w / q); q = w.x + w.y + w.z; d = 0.;
        d += w.x * G2(12., .62, GY, GZ); d += w.y * G2(12., .62, GX, GZ); d += w.z * G2(12., .62, GX, GY); d /= q;
        bool tp = a.z > .7; d *= grey(7., vec2(tp || !lx ? P.x : P.y, tp ? P.y : P.z) * 2.2, vec2(tp || !lx ? X.x : X.y, tp ? X.y : X.z) * 2.2, vec2(tp || !lx ? Y.x : Y.y, tp ? Y.y : Y.z) * 2.2);
        if (inst.w > 1.5) C = mix(C, vec3(78, 98, 42), sst(.35, .8, N.z + (d - 1.) * .5) * .75);
    } else if (mat == 13) {                                         // Rinde rund um den Stamm
        if (a.z > .8) d = G2(15., 1., GX, GY); else { float r2 = max(dot(p.xy, p.xy), 1e-5), an = atan(p.y, p.x) * .32; vec2 gx = vec2((p.x * X.y - p.y * X.x) / r2 * .64, X.z * .8), gy = vec2((p.x * Y.y - p.y * Y.x) / r2 * .64, Y.z * .8); d = grey(13., vec2(an * 2., p.z * .8), gx, gy); }
    } else if (mat == 18) {                                         // Blockwand: Maserung längs
        bool l = a.x <= a.y || (a.z > .9 && a.x < .05); vec3 q = l ? P : P.yxz, qx = l ? X : X.yxz, qy = l ? Y : Y.yxz; d = grey(15., vec2((q.y + q.z) * 1.7, q.x * .55 + floor(q.z * 6.67) * .37 + (l ? 0. : .5)), vec2((qx.y + qx.z) * 1.7, qx.x * .55), vec2((qy.y + qy.z) * 1.7, qy.x * .55));
    } else if (mat == 19) { float q = p.z * 9. + S.x * 1.5, w = fwidth(q), f = fract(q); f = mix(f, .5, clamp(w * 1.5 - .3, 0., 1.)); d = (.72 + .45 * f) * grey(13., vec2(S.x * .8 + .5, S.z * .8), SX.xz * .8, SY.xz * .8);
    } else if (mat == 14) { bool tp = a.z > .75; d = grey(14., vec2(S.x, tp ? S.y : S.z) * .8 + .5, vec2(SX.x, tp ? SX.y : SX.z) * .8, vec2(SY.x, tp ? SY.y : SY.z) * .8);
    } else if (mat == 15) { bool tp = a.z > .45; d = tp ? grey(15., vec2(P.x * 1.5 + .3, P.y * .6), X.xy * vec2(1.5, .6), Y.xy * vec2(1.5, .6)) : grey(15., vec2(S.x * 1.5 + .3, S.z * .6), SX.xz * vec2(1.5, .6), SY.xz * vec2(1.5, .6));
    } else if (mat == 16) d = grey(16., S.xz * vec2(.9, .8), SX.xz * vec2(.9, .8), SY.xz * vec2(.9, .8));
    else if (mat == 17) d = 1. + (grey(7., S.xz * 1.5, SX.xz * 1.5, SY.xz * 1.5) - 1.) * .6;
    C *= d * inst.z; sn = max(0., nl) * (.45 + .55 * ao);
    if (inst.w > .5 && inst.w < 1.5 && ((p.z < 1.24 && abs(p.x) < 1.47 && abs(p.y) < 1.47) || (p.z < 2. && dot(N.xy, p.xy) < 0. && abs(p.x) < 1.5 && abs(p.y) < 1.5))) { sn = 0.; am *= .72; float h = 1.05 - p.z; lamp = 1.05 / (1. + .6 * (dot(p.xy, p.xy) + h * h)) * ao; }
    am *= .72 + .28 * N.z;
    o = vec4(foggy(C * (uAmb.rgb * am * 1.05 + uSunC.rgb * sn + lamp * vec3(1, .74, .42) + fl * vec3(1, .8, .5) + blast(wxy) * .5 * ao), dist) / 255., 1);
}
//@skyfn
vec3 skyAt(vec2 d, float el) { return textureLod(uSky, vec2(atan(d.y, d.x) / (2. * PI), el / (el + .9)), 0.).rgb * 255.; }
//@full_vs
void main() { gl_Position = vec4(gl_VertexID == 1 ? 3. : -1., gl_VertexID == 2 ? 3. : -1., 0, 1); }
//@sky_fs
out vec4 o;
void main() { vec2 q = pix(), d = uAxes.xy + uAxes.zw * ((q.x - uView.x * .5) / uView.z); o = vec4(skyAt(d, max(0., (uCam.w - q.y) / uView.z / length(d))) / 255., 1); }
//@ground_vs
void main() { vec2 q = vec2(gl_VertexID % 2 * 2 - 1, gl_VertexID / 2 * 2 - 1) * 1500.; gl_Position = project(dot(q, uAxes.xy), dot(q, uAxes.zw), -uCam.z, uView.z, uCam.w); }
//@ground_fs
out vec4 o;
const vec3 SAND[4] = vec3[4](vec3(1), vec3(1.02, .84, .60), vec3(.8, .74, .62), vec3(1.12, 1.04, .84)), GRS[4] = vec3[4](vec3(1), vec3(1, 1, .8), vec3(.92, 1, .82), vec3(1.05, 1.12, .8)), GRV[4] = vec3[4](vec3(1), vec3(1.18, .92, .68), vec3(.92, .86, .76), vec3(1.1, 1.04, .9)), SOI[4] = vec3[4](vec3(1), vec3(1.08, 1.08, 1.12), vec3(1), vec3(1.08, 1.08, 1.1));
void main() {
    vec2 q = pix(); float k = max((q.y - uCam.w) / uView.z, 1e-5), d = uCam.z / k; vec2 dir = uAxes.xy + uAxes.zw * ((q.x - uView.x * .5) / uView.z), p = uCam.xy + dir * d;
    float e = d * d / (uCam.z * uView.z); vec2 gx = uAxes.zw * d / uView.z, gy = dir * e; int m = int(uMisc.w); const float s = .42;      // Ableitungen exakt statt aus Nachbarpunkten
    vec4 g = textureLod(uMix, (p + 40. - uMap.xy * .5) / 80., 0.); vec3 c = smp(9., p * s, gx * s, gy * s).rgb * 255. * SAND[m], t2;
    t2 = smp(10., p * s * 1.2, gx * s * 1.2, gy * s * 1.2).rgb * 255.; c = mix(c, t2 * GRS[m], g.r > .01 ? clamp((g.r - .5) * 1.6 + .5 + (t2.g - 100.) * .006 * (1. - abs(2. * g.r - 1.)), 0., 1.) : 0.);
    t2 = smp(11., p * s * 1.1, gx * s * 1.1, gy * s * 1.1).rgb * 255.; c = mix(c, t2 * GRV[m], g.g > .02 ? clamp(g.g * 1.5 - .25 + (t2.g - 120.) * .008 * (1. - abs(2. * g.g - 1.)), 0., 1.) : 0.);
    vec3 sh = vec3(1, 1, 0); vec2 u = (p + (uMap.z - uMap.xy) * .5) / uMap.z; if (u.x > 0. && u.y > 0. && u.x < 1. && u.y < 1.) sh = textureLod(uShade, u, 0.).rgb;
    float so = sh.z; t2 = smp(18., p * s * 1.15, gx * s * 1.15, gy * s * 1.15).rgb * 255.; c = mix(c, t2 * SOI[m], clamp((so - .5) * 1.7 + .5 + (t2.r - 75.) * .006 * (1. - abs(2. * so - 1.)), 0., 1.) * clamp(so * 8., 0., 1.)) * (1. - .22 * so * so);      // Erde und Streu
    const mat2 RO = mat2(.8, .6, -.6, .8); float dr = (g.a - .5) * .5; c *= (grey(12., p * .057, gx * .057, gy * .057) * .3 + .55 + g.a * .3) * (1. + (grey(12., RO * p * .19, RO * gx * .19, RO * gy * .19) - 1.) * .22) * vec3(1. + dr * .22, 1, 1. - dr * .3); c = paintSite(min(c, 255.), p);
    float la = uMisc.x / (1. + d * d * .6), T = uView.w; for (int i = 0; i < 3; i++) { vec2 h = p - uHouse[i].xy; if (uHouse[i].z > .5 && abs(h.x) < 1.5 && abs(h.y) < 1.5) la += .55 / (1. + .7 * dot(h, h)); }
    vec3 li = uAmb.rgb * sh.y + uSunC.rgb * sh.x * .8 + la * vec3(1, .76, .46) + blast(p) * .6;
    if (g.b > .01) {                                                // Wasser: Wellen, Spiegelung des Himmels, Tiefe, Schaum am Ufer
        bool isl = m == 3; vec3 w1 = smp(17., (p + T * vec2(.06, .035)) * .55, gx * .55, gy * .55).rgb * 255., w2 = smp(17., (p + vec2(3. - T * .045, T * .05)) * .21, gx * .21, gy * .21).rgb * 255.; float wet = g.b;
        vec2 nn = (w1.xy - 128.) * .0022 + (w2.xy - 128.) * .0032; vec3 v = normalize(vec3(dir, -uCam.z / d)), N = normalize(vec3(nn, 1)); float vn = -dot(v, N); vec3 R = v + 2. * vn * N; R.z = abs(R.z);
        float fr = .03 + .8 * pow(1. - clamp(vn, 0., 1.), 5.), g5 = pow(max(0., dot(R, uSun.xyz)), 32.), gl = pow(g5, 8.) * 260. * sh.x + g5 * 22. * sh.x; vec3 sk = skyAt(R.xy, min(R.z / (length(R.xy) + 1e-5), 20.));
        float sf = sst(.10, .27, wet), dp = clamp((wet - .25) / .75, 0., 1.), cl = clamp(.42 + dp * 1.1, 0., 1.), wave = sin(T * .9 + g.a * 9. + (w2.z - 128.) * .02) * .035;
        float foam = isl ? (1. - sst(0., .045, abs(wet - .17 - wave))) * .75 + (1. - sst(0., .03, abs(wet - .245 - wave * .5))) * .4 : (1. - sst(0., .03, abs(wet - .2))) * .1; foam *= sst(95., 150., w1.z + (w2.z - 128.) * .5);
        vec3 wc = isl ? mix(vec3(58, 176, 176), vec3(6, 62, 104), sst(0., .9, dp)) : vec3(26, 84, 78), un = c * (1. - .35 * sst(0., .12, wet)), b = mix(un, wc, cl) * li; b = mix(b, sk, fr) + gl * uSunC.rgb;
        c = mix(un * li, b, sf); c = mix(c, 245. * .8 * li, clamp(foam, 0., 1.));
    } else c *= li;
    vec2 B = -uSun.xy / uSun.z * .82; for (int i = 0; i < 9; i++) if (uFig[i].z > .1) { vec2 a = p - uFig[i].xy; float t = clamp(dot(a, B) / dot(B, B), 0., 1.), r = length(a - B * t), w = t > .72 ? .09 : .17 + .05 * sin(t * 4.); c *= 1. - (1. - sst(w * .55, w * 1.25, r)) * .52 * uFig[i].z; }
    o = vec4(foggy(c, d) / 255., 1);
}
//@spot_vs
layout(location = 0) in vec4 iPos; layout(location = 1) in vec4 iCol;      // Bildpunkt x, y, Tiefe, Halbmesser; Farbe und Deckkraft
out vec2 q; flat out vec4 c; flat out float big;
void main() { q = vec2(gl_VertexID % 2 * 2 - 1, gl_VertexID / 2 * 2 - 1); c = iCol; big = iPos.w; vec2 s = iPos.xy + q * iPos.w; float D = iPos.z; gl_Position = vec4((s.x * 2. / uView.x - 1.) * D, (1. - s.y * 2. / uView.y) * D, (D * (FAR + NEAR) - 2. * FAR * NEAR) / (FAR - NEAR), D); }
//@part_fs
in vec2 q; flat in vec4 c; flat in float big; out vec4 o;
void main() { float k = c.a, r = dot(q, q); if (big > 3.) { if (r >= 1.) discard; k *= (1. - r) * .7; } o = vec4(c.rgb, k); }
//@glow_fs
in vec2 q; flat in vec4 c; out vec4 o;
void main() { float r = length(q); if (r >= 1.) discard; float st = .45 + .55 * pow(abs(cos(atan(q.y, q.x) * 2.5 + uView.w * 37.)), 3.), k = clamp((st - r) / st, 0., 1.); k = k * k * .9 + exp(-r * r * 22.) * 1.3 + (1. - r) * (1. - r) * .12; o = vec4(k, k * 190. / 255., k * k * 90. / 255., 0); }
//@mark_vs
layout(location = 0) in vec4 a; layout(location = 1) in vec4 b;      // Ort, Lage im Loch x | y, Startwert, Art, Stärke
out vec2 q; flat out vec3 k;
void main() {
    vec3 v = a.xyz - uCam.xyz; float D = dot(v.xy, uAxes.xy), N = max(D - (b.z > 2.5 ? .03 + D * .02 : .008 + D * .002), .004); q = vec2(a.w, b.x); k = b.yzw;
    gl_Position = project(D, dot(v.xy, uAxes.zw), v.z, uView.z, uCam.w); gl_Position.z = (N * (FAR + NEAR) - 2. * FAR * NEAR) / (FAR - NEAR) / N * D;      // etwas näher, damit die Wand das Loch nicht verdeckt; der Boden ist ein riesiges Viereck und in der Tiefe ungenauer
}
//@mark_fs
in vec2 q; flat in vec3 k; out vec4 o;
void main() {                                                       // wie mark_at() in main.c; 0,5 lässt den Untergrund unverändert
    int m = int(k.y + .5); float c = float[4](.30, .28, .32, .34)[m], e = float[4](.85, .66, .52, .92)[m], V = float[4](1.5, 1.45, 1.75, .6)[m], l = length(q); if (l >= 1.) discard;
    float an = atan(q.y, q.x), w = 1. + .16 * sin(an * 3. + k.x) + .12 * sin(an * 5. + k.x * 2.3) + .08 * sin(an * 11. + k.x * 4.1), r = (m == 1 ? length(q * vec2(1.35, .8)) : l) / (m >= 2 ? 1. + (w - 1.) * .4 : w);
    float rim = sst(c, c + .08, r) * (1. - sst(e * .7, e, r)), f = (1. - .3 * (1. - sst(.3, 1., r))) * (1. + (V * (1. - .4 * q.y) - 1.) * rim); f = mix(f, m == 3 ? .22 : .05, 1. - sst(c - (m == 3 ? .25 : .07), c + .05, r));
    o = vec4(vec3((1. + (f - 1.) * (1. - sst(.8, 1., l)) * k.z) * .5), 1);
}
//@select_fs
out vec4 o;
void main() {                                                       // Bühne der Figurenauswahl
    vec2 q = pix() - .5; float u = min(uView.y / 720., uView.x / 900.), foot = (uView.y - 720. * u) / 2. + 430. * u, v = q.y / uView.y, k = 10. + 16. * v, gl = 0., rim = 0.;
    { float dx = (q.x - uView.x * .5 - 290. * u) / (150. * u), dy = (q.y - foot) / (30. * u), d = sqrt(dx * dx + dy * dy), hy = (q.y - foot + 170. * u) / (300. * u), h = dx * dx * .55 + hy * hy; gl += exp(-h * 2.2) * 34.; rim += exp(-(d - 1.) * (d - 1.) * 380.) * 150.; if (d < 1.) gl += 16.; }
    float n = fract(sin(dot(q, vec2(12.9898, 78.233))) * 43758.5453); o = vec4(vec3(k * .7 + gl * .55 + rim * .2 + n, k + gl * .8 + rim * .8 + n, k * 1.35 + gl + rim + n) / 255., 1);
}
//@final_fs
uniform sampler2D uSrc; uniform vec3 uOut; out vec4 o;               // Zielgröße, Helligkeit
void main() { o = vec4(pow(texture(uSrc, gl_FragCoord.xy / uOut.xy).rgb, vec3(uOut.z)), 1); }
//@end
