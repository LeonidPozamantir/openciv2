/*
 * A touch screen's gestures as the game's mouse and keys (src/host/touch.c),
 * the rules of the browser version's (src/web/host.js) and more:
 *
 * - one finger: a tap the left button's click (given when the finger lifts);
 *   moved TOUCH_SLOP or more, a drag with the left button held (a unit's Go
 *   To path); held TOUCH_LONG_PRESS ms without moving, the right button's
 *   click.  Other fingers are ignored while it drags.
 * - two fingers: spread apart, Zoom In (the game's key Z), each time their
 *   distance grows by a quarter; pinched together, Zoom Out (X); a tap of
 *   two fingers that neither pinched nor spread, the right button's click
 *   where they were.
 * - a tap of three fingers or more: the on-screen keyboard shown or hidden
 *   (keyboard_toggles, for the host to act on).
 *
 * No SDL: the host gives fingers in desktop coordinates and the time in ms;
 * tests/touch_test.c checks the rules.
 */
#ifndef CIV2_TOUCH_H
#define CIV2_TOUCH_H

#include <stdint.h>
#include "host.h"

#define TOUCH_LONG_PRESS 500    /* ms */
#define TOUCH_SLOP 10           /* desktop pixels */
#define TOUCH_MULTI_TAP 500     /* ms: a tap of several fingers at most */
#define TOUCH_FINGERS 10
#define TOUCH_QUEUE 32

typedef struct TouchFinger {
    int64_t id;
    float x, y;
    int active;
} TouchFinger;

typedef struct Touch {
    TouchFinger finger[TOUCH_FINGERS];
    /* one finger: where it went down, when, the left button held (a drag),
       the right button's click given (a long press) */
    int single;
    int64_t single_id;
    float sx, sy;
    uint32_t single_at;
    int down, right;
    /* several fingers: the most at once, a pinch or spread made, when the
       second went down, the two's distance at the last zoom step and their
       middle where they went down */
    int multi, most, zoomed;
    uint32_t multi_at;
    float ref_dist, mx, my;
    int keyboard_toggles;   /* three-finger taps not yet acted on */
    HostEvent queue[TOUCH_QUEUE];
    int head, tail;
} Touch;

void touch_down(Touch *t, int64_t id, float x, float y, uint32_t now);
void touch_move(Touch *t, int64_t id, float x, float y, uint32_t now);
void touch_up(Touch *t, int64_t id, float x, float y, uint32_t now);
/* The long press, once its time has come. */
void touch_tick(Touch *t, uint32_t now);
/* ms until touch_tick has something to do; -1 if nothing waits. */
int touch_wait(const Touch *t, uint32_t now);
/* The next event made, 0 if none. */
int touch_next(Touch *t, HostEvent *e);

#endif
