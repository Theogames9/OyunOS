/* Upscaler for old graphics cards without Vulkan (OpenGL 3.0 and GLX only).
 *
 * Loaded into a game with LD_PRELOAD. When the card is too slow, drawing that
 * is meant for the window goes to a smaller picture, which is enlarged with
 * the edge-adaptive filter of AMD FSR 1 (EASU, MIT licence) before it is
 * shown. The size is chosen while playing from the measured frame rate and is
 * remembered in the file named by OYUN_GL_STATE.
 */
#define _GNU_SOURCE
#include <GL/gl.h>
#include <GL/glext.h>
#include <GL/glx.h>
#include <dlfcn.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "tune.h"

#define API __attribute__((visibility("default")))

/* ------------------------------------------------------- real functions */

typedef void *(*dlsym_fn)(void *, const char *);

static dlsym_fn real_dlsym(void)
{
    static dlsym_fn fn;
    if (!fn) fn = (dlsym_fn)dlvsym(RTLD_NEXT, "dlsym", "GLIBC_2.34");
    if (!fn) fn = (dlsym_fn)dlvsym(RTLD_NEXT, "dlsym", "GLIBC_2.2.5");
    if (!fn) fn = (dlsym_fn)dlvsym(RTLD_NEXT, "dlsym", "GLIBC_2.0");
    return fn;
}

#define FUNCS(X) \
    X(void, glXSwapBuffers, (Display *, GLXDrawable)) \
    X(GLXContext, glXGetCurrentContext, (void)) \
    X(void, glXQueryDrawable, (Display *, GLXDrawable, int, unsigned *)) \
    X(void, glViewport, (GLint, GLint, GLsizei, GLsizei)) \
    X(void, glScissor, (GLint, GLint, GLsizei, GLsizei)) \
    X(void, glPushAttrib, (GLbitfield)) \
    X(void, glPopAttrib, (void)) \
    X(void, glGetIntegerv, (GLenum, GLint *)) \
    X(void, glGetBooleanv, (GLenum, GLboolean *)) \
    X(const GLubyte *, glGetString, (GLenum)) \
    X(void, glDrawBuffer, (GLenum)) \
    X(void, glReadBuffer, (GLenum)) \
    X(void, glReadPixels, (GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void *)) \
    X(void, glCopyTexImage2D, (GLenum, GLint, GLenum, GLint, GLint, GLsizei, GLsizei, GLint)) \
    X(void, glCopyTexSubImage2D, (GLenum, GLint, GLint, GLint, GLint, GLint, GLsizei, GLsizei)) \
    X(void, glEnable, (GLenum)) \
    X(void, glDisable, (GLenum)) \
    X(GLboolean, glIsEnabled, (GLenum)) \
    X(void, glColorMask, (GLboolean, GLboolean, GLboolean, GLboolean)) \
    X(void, glPolygonMode, (GLenum, GLenum)) \
    X(void, glDrawArrays, (GLenum, GLint, GLsizei)) \
    X(void, glGenTextures, (GLsizei, GLuint *)) \
    X(void, glDeleteTextures, (GLsizei, const GLuint *)) \
    X(void, glBindTexture, (GLenum, GLuint)) \
    X(void, glTexParameteri, (GLenum, GLenum, GLint)) \
    X(void, glTexImage2D, (GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void *)) \
    X(void, glActiveTexture, (GLenum)) \
    X(void, glDrawBuffers, (GLsizei, const GLenum *)) \
    X(void, glBindBuffer, (GLenum, GLuint)) \
    X(void, glBindSampler, (GLuint, GLuint)) \
    X(void, glBindFramebuffer, (GLenum, GLuint)) \
    X(void, glGenFramebuffers, (GLsizei, GLuint *)) \
    X(void, glDeleteFramebuffers, (GLsizei, const GLuint *)) \
    X(GLenum, glCheckFramebufferStatus, (GLenum)) \
    X(void, glFramebufferTexture2D, (GLenum, GLenum, GLenum, GLuint, GLint)) \
    X(void, glFramebufferRenderbuffer, (GLenum, GLenum, GLenum, GLuint)) \
    X(void, glBlitFramebuffer, (GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLbitfield, GLenum)) \
    X(void, glGenRenderbuffers, (GLsizei, GLuint *)) \
    X(void, glDeleteRenderbuffers, (GLsizei, const GLuint *)) \
    X(void, glBindRenderbuffer, (GLenum, GLuint)) \
    X(void, glRenderbufferStorage, (GLenum, GLenum, GLsizei, GLsizei)) \
    X(void, glGenVertexArrays, (GLsizei, GLuint *)) \
    X(void, glBindVertexArray, (GLuint)) \
    X(GLuint, glCreateShader, (GLenum)) \
    X(void, glShaderSource, (GLuint, GLsizei, const GLchar *const *, const GLint *)) \
    X(void, glCompileShader, (GLuint)) \
    X(GLuint, glCreateProgram, (void)) \
    X(void, glAttachShader, (GLuint, GLuint)) \
    X(void, glLinkProgram, (GLuint)) \
    X(void, glGetProgramiv, (GLuint, GLenum, GLint *)) \
    X(void, glUseProgram, (GLuint)) \
    X(GLint, glGetUniformLocation, (GLuint, const GLchar *)) \
    X(void, glUniform1i, (GLint, GLint)) \
    X(void, glUniform2f, (GLint, GLfloat, GLfloat)) \
    X(void, glProgramStringARB, (GLenum, GLenum, GLsizei, const void *))

static struct {
#define X(ret, name, args) ret (*name) args;
    FUNCS(X)
#undef X
    void (*(*get)(const GLubyte *))(void);
} R;

static void need(void)
{
    static int ready;
    if (ready) return;
    ready = 1;
    void *gl = dlopen("libGL.so.1", RTLD_LAZY | RTLD_GLOBAL);
    if (!gl) return;
    *(void **)&R.get = real_dlsym()(gl, "glXGetProcAddressARB");
#define X(ret, name, args) \
    *(void **)&R.name = real_dlsym()(gl, #name); \
    if (!R.name && R.get) \
        *(void **)&R.name = (void *)R.get((const GLubyte *)#name);
    FUNCS(X)
#undef X
}

/* ---------------------------------------------------------------- state */

static struct {
    int on, bad;                /* bad: this game cannot be scaled safely */
    GLXContext ctx;
    int w, h;                   /* window */
    float s;                    /* current scale */
    GLuint fbo, color, depth, vao, prog;
    GLint u_src, u_dst;
    int version, core;
    GLuint draw, read;          /* what the game believes is bound */
    GLint vp[4], sc[4];         /* what the game believes is set */
    struct { GLbitfield mask; GLint vp[4], sc[4]; } stack[32];
    int depth_of_stack;
} A;

static struct tune T;

static int on(void) { return A.on && R.glXGetCurrentContext() == A.ctx; }
static int px(int v) { return (int)lroundf(v * A.s); }

static void box(const GLint *b, void (*set)(GLint, GLint, GLsizei, GLsizei))
{
    if (A.draw) set(b[0], b[1], b[2], b[3]);
    else set(px(b[0]), px(b[1]), px(b[0] + b[2]) - px(b[0]),
             px(b[1] + b[3]) - px(b[1]));
}

static void apply(void)
{
    box(A.vp, R.glViewport);
    box(A.sc, R.glScissor);
}

static void rebind(void)
{
    R.glBindFramebuffer(GL_DRAW_FRAMEBUFFER, A.draw ? A.draw : A.fbo);
    R.glBindFramebuffer(GL_READ_FRAMEBUFFER, A.read ? A.read : A.fbo);
}

/* Give the game its real window back. */
static void off(void)
{
    if (!A.on) return;
    A.on = 0;
    R.glBindFramebuffer(GL_DRAW_FRAMEBUFFER, A.draw);
    R.glBindFramebuffer(GL_READ_FRAMEBUFFER, A.read);
    R.glViewport(A.vp[0], A.vp[1], A.vp[2], A.vp[3]);
    R.glScissor(A.sc[0], A.sc[1], A.sc[2], A.sc[3]);
}

static void unsafe(void)
{
    A.bad = 1;
    if (on()) off();
}

/* ------------------------------------------------------------- enlarging */

static const char *VERT =
    "void main(){vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);"
    "gl_Position=vec4(p*2.0-1.0,0.0,1.0);}\n";

static const char *FRAG =
    "uniform sampler2D tex;uniform vec2 src;uniform vec2 dst;out vec4 color;\n"
    "vec2 dir=vec2(0.0);float len=0.0;vec2 len2;float lob,clp;\n"
    "vec3 aC=vec3(0.0);float aW=0.0;\n"
    "vec3 at(vec2 p){return texelFetch(tex,ivec2(clamp(p,vec2(0.0),src-1.0)),0).rgb;}\n"
    "float lum(vec3 c){return c.g+0.5*(c.r+c.b);}\n"
    "void edge(float w,float a,float b,float c,float d,float e){\n"
    " float x=d-b,y=e-a;dir+=vec2(x,y)*w;\n"
    " float lx=clamp(abs(x)/max(max(abs(d-c),abs(c-b)),1e-5),0.0,1.0);\n"
    " float ly=clamp(abs(y)/max(max(abs(e-c),abs(c-a)),1e-5),0.0,1.0);\n"
    " len+=(lx*lx+ly*ly)*w;}\n"
    "void tap(vec2 o,vec3 c){\n"
    " vec2 v=vec2(dot(o,dir),dot(o,vec2(-dir.y,dir.x)))*len2;\n"
    " float d=min(dot(v,v),clp),b=0.4*d-1.0,a=lob*d-1.0;\n"
    " float w=(1.5625*b*b-0.5625)*a*a;aC+=c*w;aW+=w;}\n"
    "void main(){\n"
    " vec2 p=gl_FragCoord.xy*src/dst-0.5,q=floor(p);p-=q;\n"
    " vec3 b=at(q+vec2(0,-1)),c=at(q+vec2(1,-1)),e=at(q+vec2(-1,0)),f=at(q),\n"
    "  g=at(q+vec2(1,0)),h=at(q+vec2(2,0)),i=at(q+vec2(-1,1)),j=at(q+vec2(0,1)),\n"
    "  k=at(q+vec2(1,1)),l=at(q+vec2(2,1)),n=at(q+vec2(0,2)),o=at(q+vec2(1,2));\n"
    " float B=lum(b),C=lum(c),E=lum(e),F=lum(f),G=lum(g),H=lum(h),I=lum(i),\n"
    "  J=lum(j),K=lum(k),L=lum(l),N=lum(n),O=lum(o);\n"
    " edge((1.0-p.x)*(1.0-p.y),B,E,F,G,J);edge(p.x*(1.0-p.y),C,F,G,H,K);\n"
    " edge((1.0-p.x)*p.y,F,I,J,K,N);edge(p.x*p.y,G,J,K,L,O);\n"
    " float r=dot(dir,dir);dir=r<1.0/32768.0?vec2(1.0,0.0):dir*inversesqrt(r);\n"
    " len=len*0.5;len*=len;\n"
    " float s=1.0/max(abs(dir.x),abs(dir.y));\n"
    " len2=vec2(1.0+(s-1.0)*len,1.0-0.5*len);lob=0.5-0.29*len;clp=1.0/lob;\n"
    " tap(vec2(0,-1)-p,b);tap(vec2(1,-1)-p,c);tap(vec2(-1,0)-p,e);tap(-p,f);\n"
    " tap(vec2(1,0)-p,g);tap(vec2(2,0)-p,h);tap(vec2(-1,1)-p,i);tap(vec2(0,1)-p,j);\n"
    " tap(vec2(1,1)-p,k);tap(vec2(2,1)-p,l);tap(vec2(0,2)-p,n);tap(vec2(1,2)-p,o);\n"
    " vec3 lo=min(min(f,g),min(j,k)),hi=max(max(f,g),max(j,k));\n"
    " color=vec4(clamp(aC/aW,lo,hi),1.0);}\n";

static GLuint build(void)
{
    const char *version = A.version >= 32 ? "#version 150\n" : "#version 130\n";
    GLuint p = R.glCreateProgram();
    for (int i = 0; i < 2; i++) {
        const char *src[2] = { version, i ? FRAG : VERT };
        GLuint s = R.glCreateShader(i ? GL_FRAGMENT_SHADER : GL_VERTEX_SHADER);
        R.glShaderSource(s, 2, src, NULL);
        R.glCompileShader(s);
        R.glAttachShader(p, s);
    }
    R.glLinkProgram(p);
    GLint ok = 0;
    R.glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) return 0;
    A.u_src = R.glGetUniformLocation(p, "src");
    A.u_dst = R.glGetUniformLocation(p, "dst");
    return p;                   /* "tex" is unit 0 by default */
}

static const GLenum CAPS[] = {
    GL_SCISSOR_TEST, GL_BLEND, GL_DEPTH_TEST, GL_CULL_FACE, GL_STENCIL_TEST,
    GL_COLOR_LOGIC_OP, GL_FRAMEBUFFER_SRGB, GL_RASTERIZER_DISCARD,
    GL_SAMPLE_ALPHA_TO_COVERAGE, GL_CLIP_PLANE0, GL_CLIP_PLANE1,
    GL_CLIP_PLANE2, GL_CLIP_PLANE3, GL_CLIP_PLANE4, GL_CLIP_PLANE5,
    /* not in core contexts: */ GL_ALPHA_TEST, GL_POLYGON_STIPPLE };

/* Copy the small picture to the window. The filter needs a lot of state. */
static void enlarge(int filter)
{
    int count = sizeof CAPS / sizeof *CAPS - (A.core ? 2 : 0);
    int saved = filter ? count : 1;     /* a plain copy obeys only scissor */
    GLboolean caps[sizeof CAPS / sizeof *CAPS];
    for (int i = 0; i < saved; i++)
        if ((caps[i] = R.glIsEnabled(CAPS[i]))) R.glDisable(CAPS[i]);
    R.glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    R.glBindFramebuffer(GL_READ_FRAMEBUFFER, A.fbo);
    if (!filter) {
        R.glBlitFramebuffer(0, 0, px(A.w), px(A.h), 0, 0, A.w, A.h,
                            GL_COLOR_BUFFER_BIT, GL_LINEAR);
    } else {
        GLint prog, unit, tex, sampler = 0, vao, mode[2] = { GL_FILL, GL_FILL };
        GLboolean mask[4];
        R.glGetIntegerv(GL_CURRENT_PROGRAM, &prog);
        R.glGetIntegerv(GL_ACTIVE_TEXTURE, &unit);
        R.glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vao);
        R.glGetIntegerv(GL_POLYGON_MODE, mode);
        R.glGetBooleanv(GL_COLOR_WRITEMASK, mask);
        R.glActiveTexture(GL_TEXTURE0);
        R.glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex);
        if (A.version >= 33) {
            R.glGetIntegerv(GL_SAMPLER_BINDING, &sampler);
            R.glBindSampler(0, 0);
        }
        R.glBindTexture(GL_TEXTURE_2D, A.color);
        R.glColorMask(1, 1, 1, 1);
        R.glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        R.glViewport(0, 0, A.w, A.h);
        R.glUseProgram(A.prog);
        R.glUniform2f(A.u_src, px(A.w), px(A.h));
        R.glUniform2f(A.u_dst, A.w, A.h);
        R.glBindVertexArray(A.vao);
        R.glDrawArrays(GL_TRIANGLES, 0, 3);
        R.glBindVertexArray(vao);
        R.glUseProgram(prog);
        R.glPolygonMode(GL_FRONT_AND_BACK, mode[0]);
        R.glColorMask(mask[0], mask[1], mask[2], mask[3]);
        R.glBindTexture(GL_TEXTURE_2D, tex);
        if (A.version >= 33) R.glBindSampler(0, sampler);
        R.glActiveTexture(unit);
    }
    for (int i = 0; i < saved; i++) if (caps[i]) R.glEnable(CAPS[i]);
}

static int activate(int w, int h)
{
    GLint tex, rb, pbo, major = 0, minor = 0, profile = 0;
    const GLubyte *v = R.glGetString(GL_VERSION);
    if (!v || sscanf((const char *)v, "%d.%d", &major, &minor) != 2
        || major < 3 || !R.glGenVertexArrays || !R.glBlitFramebuffer)
        return 0;
    A.version = major * 10 + minor;
    if (A.version >= 32) R.glGetIntegerv(GL_CONTEXT_PROFILE_MASK, &profile);
    A.core = profile & GL_CONTEXT_CORE_PROFILE_BIT;
    R.glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, (GLint *)&A.draw);
    R.glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, (GLint *)&A.read);
    R.glGetIntegerv(GL_VIEWPORT, A.vp);
    R.glGetIntegerv(GL_SCISSOR_BOX, A.sc);
    R.glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex);
    R.glGetIntegerv(GL_RENDERBUFFER_BINDING, &rb);
    R.glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING, &pbo);
    if (A.ctx != R.glXGetCurrentContext()) {    /* nothing of ours exists */
        A.fbo = A.color = A.depth = A.vao = A.prog = 0;
        A.ctx = R.glXGetCurrentContext();
    }
    if (!A.vao) {
        R.glGenVertexArrays(1, &A.vao);
        A.prog = build();
    }
    if (A.fbo) {
        R.glDeleteFramebuffers(1, &A.fbo);
        R.glDeleteTextures(1, &A.color);
        R.glDeleteRenderbuffers(1, &A.depth);
    }
    A.w = w;
    A.h = h;
    if (pbo) R.glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
    R.glGenTextures(1, &A.color);
    R.glBindTexture(GL_TEXTURE_2D, A.color);
    R.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    R.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
    R.glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA,
                   GL_UNSIGNED_BYTE, NULL);
    R.glBindTexture(GL_TEXTURE_2D, tex);
    if (pbo) R.glBindBuffer(GL_PIXEL_UNPACK_BUFFER, pbo);
    R.glGenRenderbuffers(1, &A.depth);
    R.glBindRenderbuffer(GL_RENDERBUFFER, A.depth);
    R.glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, w, h);
    R.glBindRenderbuffer(GL_RENDERBUFFER, rb);
    R.glGenFramebuffers(1, &A.fbo);
    R.glBindFramebuffer(GL_FRAMEBUFFER, A.fbo);
    R.glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                             GL_TEXTURE_2D, A.color, 0);
    R.glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT,
                                GL_RENDERBUFFER, A.depth);
    A.on = 1;
    if (R.glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        off();
        return 0;
    }
    return 1;
}

/* ----------------------------------------------------- measuring, timing */

static double now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

static double number(const char *name, double fallback)
{
    const char *v = getenv(name);
    return v ? atof(v) : fallback;
}

static void save(double fps)
{
    const char *path = getenv("OYUN_GL_STATE");
    FILE *f = path ? fopen(path, "w") : NULL;
    if (!f) return;
    fprintf(f, "%d %d %d %.1f %d\n", T.step, T.target, T.top, fps, A.bad);
    fclose(f);
}

static void measure(void)
{
    static double window, begin, last, deadline;
    static int frames, saved;
    static double sum;
    double t = now();
    if (!last) {
        const char *path = getenv("OYUN_GL_STATE");
        FILE *f = path ? fopen(path, "r") : NULL;
        int step = 0, target = 60, top = 0;
        if (f) {
            if (fscanf(f, "%d %d %d", &step, &target, &top) != 3)
                step = top = 0, target = 60;
            fclose(f);
        }
        tune_start(&T, step, target, top);
        window = number("OYUN_GL_WINDOW", 4);
        if (!number("OYUN_GL_SCALE", 1)) A.bad = 1;
        begin = t + window;     /* the first seconds are loading */
    }
    if (T.target == 30) {       /* an even 30 looks better than 35 to 50 */
        if (deadline > t && deadline < t + 0.05) {
            struct timespec d = { 0, (long)((deadline - t) * 1e9) };
            nanosleep(&d, NULL);
            t = now();
        }
        deadline = (deadline > t - 0.03 ? deadline : t) + 1.0 / 30;
    }
    if (last && t - last > 0.5) {       /* a loading screen, not the card */
        begin = t;
        frames = 0;
    }
    last = t;
    if (t < begin) return;
    frames++;
    if (t - begin < window) return;
    double fps = (frames - 1) / (t - begin);
    int before = T.step * 100 + T.target;
    if (A.bad) {                /* only measure; oyun-optimizer decides */
        sum += fps;
        save(sum / ++saved);
    } else {
        tune(&T, fps);
        if (before != T.step * 100 + T.target || ++saved % 5 == 1) save(fps);
    }
    begin = t;
    frames = 1;
}

/* ------------------------------------------------- functions of the game */

API void glXSwapBuffers(Display *dpy, GLXDrawable d)
{
    need();
    if (on()) enlarge(A.prog && T.step < TUNE_LAST);
    measure();
    R.glXSwapBuffers(dpy, d);
    if (A.on && !on()) return;          /* another context's window */
    if (A.bad || T.step == 0) {
        off();
        return;
    }
    unsigned w = 0, h = 0;
    R.glXQueryDrawable(dpy, d, GLX_WIDTH, &w);
    R.glXQueryDrawable(dpy, d, GLX_HEIGHT, &h);
    if (w < 640 || h < 360) {
        off();
        return;
    }
    if (!A.on || A.w != (int)w || A.h != (int)h) {
        off();
        if (!activate(w, h)) {
            A.bad = 1;
            return;
        }
    }
    A.s = TUNE_SCALE[T.step];
    rebind();
    apply();
}

API void glViewport(GLint x, GLint y, GLsizei w, GLsizei h)
{
    need();
    if (!on()) { R.glViewport(x, y, w, h); return; }
    A.vp[0] = x; A.vp[1] = y; A.vp[2] = w; A.vp[3] = h;
    box(A.vp, R.glViewport);
}

API void glScissor(GLint x, GLint y, GLsizei w, GLsizei h)
{
    need();
    if (!on()) { R.glScissor(x, y, w, h); return; }
    A.sc[0] = x; A.sc[1] = y; A.sc[2] = w; A.sc[3] = h;
    box(A.sc, R.glScissor);
}

API void glPushAttrib(GLbitfield mask)
{
    need();
    R.glPushAttrib(mask);
    if (!on()) return;
    int i = A.depth_of_stack++;
    if (i < 0 || i >= 32) return;
    A.stack[i].mask = mask;
    memcpy(A.stack[i].vp, A.vp, sizeof A.vp);
    memcpy(A.stack[i].sc, A.sc, sizeof A.sc);
}

API void glPopAttrib(void)
{
    need();
    R.glPopAttrib();
    if (!on() || A.depth_of_stack <= 0) return;
    int i = --A.depth_of_stack;
    if (i >= 32) return;
    if (A.stack[i].mask & GL_VIEWPORT_BIT) memcpy(A.vp, A.stack[i].vp, sizeof A.vp);
    if (A.stack[i].mask & GL_SCISSOR_BIT) memcpy(A.sc, A.stack[i].sc, sizeof A.sc);
    apply();
}

API void glBindFramebuffer(GLenum target, GLuint fb)
{
    need();
    if (!on()) { R.glBindFramebuffer(target, fb); return; }
    if (target != GL_READ_FRAMEBUFFER) A.draw = fb;
    if (target != GL_DRAW_FRAMEBUFFER) A.read = fb;
    R.glBindFramebuffer(target, fb ? fb : A.fbo);
    apply();
}

API void glDeleteFramebuffers(GLsizei n, const GLuint *ids)
{
    need();
    R.glDeleteFramebuffers(n, ids);
    if (!on()) return;
    for (GLsizei i = 0; i < n; i++) {
        if (ids[i] && ids[i] == A.draw) A.draw = 0;
        if (ids[i] && ids[i] == A.read) A.read = 0;
    }
    rebind();
    apply();
}

API void glGetIntegerv(GLenum what, GLint *out)
{
    need();
    R.glGetIntegerv(what, out);
    if (!on()) return;
    if (what == GL_VIEWPORT) memcpy(out, A.vp, sizeof A.vp);
    else if (what == GL_SCISSOR_BOX) memcpy(out, A.sc, sizeof A.sc);
    else if (what == GL_DRAW_FRAMEBUFFER_BINDING) *out = A.draw;
    else if (what == GL_READ_FRAMEBUFFER_BINDING) *out = A.read;
    else if (((what == GL_DRAW_BUFFER && !A.draw)
              || (what == GL_READ_BUFFER && !A.read)) && *out)
        *out = GL_BACK;
}

/* The window's buffers have other names in our picture. */
static GLenum buffer(GLenum b)
{
    return b == GL_NONE ? GL_NONE : GL_COLOR_ATTACHMENT0;
}

API void glDrawBuffer(GLenum b)
{
    need();
    R.glDrawBuffer(on() && !A.draw ? buffer(b) : b);
}

API void glReadBuffer(GLenum b)
{
    need();
    R.glReadBuffer(on() && !A.read ? buffer(b) : b);
}

API void glDrawBuffers(GLsizei n, const GLenum *list)
{
    need();
    if (on() && !A.draw && n > 0) R.glDrawBuffer(buffer(list[0]));
    else R.glDrawBuffers(n, list);
}

/* Reading the window back needs the full size. */
static int full_size(void)
{
    if (!on() || A.read) return 0;
    enlarge(0);
    R.glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    return 1;
}

API void glReadPixels(GLint x, GLint y, GLsizei w, GLsizei h, GLenum format,
                      GLenum type, void *out)
{
    need();
    int full = format != GL_DEPTH_COMPONENT && format != GL_STENCIL_INDEX
        && format != GL_DEPTH_STENCIL && full_size();
    R.glReadPixels(x, y, w, h, format, type, out);
    if (full) rebind();
}

API void glCopyTexImage2D(GLenum t, GLint level, GLenum f, GLint x, GLint y,
                          GLsizei w, GLsizei h, GLint border)
{
    need();
    int full = full_size();
    R.glCopyTexImage2D(t, level, f, x, y, w, h, border);
    if (full) rebind();
}

API void glCopyTexSubImage2D(GLenum t, GLint level, GLint xo, GLint yo,
                             GLint x, GLint y, GLsizei w, GLsizei h)
{
    need();
    int full = full_size();
    R.glCopyTexSubImage2D(t, level, xo, yo, x, y, w, h);
    if (full) rebind();
}

API void glBlitFramebuffer(GLint a, GLint b, GLint c, GLint d, GLint e, GLint f,
                           GLint g, GLint h, GLbitfield mask, GLenum filter)
{
    need();
    if (on() && !A.draw && A.read) {
        GLint samples = 0;      /* those cannot be copied to another size */
        R.glBindFramebuffer(GL_DRAW_FRAMEBUFFER, A.read);
        R.glGetIntegerv(GL_SAMPLES, &samples);
        R.glBindFramebuffer(GL_DRAW_FRAMEBUFFER, A.fbo);
        if (samples) unsafe();
    }
    if (on() && !A.read) { a = px(a); b = px(b); c = px(c); d = px(d); }
    if (on() && !A.draw) { e = px(e); f = px(f); g = px(g); h = px(h); }
    if (on() && !A.draw != !A.read && mask == GL_COLOR_BUFFER_BIT)
        filter = GL_LINEAR;
    R.glBlitFramebuffer(a, b, c, d, e, f, g, h, mask, filter);
}

/* A shader that knows its position in the window would see the wrong size. */
API void glShaderSource(GLuint shader, GLsizei n, const GLchar *const *text,
                        const GLint *length)
{
    need();
    for (GLsizei i = 0; i < n && !A.bad; i++) {
        size_t size = length && length[i] >= 0 ? (size_t)length[i]
                                               : strlen(text[i]);
        if (memmem(text[i], size, "gl_FragCoord", 12)) unsafe();
    }
    R.glShaderSource(shader, n, text, length);
}

API void glProgramStringARB(GLenum target, GLenum format, GLsizei n,
                            const void *text)
{
    need();
    if (memmem(text, n, "fragment.position", 17)) unsafe();
    R.glProgramStringARB(target, format, n, text);
}

/* ---------------------------------------- every way to find a function */

API void (*glXGetProcAddressARB(const GLubyte *name))(void);
API void (*glXGetProcAddress(const GLubyte *name))(void);

static void *hook(const char *name)
{
    static const struct { const char *name; void *fn; } table[] = {
#define H(f) { #f, (void *)f }
        H(glXSwapBuffers), H(glViewport), H(glScissor), H(glPushAttrib),
        H(glPopAttrib), H(glBindFramebuffer), H(glDeleteFramebuffers),
        H(glGetIntegerv), H(glDrawBuffer), H(glReadBuffer), H(glDrawBuffers),
        H(glReadPixels), H(glCopyTexImage2D), H(glCopyTexSubImage2D),
        H(glBlitFramebuffer), H(glShaderSource), H(glProgramStringARB),
        H(glXGetProcAddress), H(glXGetProcAddressARB),
        { "glBindFramebufferEXT", (void *)glBindFramebuffer },
        { "glDeleteFramebuffersEXT", (void *)glDeleteFramebuffers },
        { "glBlitFramebufferEXT", (void *)glBlitFramebuffer },
        { "glDrawBuffersARB", (void *)glDrawBuffers },
        { "glShaderSourceARB", (void *)glShaderSource },
    };
    if (name && name[0] == 'g' && name[1] == 'l')
        for (size_t i = 0; i < sizeof table / sizeof *table; i++)
            if (!strcmp(name, table[i].name)) return table[i].fn;
    return NULL;
}

API void (*glXGetProcAddressARB(const GLubyte *name))(void)
{
    need();
    void *fn = hook((const char *)name);
    return fn ? (void (*)(void))fn : R.get ? R.get(name) : NULL;
}

API void (*glXGetProcAddress(const GLubyte *name))(void)
{
    return glXGetProcAddressARB(name);
}

API void *dlsym(void *handle, const char *name)
{
    /* RTLD_NEXT depends on the caller, so this must stay a tail call. */
    if (handle != RTLD_NEXT) {
        void *fn = hook(name);
        if (fn) return fn;
    }
    return real_dlsym()(handle, name);
}
