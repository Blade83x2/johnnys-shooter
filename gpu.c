/* GPU-Weg: zeichnet dieselben Bilder mit OpenGL 3.3 (Shader in shaders.glsl). Wird von main.c eingebunden.
 * Spielobjekte kommen über dieselben Aufrufe wie beim CPU-Weg (draw_mesh, draw_prims, draw_fx, draw_glows). */
__asm__(".section .rodata\nshaders:\n.incbin \"shaders.glsl\"\nshaders_end:\n.byte 0\n.previous\n");
extern const char shaders_src[] __asm__("shaders");
enum { G_HALL, G_MESH, G_PRIM, G_SCENE, G_SKY, G_GROUND, G_PART, G_GLOW, G_SELECT, G_FINAL, G_MARK, NPROG };
enum { T_TEX, T_LEAF, T_LABEL, T_DECAL, T_LIGHT, T_MIX, T_SHADE, T_SKY, NTEX };
typedef struct { float cam[4], axes[4], view[4], misc[4], blast[4], sun[4], sunc[4], amb[4], fog[4], site[4], house[3][4], fig[9][4], lamp[NLAMP][4], lampc[NLAMP][4], map[4]; } GGlob;
static struct {
    GLuint prog[NPROG], tex[NTEX], ubo, vmesh, vscene, vhall, vprim, vspot, vmark, vnone, bmesh, imesh, binst, bhall, bprim, bspot, bmark;
    GLuint fbo, rcol, rdep, rfbo, rtex, ofbo, otex; int w, h, smp, ow, oh, nhall, maxsmp, map; guint8 up[NT], leaves;
    GLint base[NMESH], first[NMESH], nsol[NMESH], ncard[NMESH], ifirst[NMESH], icount[NMESH], nearest;
    struct { GLint M, N, ro, F, sh, team, eye, L, hurt, fog, nd, du, dv, dn, ts, a2c, out, wind, bend; } u[NPROG];
} g;
static char gpu_name[128], gpu_why[256];

static GLuint gl_shader(GLenum type, const char *const *part, int n) {
    char *src = NULL; GString *s = g_string_new(NULL);
    for (int i = 0; i < n; i++) {
        char *key = g_strdup_printf("//@%s\n", part[i]); const char *a = strstr(shaders_src, key); if (!a) { g_snprintf(gpu_why, sizeof gpu_why, "Shader %s fehlt", part[i]); g_free(key); g_string_free(s, TRUE); return 0; }
        a += strlen(key); const char *e = strstr(a, "//@"); g_string_append_len(s, a, e - a); g_free(key);
    }
    src = g_string_free(s, FALSE); GLuint q = glCreateShader(type); const char *c = src; glShaderSource(q, 1, &c, NULL); glCompileShader(q); g_free(src);
    GLint ok; glGetShaderiv(q, GL_COMPILE_STATUS, &ok);
    if (!ok) { char log[2000]; glGetShaderInfoLog(q, sizeof log, NULL, log); g_printerr("Shader %s: %s\n", part[n - 1], log); g_snprintf(gpu_why, sizeof gpu_why, "Shader %s lässt sich nicht übersetzen", part[n - 1]); glDeleteShader(q); return 0; }
    return q;
}
static gboolean gl_programs(void) {
    static const struct { const char *vs, *fs; } P_[NPROG] = {{"hall_vs", "hall_fs"}, {"mesh_vs", "mesh_fs"}, {"prim_vs", "prim_fs"}, {"scene_vs", "scene_fs"}, {"full_vs", "sky_fs"}, {"ground_vs", "ground_fs"}, {"spot_vs", "part_fs"}, {"spot_vs", "glow_fs"}, {"full_vs", "select_fs"}, {"full_vs", "final_fs"}, {"mark_vs", "mark_fs"}};
    static const char *TN[NTEX] = {"uTex", "uLeaf", "uLabel", "uDecal", "uLight", "uMix", "uShade", "uSky"};
    for (int i = 0; i < NPROG; i++) {
        const char *v[] = {"common", P_[i].vs}, *f[] = {"common", "tex", "metal", "skyfn", P_[i].fs}; GLuint a = gl_shader(GL_VERTEX_SHADER, v, 2), b = a ? gl_shader(GL_FRAGMENT_SHADER, f, 5) : 0; if (!b) return FALSE;
        GLuint p = g.prog[i] = glCreateProgram(); glAttachShader(p, a); glAttachShader(p, b); glLinkProgram(p); glDeleteShader(a); glDeleteShader(b); GLint ok; glGetProgramiv(p, GL_LINK_STATUS, &ok);
        if (!ok) { char log[1000]; glGetProgramInfoLog(p, sizeof log, NULL, log); g_printerr("%s: %s\n", P_[i].fs, log); g_snprintf(gpu_why, sizeof gpu_why, "Shader %s lässt sich nicht binden", P_[i].fs); return FALSE; }
        GLuint k = glGetUniformBlockIndex(p, "Globals"); if (k != GL_INVALID_INDEX) glUniformBlockBinding(p, k, 0);
        glUseProgram(p); for (int t = 0; t < NTEX; t++) { GLint l = glGetUniformLocation(p, TN[t]); if (l >= 0) glUniform1i(l, t); }
        GLint l = glGetUniformLocation(p, "uSrc"); if (l >= 0) glUniform1i(l, NTEX);
        #define UL(f, n) g.u[i].f = glGetUniformLocation(p, n)
        UL(M, "uM"); UL(N, "uN"); UL(ro, "uRo"); UL(F, "uF"); UL(sh, "uScHor"); UL(team, "uTeam"); UL(eye, "uEye"); UL(L, "uL"); UL(hurt, "uHurt"); UL(fog, "uFogOn"); UL(nd, "uND"); UL(du, "uDu"); UL(dv, "uDv"); UL(dn, "uDn"); UL(ts, "uTs"); UL(a2c, "uA2C"); UL(out, "uOut"); UL(wind, "uWind"); UL(bend, "uBend");
        #undef UL
    }
    return TRUE;
}
static void gl_param(GLenum t, GLint min, GLint wrap, float aniso) {
    glTexParameteri(t, GL_TEXTURE_MIN_FILTER, min); glTexParameteri(t, GL_TEXTURE_MAG_FILTER, GL_LINEAR); glTexParameteri(t, GL_TEXTURE_WRAP_S, wrap); glTexParameteri(t, GL_TEXTURE_WRAP_T, wrap);
    if (aniso > 1 && epoxy_has_gl_extension("GL_EXT_texture_filter_anisotropic")) { float mx = 1; glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT, &mx); glTexParameterf(t, GL_TEXTURE_MAX_ANISOTROPY_EXT, fminf(aniso, mx)); }
}
static void gl_bind(int t, GLenum kind) { glActiveTexture(GL_TEXTURE0 + t); glBindTexture(kind, g.tex[t]); }
static void gl_attr_mesh(void) {
    glBindBuffer(GL_ARRAY_BUFFER, g.bmesh); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g.imesh); for (int i = 0; i < 4; i++) glEnableVertexAttribArray(i);
    glVertexAttribPointer(0, 3, GL_FLOAT, 0, sizeof(MVert), (void *)offsetof(MVert, p)); glVertexAttribPointer(1, 3, GL_BYTE, 1, sizeof(MVert), (void *)offsetof(MVert, n));
    glVertexAttribIPointer(2, 1, GL_UNSIGNED_BYTE, sizeof(MVert), (void *)offsetof(MVert, mat)); glVertexAttribPointer(3, 4, GL_UNSIGNED_BYTE, 1, sizeof(MVert), (void *)offsetof(MVert, c));
}
static void gl_meshes(void) {                                       // alle Modelle in einen Puffer; Blattkarten stehen jeweils am Ende
    int nv = 0, ni = 0; for (int i = 0; i < NMESH; i++) { g.base[i] = nv; g.first[i] = ni; nv += mesh[i].nv; ni += mesh[i].ni; }
    glGenBuffers(1, &g.bmesh); glGenBuffers(1, &g.imesh); glGenVertexArrays(1, &g.vmesh); glBindVertexArray(g.vmesh); glBindBuffer(GL_ARRAY_BUFFER, g.bmesh); glBufferData(GL_ARRAY_BUFFER, nv * sizeof(MVert), NULL, GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g.imesh); glBufferData(GL_ELEMENT_ARRAY_BUFFER, ni * 4, NULL, GL_STATIC_DRAW);
    for (int i = 0; i < NMESH; i++) {
        glBufferSubData(GL_ARRAY_BUFFER, g.base[i] * sizeof(MVert), mesh[i].nv * sizeof(MVert), mesh[i].v); glBufferSubData(GL_ELEMENT_ARRAY_BUFFER, g.first[i] * 4, mesh[i].ni * 4, mesh[i].i);
        int k = 0; while (k < mesh[i].ni && !(mesh[i].v[mesh[i].i[k]].mat >= 8 && mesh[i].v[mesh[i].i[k]].mat <= 11)) k += 3;
        g.nsol[i] = k; g.ncard[i] = mesh[i].ni - k;
    }
    gl_attr_mesh(); glGenVertexArrays(1, &g.vscene); glBindVertexArray(g.vscene); gl_attr_mesh(); glGenBuffers(1, &g.binst); for (int i = 4; i < 6; i++) { glEnableVertexAttribArray(i); glVertexAttribDivisor(i, 1); }
}
static void gl_hall(void) {                                         // Wände zur freien Seite, Boden, Decke
    GArray *a = g_array_new(FALSE, FALSE, 4); const char (*m)[MXW + 1] = cmap->row;
    #define V7(x, y, z, nx, ny, nz, t) do { float v_[7] = {x, y, z, nx, ny, nz, t}; g_array_append_vals(a, v_, 7); } while (0)
    #define QUAD(ax, ay, az, bx, by, bz, cx_, cy_, cz_, dx, dy, dz, nx, ny, nz, t) do { V7(ax, ay, az, nx, ny, nz, t); V7(bx, by, bz, nx, ny, nz, t); V7(cx_, cy_, cz_, nx, ny, nz, t); V7(ax, ay, az, nx, ny, nz, t); V7(cx_, cy_, cz_, nx, ny, nz, t); V7(dx, dy, dz, nx, ny, nz, t); } while (0)
    for (int j = 0; j < MH; j++) for (int i = 0; i < MW; i++) if (m[j][i] != '.') for (int k = 0; k < 4; k++) {
        int x = i + NB[k][0], y = j + NB[k][1]; if (x < 0 || y < 0 || x >= MW || y >= MH || m[y][x] != '.') continue;
        float t = m[j][i] == '#' ? 0 : m[j][i] == 'B' ? 1 : m[j][i] == 'M' ? 2 : 3, nx = NB[k][0], ny = NB[k][1], x0 = nx ? i + (nx > 0) : i, x1 = nx ? x0 : i + 1, y0 = ny ? j + (ny > 0) : j, y1 = ny ? y0 : j + 1;
        QUAD(x0, y0, 0, x1, y1, 0, x1, y1, CEIL, x0, y0, CEIL, nx, ny, 0, t);
    }
    QUAD(0, 0, 0, MW, 0, 0, MW, MH, 0, 0, MH, 0, 0, 0, 1, 4); QUAD(0, 0, CEIL, MW, 0, CEIL, MW, MH, CEIL, 0, MH, CEIL, 0, 0, -1, 5);
    #undef QUAD
    #undef V7
    g.nhall = a->len / 7; if (!g.vhall) { glGenVertexArrays(1, &g.vhall); glGenBuffers(1, &g.bhall); } glBindVertexArray(g.vhall); glBindBuffer(GL_ARRAY_BUFFER, g.bhall); glBufferData(GL_ARRAY_BUFFER, a->len * 4, a->data, GL_STATIC_DRAW); g_array_free(a, TRUE);
    glEnableVertexAttribArray(0); glEnableVertexAttribArray(1); glEnableVertexAttribArray(2); glVertexAttribPointer(0, 3, GL_FLOAT, 0, 28, (void *)0); glVertexAttribPointer(1, 3, GL_FLOAT, 0, 28, (void *)12); glVertexAttribPointer(2, 1, GL_FLOAT, 0, 28, (void *)24);
}
/* Einmal je OpenGL-Kontext. FALSE = GPU nicht brauchbar, Grund in gpu_why */
static gboolean gl_init(void) {
    memset(&g, 0, sizeof g); g.map = -1; g_strlcpy(gpu_name, (const char *)glGetString(GL_RENDERER), sizeof gpu_name); GLint sz = 0, ly = 0;
    if (epoxy_gl_version() < 33 || !epoxy_is_desktop_gl()) { g_snprintf(gpu_why, sizeof gpu_why, "OpenGL 3.3 fehlt (vorhanden: %d.%d)", epoxy_gl_version() / 10, epoxy_gl_version() % 10); return FALSE; }
    if (strstr(gpu_name, "llvmpipe") || strstr(gpu_name, "softpipe") || strstr(gpu_name, "SWR")) { g_strlcpy(gpu_why, "Treiber rechnet nur auf dem Prozessor", sizeof gpu_why); return FALSE; }
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &sz); glGetIntegerv(GL_MAX_ARRAY_TEXTURE_LAYERS, &ly); glGetIntegerv(GL_MAX_SAMPLES, &g.maxsmp); if (sz < SKW || ly < NT) { g_strlcpy(gpu_why, "Grafikkarte unterstützt keine großen Texturen", sizeof gpu_why); return FALSE; }
    while (glGetError()) {}
    if (!gl_programs()) return FALSE;
    glGenTextures(NTEX, g.tex); glPixelStorei(GL_UNPACK_ALIGNMENT, 1); glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    gl_bind(T_TEX, GL_TEXTURE_2D_ARRAY); for (int k = 0; k < MIPS; k++) glTexImage3D(GL_TEXTURE_2D_ARRAY, k, GL_RGBA8, TS >> k, TS >> k, NT, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    gl_param(GL_TEXTURE_2D_ARRAY, GL_LINEAR_MIPMAP_LINEAR, GL_REPEAT, 8); glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAX_LEVEL, MIPS - 1);
    gl_bind(T_LABEL, GL_TEXTURE_2D_ARRAY); glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_RGBA8, LW, LH, NLAB, 0, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, NULL);
    for (int i = 0; i < NLAB; i++) glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, i, LW, LH, 1, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, lab[i][0]);
    glGenerateMipmap(GL_TEXTURE_2D_ARRAY); gl_param(GL_TEXTURE_2D_ARRAY, GL_LINEAR_MIPMAP_LINEAR, GL_CLAMP_TO_EDGE, 8);
    gl_bind(T_DECAL, GL_TEXTURE_2D_ARRAY); glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_R8, DS, DS, 2, 0, GL_RED, GL_UNSIGNED_BYTE, decal); glGenerateMipmap(GL_TEXTURE_2D_ARRAY); gl_param(GL_TEXTURE_2D_ARRAY, GL_LINEAR_MIPMAP_LINEAR, GL_CLAMP_TO_EDGE, 8);
    glGenBuffers(1, &g.ubo); glBindBuffer(GL_UNIFORM_BUFFER, g.ubo); glBufferData(GL_UNIFORM_BUFFER, sizeof(GGlob), NULL, GL_DYNAMIC_DRAW); gl_meshes(); glGenVertexArrays(1, &g.vnone);
    glGenVertexArrays(1, &g.vprim); glBindVertexArray(g.vprim); glGenBuffers(1, &g.bprim); glBindBuffer(GL_ARRAY_BUFFER, g.bprim); for (int i = 0; i < 3; i++) { glEnableVertexAttribArray(i); glVertexAttribPointer(i, i == 2 ? 4 : 3, GL_FLOAT, 0, 40, (void *)(gsize)(i * 12)); }
    glGenVertexArrays(1, &g.vspot); glBindVertexArray(g.vspot); glGenBuffers(1, &g.bspot); glBindBuffer(GL_ARRAY_BUFFER, g.bspot); for (int i = 0; i < 2; i++) { glEnableVertexAttribArray(i); glVertexAttribPointer(i, 4, GL_FLOAT, 0, 32, (void *)(gsize)(i * 16)); glVertexAttribDivisor(i, 1); }
    glGenVertexArrays(1, &g.vmark); glBindVertexArray(g.vmark); glGenBuffers(1, &g.bmark); glBindBuffer(GL_ARRAY_BUFFER, g.bmark); for (int i = 0; i < 2; i++) { glEnableVertexAttribArray(i); glVertexAttribPointer(i, 4, GL_FLOAT, 0, 32, (void *)(gsize)(i * 16)); }
    glGenFramebuffers(1, &g.fbo); glGenFramebuffers(1, &g.rfbo); glGenFramebuffers(1, &g.ofbo); glGenRenderbuffers(1, &g.rcol); glGenRenderbuffers(1, &g.rdep); glGenTextures(1, &g.rtex); glGenTextures(1, &g.otex);
    GLenum e = glGetError(); if (e) { g_snprintf(gpu_why, sizeof gpu_why, "OpenGL-Fehler 0x%x beim Einrichten", e); return FALSE; }
    return TRUE;
}
/* Neue Texturen und Daten der Karte hochladen (geschieht beim ersten Bild danach) */
static int inst_cmp(const void *a, const void *b) { return scn[*(const int *)a].mesh - scn[*(const int *)b].mesh; }
static void gl_upload(void) {
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1); glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    for (int t = 0; t < NT; t++) if (mip[t][0] && !g.up[t]) { gl_bind(T_TEX, GL_TEXTURE_2D_ARRAY); for (int k = 0; k < MIPS; k++) glTexSubImage3D(GL_TEXTURE_2D_ARRAY, k, 0, 0, t, TS >> k, TS >> k, 1, GL_RGBA, GL_UNSIGNED_BYTE, mip[t][k]); g.up[t] = 1; }
    if (g.map == map_gen) return;
    g.map = map_gen;
    if (!OUTSIDE) { glPixelStorei(GL_UNPACK_ROW_LENGTH, MXW * LM); gl_bind(T_LIGHT, GL_TEXTURE_2D); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB16F, MW * LM, MH * LM, 0, GL_RGB, GL_FLOAT, lm); gl_param(GL_TEXTURE_2D, GL_LINEAR, GL_CLAMP_TO_EDGE, 1); glPixelStorei(GL_UNPACK_ROW_LENGTH, 0); gl_hall(); }
    if (!OUTSIDE || !gmix) return;
    if (!g.leaves) { g.leaves = 1; gl_bind(T_LEAF, GL_TEXTURE_2D_ARRAY); for (int m = 0; m < 7; m++) { glTexImage3D(GL_TEXTURE_2D_ARRAY, m, GL_RGBA8, 512 >> m, 512 >> m, 4, 0, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, NULL); for (int i = 0; i < 4; i++) glTexSubImage3D(GL_TEXTURE_2D_ARRAY, m, 0, 0, i, 512 >> m, 512 >> m, 1, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, leaf[i][m]); } gl_param(GL_TEXTURE_2D_ARRAY, GL_LINEAR_MIPMAP_LINEAR, GL_CLAMP_TO_EDGE, 4); glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAX_LEVEL, 6); }
    gl_bind(T_MIX, GL_TEXTURE_2D); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, GWN, GWN, 0, GL_RGBA, GL_UNSIGNED_BYTE, gmix); gl_param(GL_TEXTURE_2D, GL_LINEAR, GL_CLAMP_TO_EDGE, 1);
    guint8 *b = g_malloc(SHN * SHN * 4); for (int i = 0; i < SHN * SHN; i++) { b[i * 4] = shsun[i]; b[i * 4 + 1] = shamb[i]; b[i * 4 + 2] = soil[i]; b[i * 4 + 3] = 255; } gl_bind(T_SHADE, GL_TEXTURE_2D); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, SHN, SHN, 0, GL_RGBA, GL_UNSIGNED_BYTE, b); gl_param(GL_TEXTURE_2D, GL_LINEAR, GL_CLAMP_TO_EDGE, 1); g_free(b);
    gl_bind(T_SKY, GL_TEXTURE_2D); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, SKW, SKH, 0, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, sky); gl_param(GL_TEXTURE_2D, GL_LINEAR, GL_REPEAT, 1); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    int *o = g_new(int, ninst); float *d = g_new(float, ninst * 8); for (int i = 0; i < ninst; i++) o[i] = i;
    qsort(o, ninst, sizeof *o, inst_cmp); memset(g.icount, 0, sizeof g.icount);
    for (int i = 0; i < ninst; i++) { const Inst *s = &scn[o[i]]; float *q = d + i * 8; if (!g.icount[s->mesh]++) g.ifirst[s->mesh] = i; q[0] = s->x; q[1] = s->y; q[2] = s->z; q[3] = s->yaw; q[4] = s->sc; q[5] = s->tint; q[6] = s->house ? 1 : s->moss ? 2 : 0; q[7] = fmodf(s->x * 3.7f + s->y * 1.3f, 5) + 5; }
    glBindBuffer(GL_ARRAY_BUFFER, g.binst); glBufferData(GL_ARRAY_BUFFER, ninst * 32, d, GL_STATIC_DRAW); g_free(o); g_free(d);
}
static gboolean gl_target(int ow, int oh) {                         // Bildspeicher an Größe und Kantenglättung anpassen
    int s = MIN(cfg_aa ? 4 : 0, g.maxsmp); if (g.w == W && g.h == H && g.smp == s && g.ow == ow && g.oh == oh) return TRUE;
    g.w = W; g.h = H; g.smp = s; g.ow = ow; g.oh = oh; glActiveTexture(GL_TEXTURE0 + NTEX);
    glBindRenderbuffer(GL_RENDERBUFFER, g.rcol); glRenderbufferStorageMultisample(GL_RENDERBUFFER, s, GL_RGBA8, W, H); glBindRenderbuffer(GL_RENDERBUFFER, g.rdep); glRenderbufferStorageMultisample(GL_RENDERBUFFER, s, GL_DEPTH_COMPONENT32F, W, H);
    for (int i = 0; i < 2; i++) { glBindTexture(GL_TEXTURE_2D, i ? g.otex : g.rtex); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, i ? ow : W, i ? oh : H, 0, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, NULL); gl_param(GL_TEXTURE_2D, GL_LINEAR, GL_CLAMP_TO_EDGE, 1); }
    gboolean ok = TRUE; glBindFramebuffer(GL_FRAMEBUFFER, g.fbo); glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, g.rcol); glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, g.rdep); ok &= glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    glBindFramebuffer(GL_FRAMEBUFFER, g.rfbo); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g.rtex, 0); ok &= glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    glBindFramebuffer(GL_FRAMEBUFFER, g.ofbo); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g.otex, 0); ok &= glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    return ok;
}
static void gl_globals(void) {
    static const float LB[4] = {.8f, 1.2f, 4, 14}; GGlob q = {.cam = {cx0, cy0, cz0, HOR}, .axes = {cfx, cfy, crx, cry}, .view = {W, H, SC, fmodf(now_t, 3600)}, .misc = {flashl, LB[cfg_tex], cfg_tex == 0, cur_map}, .blast = {blast_x, blast_y, blast_t > 0 ? blast_t * blast_p : 0, OUTSIDE}, .sun = {env->sun.x, env->sun.y, env->sun.z, 0}, .site = {SITES[0][0], SITES[0][1], SITES[1][0], SITES[1][1]}};
    for (int k = 0; k < 3; k++) { q.sunc[k] = env->sc[k]; q.amb[k] = env->am[k]; q.fog[k] = env->fog[k]; if (cmap->house[k].x) { q.house[k][0] = cmap->house[k].x + 1.5f; q.house[k][1] = cmap->house[k].y + 1.5f; q.house[k][2] = 1; } }
    q.map[0] = MW; q.map[1] = MH; q.map[2] = SHN / (float)SHR; q.fog[3] = env->fd; for (int i = 0; i < NL; i++) { q.lamp[i][0] = lights[i].x + .5f; q.lamp[i][1] = lights[i].y + .5f; q.lampc[i][0] = lights[i].r; q.lampc[i][1] = lights[i].g; q.lampc[i][2] = lights[i].b; }
    int n = 0; if (OUTSIDE && gmix) EACH_ID(i) {
        Ent e = ent(i); if (!e.alive || (!is_ki(i) && !started) || n >= 9) continue;
        float am; sun_at(e.x, e.y, &q.fig[n][2], &am); q.fig[n][0] = e.x - env->sun.x / env->sun.z * e.z; q.fig[n++][1] = e.y - env->sun.y / env->sun.z * e.z;
    }
    glBindBuffer(GL_UNIFORM_BUFFER, g.ubo); glBufferData(GL_UNIFORM_BUFFER, sizeof q, &q, GL_STREAM_DRAW); glBindBufferBase(GL_UNIFORM_BUFFER, 0, g.ubo);
}
static void gl_begin(void) {
    gl_upload(); glBindFramebuffer(GL_FRAMEBUFFER, g.fbo); glViewport(0, 0, W, H); glDisable(GL_SCISSOR_TEST); glDisable(GL_STENCIL_TEST); glDisable(GL_BLEND); glDisable(GL_CULL_FACE); glColorMask(1, 1, 1, 1); glDepthMask(1); glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT); glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LESS); if (g.smp) glEnable(GL_MULTISAMPLE);
    for (int t = 0; t < NTEX; t++) gl_bind(t, t <= T_DECAL ? GL_TEXTURE_2D_ARRAY : GL_TEXTURE_2D);
}
static void gl_full(int p) { glUseProgram(g.prog[p]); glBindVertexArray(g.vnone); glDisable(GL_DEPTH_TEST); glDrawArrays(GL_TRIANGLES, 0, 3); glEnable(GL_DEPTH_TEST); }
static void gl_world(void) {
    gl_globals();
    if (!OUTSIDE) { glUseProgram(g.prog[G_HALL]); glBindVertexArray(g.vhall); glDrawArrays(GL_TRIANGLES, 0, g.nhall); return; }
    gl_full(G_SKY); glUseProgram(g.prog[G_SCENE]); glBindVertexArray(g.vscene); glBindBuffer(GL_ARRAY_BUFFER, g.binst); glFrontFace(GL_CW); glUniform1f(g.u[G_SCENE].a2c, g.smp > 0); glUniform4f(g.u[G_SCENE].wind, WIND[cur_map][0], WIND[cur_map][1], WIND[cur_map][2], 0);
    for (int pass = 0; pass < 2; pass++) {                          // erst feste Körper, dann Blätter mit weichen Rändern
        if (pass) { glDisable(GL_CULL_FACE); if (g.smp) glEnable(GL_SAMPLE_ALPHA_TO_COVERAGE); } else glEnable(GL_CULL_FACE);
        for (int i = NNAT; i < NMESH; i++) { int n = pass ? g.ncard[i] : g.nsol[i]; if (!g.icount[i] || !n) continue; float bq, bl; wind_bend(i, &bq, &bl); glUniform3f(g.u[G_SCENE].bend, bq, bl, bl > 0 ? .02f : .05f); for (int k = 0; k < 2; k++) glVertexAttribPointer(4 + k, 4, GL_FLOAT, 0, 32, (void *)(gsize)(g.ifirst[i] * 32 + k * 16)); glDrawElementsInstancedBaseVertex(GL_TRIANGLES, n, GL_UNSIGNED_INT, (void *)(gsize)((g.first[i] + (pass ? g.nsol[i] : 0)) * 4), g.icount[i], g.base[i]); }
    }
    glDisable(GL_SAMPLE_ALPHA_TO_COVERAGE); glUseProgram(g.prog[G_GROUND]); glBindVertexArray(g.vnone); glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}
static void gl_frame_uniforms(int p, const Frame *f) { glUniform3f(g.u[p].ro, f->ro.x, f->ro.y, f->ro.z); glUniform4f(g.u[p].F, f->fx, f->fy, f->rx, f->ry); glUniform2f(g.u[p].sh, SC, f->hor); glUniform3fv(g.u[p].L, 1, f->l); glUniform1f(g.u[p].hurt, f->hurt); }
static void gl_mesh(int id, const Xf *m, const Frame *f, const float *team, const float *eye) {
    static RCall k; float s2 = dot(m->x, m->x), sgn = dot(cross(m->x, m->y), m->z); set_decals(&k, id, m, sqrtf(s2), sgn > 0 ? 1 : -1); V3 X = vmul(m->x, 1 / s2), Y = vmul(m->y, 1 / dot(m->y, m->y)), Z = vmul(m->z, 1 / dot(m->z, m->z));
    const float M[16] = {m->x.x, m->x.y, m->x.z, 0, m->y.x, m->y.y, m->y.z, 0, m->z.x, m->z.y, m->z.z, 0, m->t.x, m->t.y, m->t.z, 1}, N[9] = {X.x, X.y, X.z, Y.x, Y.y, Y.z, Z.x, Z.y, Z.z};
    glUseProgram(g.prog[G_MESH]); glBindVertexArray(g.vmesh); gl_frame_uniforms(G_MESH, f); glUniformMatrix4fv(g.u[G_MESH].M, 1, 0, M); glUniformMatrix3fv(g.u[G_MESH].N, 1, 0, N); glUniform3fv(g.u[G_MESH].team, 1, team); glUniform3fv(g.u[G_MESH].eye, 1, eye); glUniform1f(g.u[G_MESH].fog, OUTSIDE && !studio); glUniform1i(g.u[G_MESH].nd, k.nd);
    if (k.nd) { float u[12], v[12], n[12]; for (int i = 0; i < k.nd; i++) { const Decal *d = &k.d[i]; memcpy(u + i * 4, &d->u, 12); u[i * 4 + 3] = d->u0; memcpy(v + i * 4, &d->v, 12); v[i * 4 + 3] = d->v0; memcpy(n + i * 4, &d->n, 12); n[i * 4 + 3] = d->id; } glUniform4fv(g.u[G_MESH].du, k.nd, u); glUniform4fv(g.u[G_MESH].dv, k.nd, v); glUniform4fv(g.u[G_MESH].dn, k.nd, n); }
    glEnable(GL_CULL_FACE); glFrontFace(sgn > 0 ? GL_CW : GL_CCW); glDrawElementsBaseVertex(GL_TRIANGLES, mesh[id].ni, GL_UNSIGNED_INT, (void *)(gsize)(g.first[id] * 4), g.base[id]); glDisable(GL_CULL_FACE);
}
static void gl_prims(const Prim *ps, int n, const Frame *f) {       // Quader, Kapseln und Kugeln als Dreiecke
    static GArray *a; if (!a) a = g_array_new(FALSE, FALSE, 4);
    g_array_set_size(a, 0);
    #define PV(p, n) do { V3 p_ = (p), n_ = (n); float v_[10] = {p_.x, p_.y, p_.z, n_.x, n_.y, n_.z, q->cr, q->cg, q->cb, q->e}; g_array_append_vals(a, v_, 10); } while (0)
    for (int i = 0; i < n; i++) {
        const Prim *q = &ps[i];
        if (q->k == BOX) {
            const float *lo = &q->a.x, *hi = &q->b.x;
            for (int ax = 0; ax < 3; ax++) for (int s = 0; s < 2; s++) { V3 c[4], nn = v3(0, 0, 0); (&nn.x)[ax] = s ? 1 : -1; for (int k = 0; k < 4; k++) { float *w = &c[k].x; w[ax] = s ? hi[ax] : lo[ax]; w[(ax + 1) % 3] = k == 1 || k == 2 ? hi[(ax + 1) % 3] : lo[(ax + 1) % 3]; w[(ax + 2) % 3] = k >= 2 ? hi[(ax + 2) % 3] : lo[(ax + 2) % 3]; } static const int o[6] = {0, 1, 2, 0, 2, 3}; for (int k = 0; k < 6; k++) PV(c[o[k]], nn); }
            continue;
        }
        if (q->k == TRI) { Prim m_ = *q; m_.e = -q->e - .001f; q = &m_; V3 nn = norm(cross(sub(q->b, q->a), sub(q->c, q->a))); if (dot(nn, sub(f->ro, q->a)) < 0) nn = vmul(nn, -1); PV(q->a, nn); PV(q->b, nn); PV(q->c, nn); PV(q->a, nn); PV(q->c, nn); PV(q->b, nn); continue; }
        V3 A = q->a, B = q->k == CAP ? q->b : q->a, d = sub(B, A), z = dot(d, d) > 1e-12f ? norm(d) : v3(0, 0, 1), x = norm(cross(fabsf(z.z) < .9f ? v3(0, 0, 1) : v3(1, 0, 0), z)), y = cross(z, x); const int SEG = q->r < .004f ? 5 : q->r < .018f ? 8 : 20, RG = q->r < .004f ? 4 : q->r < .018f ? 6 : 12;
        for (int j = 0; j < RG; j++) for (int k = 0; k < SEG; k++) {
            V3 p[4], nn[4]; for (int c = 0; c < 4; c++) { int J = j + (c >> 1); float h = PI * J / RG - PI / 2, w = 2 * PI * (k + (c & 1)) / SEG; nn[c] = vadd(vadd(vmul(x, cosf(h) * cosf(w)), vmul(y, cosf(h) * sinf(w))), vmul(z, sinf(h))); p[c] = vadd(J > RG / 2 || (J == RG / 2 && j == RG / 2 && c < 2) ? B : A, vmul(nn[c], q->r)); }
            PV(p[0], nn[0]); PV(p[1], nn[1]); PV(p[3], nn[3]); PV(p[0], nn[0]); PV(p[3], nn[3]); PV(p[2], nn[2]);
            if (j == RG / 2 && q->k == CAP) { V3 a0 = vadd(A, vmul(nn[0], q->r)), a1 = vadd(A, vmul(nn[1], q->r)); PV(a0, nn[0]); PV(a1, nn[1]); PV(p[1], nn[1]); PV(a0, nn[0]); PV(p[1], nn[1]); PV(p[0], nn[0]); }
        }
    }
    #undef PV
    glUseProgram(g.prog[G_PRIM]); glBindVertexArray(g.vprim); gl_frame_uniforms(G_PRIM, f); glUniform1f(g.u[G_PRIM].ts, f->ts); glBindBuffer(GL_ARRAY_BUFFER, g.bprim); glBufferData(GL_ARRAY_BUFFER, a->len * 4, a->data, GL_STREAM_DRAW); glDrawArrays(GL_TRIANGLES, 0, a->len / 10);
}
static void gl_spots(int p, const float *d, int n) {
    if (!n) return;
    glUseProgram(g.prog[p]); glBindVertexArray(g.vspot); glBindBuffer(GL_ARRAY_BUFFER, g.bspot); glBufferData(GL_ARRAY_BUFFER, n * 32, d, GL_STREAM_DRAW); glEnable(GL_BLEND); glDepthMask(0); if (p == G_GLOW) glBlendFunc(GL_ONE, GL_ONE); else glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, n); glDepthMask(1); glDisable(GL_BLEND);
}
static void gl_marks(const float *d, int n) {                       // Einschusslöcher: hellen den Untergrund auf oder dunkeln ihn ab
    if (!n) return;
    glUseProgram(g.prog[G_MARK]); glBindVertexArray(g.vmark); glBindBuffer(GL_ARRAY_BUFFER, g.bmark); glBufferData(GL_ARRAY_BUFFER, n * 32, d, GL_STREAM_DRAW); glEnable(GL_BLEND); glDepthMask(0); glBlendFunc(GL_DST_COLOR, GL_SRC_COLOR);
    glDrawArrays(GL_TRIANGLES, 0, n); glDepthMask(1); glDisable(GL_BLEND);
}
static void gl_parts(void) {
    static float d[G_N_ELEMENTS(parts) * 8]; int n = 0;
    for (int i = 0; i < pn; i++) {
        Part *q = &parts[i]; float x = q->x - cx0, y = q->y - cy0, D = x * cfx + y * cfy; if (D < .1f || (D < .5f && q->size > .08f)) continue;
        float s = fmaxf(.8f, q->size / D * SC), k = fminf(1, q->life / q->max * 1.6f); if (q->size > .08f && q->r < .3f) k *= .75f * clampf((q->max - q->life) * 2.2f, 0, 1);
        float *o = d + n++ * 8; o[0] = W * .5f + (x * crx + y * cry) / D * SC + .5f; o[1] = HOR - (q->z - cz0) / D * SC + .5f; o[2] = D; o[3] = s; o[4] = q->r; o[5] = q->g; o[6] = q->b; o[7] = k;
    }
    gl_spots(G_PART, d, n);
}
static void gl_glows(void) { float d[16 * 8] = {0}; for (int i = 0; i < nglow; i++) { d[i * 8] = glows[i].x; d[i * 8 + 1] = glows[i].y; d[i * 8 + 2] = fmaxf(.005f, glows[i].d); d[i * 8 + 3] = glows[i].r; } gl_spots(G_GLOW, d, nglow); nglow = 0; }
static void gl_select(void) { gl_globals(); gl_full(G_SELECT); }
/* Bild fertigstellen: Kantenglättung auflösen, auf Fenstergröße bringen, Helligkeit */
static void gl_end(void) {
    glBindFramebuffer(GL_READ_FRAMEBUFFER, g.fbo); glBindFramebuffer(GL_DRAW_FRAMEBUFFER, g.rfbo); glBlitFramebuffer(0, 0, W, H, 0, 0, W, H, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    glBindFramebuffer(GL_FRAMEBUFFER, g.ofbo); glViewport(0, 0, g.ow, g.oh); glActiveTexture(GL_TEXTURE0 + NTEX); glBindTexture(GL_TEXTURE_2D, g.rtex); glUseProgram(g.prog[G_FINAL]); glUniform3f(g.u[G_FINAL].out, g.ow, g.oh, 100.f / cfg_bri); gl_full(G_FINAL);
    glBindVertexArray(0); glUseProgram(0); glBindFramebuffer(GL_FRAMEBUFFER, 0); glActiveTexture(GL_TEXTURE0); glDisable(GL_DEPTH_TEST);
}
/* Nur für Tests: fertiges Bild zurücklesen (Zeilen von oben nach unten) */
static void gl_read(guint32 *o, int st) {
    glBindFramebuffer(GL_FRAMEBUFFER, g.ofbo); glPixelStorei(GL_PACK_ALIGNMENT, 4); guint32 *t = g_new(guint32, g.ow * g.oh); glReadPixels(0, 0, g.ow, g.oh, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, t);
    for (int y = 0; y < g.oh; y++) memcpy(o + y * st, t + (g.oh - 1 - y) * g.ow, g.ow * 4);
    g_free(t); glBindFramebuffer(GL_FRAMEBUFFER, 0);
}
static gboolean gl_offscreen(void) {                                // Kontext ohne Fenster für den Selbsttest
    if (!epoxy_has_egl_extension(EGL_NO_DISPLAY, "EGL_MESA_platform_surfaceless")) { g_strlcpy(gpu_why, "kein EGL ohne Fenster", sizeof gpu_why); return FALSE; }
    EGLDisplay d = eglGetPlatformDisplayEXT(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, NULL); if (!eglInitialize(d, NULL, NULL) || !eglBindAPI(EGL_OPENGL_API)) { g_strlcpy(gpu_why, "EGL startet nicht", sizeof gpu_why); return FALSE; }
    const EGLint a[] = {EGL_CONTEXT_MAJOR_VERSION, 3, EGL_CONTEXT_MINOR_VERSION, 3, EGL_CONTEXT_OPENGL_PROFILE_MASK, EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT, EGL_NONE}; EGLContext c = eglCreateContext(d, EGL_NO_CONFIG_KHR, EGL_NO_CONTEXT, a);
    if (c == EGL_NO_CONTEXT || !eglMakeCurrent(d, EGL_NO_SURFACE, EGL_NO_SURFACE, c)) { g_strlcpy(gpu_why, "kein OpenGL-3.3-Kontext", sizeof gpu_why); return FALSE; }
    return gl_init();
}
