/* Chooses the picture size from the measured frame rate. No OpenGL here, so
 * that tests can run it against an imaginary card. */
#ifndef TUNE_H
#define TUNE_H

#define TUNE_LAST 6             /* the last step also uses a cheaper filter */
static const float TUNE_SCALE[] = { 1, .85f, .77f, .67f, .59f, .5f, .5f };

struct tune {
    int step, target;           /* 60, or an even 30 for heavy games */
    int top;                    /* larger pictures than this were too slow */
    int start, drops, good, probing, stopped;
    double base;
};

static void tune_start(struct tune *t, int step, int target, int top)
{
    *t = (struct tune){ .target = target == 30 ? 30 : 60 };
    t->step = step < 0 ? 0 : step > TUNE_LAST ? TUNE_LAST : step;
    t->top = top < 0 ? 0 : top > t->step ? t->step : top;
}

/* Called with the frame rate of the last few seconds. */
static void tune(struct tune *t, double fps)
{
    if (fps >= t->target * .95) {
        t->drops = t->probing = 0;
        if (++t->good >= 15 && t->step > t->top) {
            t->good = 0;
            t->probing = 1;
            t->step--;          /* there may be room for a sharper picture */
        }
        return;
    }
    t->good = 0;
    if (t->probing) {
        t->probing = 0;
        t->top = ++t->step;
        return;
    }
    if (t->stopped) return;
    if (!t->drops) {
        t->base = fps;
        t->start = t->step;
    } else if (t->drops >= 2 && fps < t->base * 1.05) {
        /* Smaller pictures do not help: the processor is the limit. */
        t->step = t->start;
        t->drops = 0;
        if (t->target == 60) t->target = 30;
        else t->stopped = 1;
        return;
    }
    if (t->step < TUNE_LAST) {
        t->step++;
        t->drops++;
    } else if (t->target == 60) {
        t->target = 30;
        t->step = 2;
        t->top = t->drops = 0;
    } else {
        t->stopped = 1;
    }
}
#endif
