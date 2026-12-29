/* A small game for testing glscale.so: slow pixels, four coloured corners.
 * Finds its functions the way SDL does. Prints the frame rate and checks what
 * the window really shows. "coord" as argument uses gl_FragCoord instead. */
#include <GL/gl.h>
#include <GL/glx.h>
#include <X11/Xutil.h>
#include <dlfcn.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static double now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

int main(int argc, char **argv)
{
    int coord = argc > 1 && !strcmp(argv[1], "coord");
    double seconds = argc > 2 ? atof(argv[2]) : 15;
    int W = 1280, H = 720, bad = 0;
    Display *d = XOpenDisplay(NULL);
    int attr[] = { GLX_RGBA, GLX_DOUBLEBUFFER, GLX_DEPTH_SIZE, 24, None };
    XVisualInfo *vi = glXChooseVisual(d, DefaultScreen(d), attr);
    XSetWindowAttributes a = { .colormap = XCreateColormap(
        d, DefaultRootWindow(d), vi->visual, AllocNone) };
    Window w = XCreateWindow(d, DefaultRootWindow(d), 0, 0, W, H, 0, vi->depth,
                             InputOutput, vi->visual, CWColormap, &a);
    XMapWindow(d, w);
    glXMakeCurrent(d, w, glXCreateContext(d, vi, NULL, True));

    void *gl = dlopen("libGL.so.1", RTLD_NOW);
    void *(*get)(const char *) = (void *(*)(const char *))
        dlsym(gl, "glXGetProcAddressARB");
    void (*swap)(Display *, GLXDrawable) = (void (*)(Display *, GLXDrawable))
        dlsym(gl, "glXSwapBuffers");
#define GET(ret, name, args) ret (*name) args = (ret (*) args)get("gl" #name)
    GET(GLuint, CreateShader, (GLenum));
    GET(void, ShaderSource, (GLuint, GLsizei, const char **, const GLint *));
    GET(void, CompileShader, (GLuint));
    GET(GLuint, CreateProgram, (void));
    GET(void, AttachShader, (GLuint, GLuint));
    GET(void, LinkProgram, (GLuint));
    GET(void, UseProgram, (GLuint));
    const char *src =
        "uniform int n;varying vec2 at;void main(){float x=0.0;"
        "for(int i=0;i<60;i++)x+=sin(x+at.x*float(i));"
        "gl_FragColor=vec4(at.x>0.0?1.0:0.0,at.y>0.0?1.0:0.0,x>1e9?1.0:0.0,1.0);}";
    const char *src2 =
        "varying vec2 at;void main(){gl_FragColor=vec4("
        "gl_FragCoord.x>640.0?1.0:0.0,gl_FragCoord.y>360.0?1.0:0.0,0.0,1.0);}";
    const char *vert = "varying vec2 at;void main(){at=gl_Vertex.xy;"
                       "gl_Position=gl_Vertex;}";
    GLuint p = CreateProgram(), v = CreateShader(0x8B31),
           f = CreateShader(0x8B30);
    ShaderSource(v, 1, &vert, NULL); CompileShader(v); AttachShader(p, v);
    ShaderSource(f, 1, coord ? &src2 : &src, NULL); CompileShader(f);
    AttachShader(p, f); LinkProgram(p); UseProgram(p);
    glViewport(0, 0, W, H);     /* only once, like many games */

    double start = now(), mark = start;
    int frames = 0;
    while (now() - start < seconds) {
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glRectf(-1, -1, 1, 1);
        GLint vp[4];
        glGetIntegerv(GL_VIEWPORT, vp);
        if (vp[2] != W || vp[3] != H) bad |= 1;
        unsigned char px[4];
        glReadPixels(W - 9, H - 9, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
        if (px[0] < 250 || px[1] < 250) bad |= 2;
        swap(d, w);
        if (glGetError()) bad |= 4;
        frames++;
        if (now() - mark >= 1) {
            printf("%.1f ", frames / (now() - mark));
            fflush(stdout);
            frames = 0;
            mark = now();
        }
    }
    glFinish();
    XSync(d, False);
    XImage *im = XGetImage(d, w, 0, 0, W, H, AllPlanes, ZPixmap);
    for (int i = 0; i < 4; i++) {       /* X counts lines from the top */
        int x = i & 1 ? W * 3 / 4 : W / 4, y = i & 2 ? H / 4 : H * 3 / 4;
        unsigned long c = XGetPixel(im, x, y) & 0xffff00;
        unsigned long want = (i & 1 ? 0xff0000 : 0) | (i & 2 ? 0xff00 : 0);
        if (c != want) bad |= 8;
    }
    int x = 0;                  /* the edge between halves stays in place */
    while (x < W && !((XGetPixel(im, x, 9) >> 16) & 0x80)) x++;
    if (abs(x - W / 2) > 2) bad |= 16;
    printf("\nproblems: %d, edge at %d\n", bad, x);
    return bad;
}
