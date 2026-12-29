/* The size chooser against imaginary cards and processors. */
#include <stdio.h>
#include "../glscale/tune.h"

int main(void)
{
    int failed = 0;
    for (double card = 4; card < 200; card *= 1.13)
        for (double cpu = 15; cpu < 300; cpu *= 1.4) {
            struct tune t;
            int changes = 0;
            double fps = 0;
            tune_start(&t, 0, 60, 0);
            for (int i = 0; i < 600; i++) {
                int before = t.step * 100 + t.target;
                double s = TUNE_SCALE[t.step];
                fps = card / (s * s) * (t.step == TUNE_LAST ? 1.1 : 1);
                if (fps > cpu) fps = cpu;
                if (fps > t.target) fps = t.target;
                tune(&t, fps);
                if (i > 400) changes += before != t.step * 100 + t.target;
            }
            int can60 = card * 4.4 > 60 && cpu > 60;
            if (changes || (can60 && fps < 57)
                || (card * 4.4 > 31 && cpu > 31 && fps < 28)) {
                printf("card %.0f cpu %.0f: step %d target %d fps %.0f, "
                       "%d late changes\n", card, cpu, t.step, t.target, fps,
                       changes);
                failed++;
            }
        }
    printf("%d failed\n", failed);
    return failed != 0;
}
