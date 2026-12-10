/*
 * The touch screen's gestures (src/host/touch.c): each finger sequence and
 * the mouse and keys it makes.
 *   cc -Isrc/host -o build/touch_test tests/touch_test.c src/host/touch.c -lm
 */
#include <stdio.h>
#include <string.h>
#include "touch.h"

static int failures;

/* The events made, as text: "M10,20 D1 U1 K90 k90 ..." (Motion, button
   Down/Up, Key down/up) */
static const char *events(Touch *t)
{
    static char out[1024];
    HostEvent e;
    size_t n = 0;
    out[0] = 0;
    while (touch_next(t, &e) && n < sizeof out - 32) {
        switch (e.type) {
        case HOST_EV_MOTION: n += (size_t)sprintf(out + n, "%sM%d,%d", n ? " " : "", e.x, e.y); break;
        case HOST_EV_BUTTONDOWN: n += (size_t)sprintf(out + n, "%sD%d@%d,%d", n ? " " : "", e.button, e.x, e.y); break;
        case HOST_EV_BUTTONUP: n += (size_t)sprintf(out + n, "%sU%d@%d,%d", n ? " " : "", e.button, e.x, e.y); break;
        case HOST_EV_KEYDOWN: n += (size_t)sprintf(out + n, "%sK%c", n ? " " : "", (char)e.vk); break;
        case HOST_EV_KEYUP: n += (size_t)sprintf(out + n, "%sk%c", n ? " " : "", (char)e.vk); break;
        default: n += (size_t)sprintf(out + n, "%s?%d", n ? " " : "", e.type);
        }
    }
    return out;
}

static void expect(const char *what, const char *got, const char *want)
{
    if (strcmp(got, want)) {
        printf("FAIL %s:\n  got  %s\n  want %s\n", what, got, want);
        failures++;
    }
}

int main(void)
{
    Touch t;
    char got[1024];

    /* a tap: the pointer there when the finger goes down, the left click when it lifts */
    memset(&t, 0, sizeof t);
    touch_down(&t, 1, 100, 200, 1000);
    expect("tap: down", events(&t), "M100,200");
    touch_move(&t, 1, 104, 203, 1050);          /* (within the slop) */
    touch_up(&t, 1, 104, 203, 1100);
    expect("tap: up", events(&t), "M100,200 D1@100,200 U1@100,200");

    /* a drag: the button pressed where the finger went down once it moves past the slop */
    memset(&t, 0, sizeof t);
    touch_down(&t, 1, 100, 200, 0);
    touch_move(&t, 1, 120, 200, 50);
    touch_move(&t, 1, 150, 210, 100);
    touch_up(&t, 1, 160, 215, 150);
    expect("drag", events(&t), "M100,200 D1@100,200 M120,200 M150,210 M160,215 U1@160,215");

    /* a long press: the right click once its time has come, nothing when the finger lifts */
    memset(&t, 0, sizeof t);
    touch_down(&t, 1, 50, 60, 0);
    snprintf(got, sizeof got, "%d", touch_wait(&t, 100));
    expect("long press: wait", got, "400");
    touch_tick(&t, 499);
    expect("long press: not yet", events(&t), "M50,60");
    touch_tick(&t, 500);
    expect("long press: due", events(&t), "D2@50,60 U2@50,60");
    snprintf(got, sizeof got, "%d", touch_wait(&t, 600));
    expect("long press: no more wait", got, "-1");
    touch_move(&t, 1, 90, 90, 700);
    touch_up(&t, 1, 90, 90, 800);
    expect("long press: lifted", events(&t), "");

    /* a drag is not a long press however long it lasts; a second finger then is ignored */
    memset(&t, 0, sizeof t);
    touch_down(&t, 1, 0, 0, 0);
    touch_move(&t, 1, 30, 0, 100);
    touch_tick(&t, 2000);
    touch_down(&t, 2, 300, 300, 2100);
    touch_move(&t, 2, 400, 300, 2200);
    touch_up(&t, 2, 400, 300, 2300);
    touch_up(&t, 1, 40, 0, 2400);
    expect("drag held", events(&t), "M0,0 D1@0,0 M30,0 M40,0 U1@40,0");

    /* two fingers tapped: the right click between them */
    memset(&t, 0, sizeof t);
    touch_down(&t, 1, 100, 100, 0);
    touch_down(&t, 2, 200, 100, 30);
    touch_tick(&t, 600);                        /* (no long press with two) */
    touch_up(&t, 1, 100, 100, 200);
    touch_up(&t, 2, 200, 100, 220);
    expect("two-finger tap", events(&t), "M100,100 M150,100 D2@150,100 U2@150,100");

    /* two fingers held too long: nothing */
    memset(&t, 0, sizeof t);
    touch_down(&t, 1, 100, 100, 0);
    touch_down(&t, 2, 200, 100, 30);
    touch_up(&t, 1, 100, 100, 900);
    touch_up(&t, 2, 200, 100, 900);
    expect("two fingers held", events(&t), "M100,100");

    /* spread: Zoom In each quarter more; pinched: Zoom Out; no click after */
    memset(&t, 0, sizeof t);
    touch_down(&t, 1, 100, 100, 0);
    touch_down(&t, 2, 200, 100, 10);            /* distance 100 */
    touch_move(&t, 2, 230, 100, 50);            /* 130: one step */
    touch_move(&t, 2, 270, 100, 80);            /* 170: 156.25 passed, not 195.3 */
    touch_move(&t, 2, 150, 100, 120);           /* 50: back down past 125, 100, 80, 64, 51.2 */
    touch_up(&t, 1, 100, 100, 150);
    touch_up(&t, 2, 150, 100, 160);
    expect("pinch", events(&t), "M100,100 KZ kZ KZ kZ KX kX KX kX KX kX KX kX KX kX");

    /* three fingers tapped: the keyboard toggled, no click */
    memset(&t, 0, sizeof t);
    touch_down(&t, 1, 100, 100, 0);
    touch_down(&t, 2, 200, 100, 10);
    touch_down(&t, 3, 300, 100, 20);
    touch_up(&t, 1, 100, 100, 100);
    touch_up(&t, 2, 200, 100, 110);
    touch_up(&t, 3, 300, 100, 120);
    expect("three-finger tap", events(&t), "M100,100");
    snprintf(got, sizeof got, "%d", t.keyboard_toggles);
    expect("three-finger tap: keyboard", got, "1");

    /* a tap after the gestures: as the first */
    touch_down(&t, 7, 10, 20, 5000);
    touch_up(&t, 7, 10, 20, 5050);
    expect("tap again", events(&t), "M10,20 M10,20 D1@10,20 U1@10,20");

    if (!failures)
        printf("touch: gestures passed\n");
    return failures != 0;
}
