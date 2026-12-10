/*
 * A touch screen's gestures as the game's mouse and keys (touch.h).
 */
#include <math.h>
#include <string.h>
#include "touch.h"

static void push(Touch *t, int type, float x, float y, int button, int vk)
{
    HostEvent *e;
    int next = (t->tail + 1) % TOUCH_QUEUE;
    if (next == t->head)
        return;             /* (full: dropped) */
    e = &t->queue[t->tail];
    memset(e, 0, sizeof *e);
    e->type = type;
    e->x = (int32_t)floorf(x);
    e->y = (int32_t)floorf(y);
    e->button = button;
    e->vk = vk;
    t->tail = next;
}

static void key(Touch *t, int vk)
{
    push(t, HOST_EV_KEYDOWN, 0, 0, 0, vk);
    push(t, HOST_EV_KEYUP, 0, 0, 0, vk);
}

static void click(Touch *t, float x, float y, int button)
{
    push(t, HOST_EV_MOTION, x, y, 0, 0);
    push(t, HOST_EV_BUTTONDOWN, x, y, button, 0);
    push(t, HOST_EV_BUTTONUP, x, y, button, 0);
}

static TouchFinger *finger(Touch *t, int64_t id)
{
    int i;
    for (i = 0; i < TOUCH_FINGERS; i++)
        if (t->finger[i].active && t->finger[i].id == id)
            return &t->finger[i];
    return 0;
}

static int count(const Touch *t)
{
    int i, n = 0;
    for (i = 0; i < TOUCH_FINGERS; i++)
        n += t->finger[i].active;
    return n;
}

/* The first two fingers' distance and middle. */
static float two(const Touch *t, float *mx, float *my)
{
    const TouchFinger *f[2];
    int i, k = 0;
    for (i = 0; i < TOUCH_FINGERS && k < 2; i++)
        if (t->finger[i].active)
            f[k++] = &t->finger[i];
    if (k < 2)
        return 0;
    if (mx) {
        *mx = (f[0]->x + f[1]->x) / 2;
        *my = (f[0]->y + f[1]->y) / 2;
    }
    return hypotf(f[0]->x - f[1]->x, f[0]->y - f[1]->y);
}

void touch_down(Touch *t, int64_t id, float x, float y, uint32_t now)
{
    TouchFinger *f = 0;
    int i, n;
    if (finger(t, id))
        return;
    for (i = 0; i < TOUCH_FINGERS && !f; i++)
        if (!t->finger[i].active)
            f = &t->finger[i];
    if (!f)
        return;
    f->id = id;
    f->x = x;
    f->y = y;
    f->active = 1;
    n = count(t);
    if (n == 1) {
        /* one finger: the pointer there, the button not yet pressed */
        t->single = 1;
        t->single_id = id;
        t->sx = x;
        t->sy = y;
        t->single_at = now;
        t->down = t->right = 0;
        t->multi = t->most = t->zoomed = 0;
        push(t, HOST_EV_MOTION, x, y, 0, 0);
        return;
    }
    if (t->single && (t->down || t->right))
        return;             /* (dragging, or the right click given: the others ignored) */
    if (t->single || !t->multi) {
        /* a second finger before the first did anything: several fingers */
        t->single = 0;
        t->multi = 1;
        t->zoomed = 0;
        t->multi_at = now;
        t->ref_dist = two(t, &t->mx, &t->my);
    }
    if (n > t->most)
        t->most = n;
}

void touch_move(Touch *t, int64_t id, float x, float y, uint32_t now)
{
    TouchFinger *f = finger(t, id);
    (void)now;
    if (!f)
        return;
    f->x = x;
    f->y = y;
    if (t->single && id == t->single_id) {
        if (t->right)
            return;
        if (!t->down) {
            if (hypotf(x - t->sx, y - t->sy) < TOUCH_SLOP)
                return;
            t->down = 1;
            push(t, HOST_EV_BUTTONDOWN, t->sx, t->sy, 1, 0);
        }
        push(t, HOST_EV_MOTION, x, y, 0, 0);
        return;
    }
    if (t->multi && count(t) >= 2) {
        float d = two(t, 0, 0);
        if (t->ref_dist <= 0) {
            t->ref_dist = d;
            return;
        }
        /* (a step each quarter of the distance: spread, Zoom In; pinched, Zoom Out) */
        while (d >= t->ref_dist * 1.25f) {
            key(t, 'Z');
            t->ref_dist *= 1.25f;
            t->zoomed = 1;
        }
        while (d <= t->ref_dist * 0.8f) {
            key(t, 'X');
            t->ref_dist *= 0.8f;
            t->zoomed = 1;
        }
    }
}

void touch_up(Touch *t, int64_t id, float x, float y, uint32_t now)
{
    TouchFinger *f = finger(t, id);
    if (!f)
        return;
    f->active = 0;
    if (t->single && id == t->single_id) {
        t->single = 0;
        if (t->right)
            return;
        if (!t->down)
            click(t, t->sx, t->sy, 1);
        else {
            push(t, HOST_EV_MOTION, x, y, 0, 0);
            push(t, HOST_EV_BUTTONUP, x, y, 1, 0);
        }
        t->down = 0;
        return;
    }
    if (t->multi && !count(t)) {
        /* the last finger lifted: a tap of several fingers, unless they pinched or were held */
        t->multi = 0;
        if (!t->zoomed && now - t->multi_at <= TOUCH_MULTI_TAP) {
            if (t->most == 2)
                click(t, t->mx, t->my, 2);
            else if (t->most >= 3)
                t->keyboard_toggles++;
        }
    } else if (t->multi && count(t) < 2)
        t->ref_dist = 0;    /* (one left: a new pair measured from scratch) */
}

void touch_tick(Touch *t, uint32_t now)
{
    if (t->single && !t->down && !t->right && now - t->single_at >= TOUCH_LONG_PRESS) {
        t->right = 1;
        push(t, HOST_EV_BUTTONDOWN, t->sx, t->sy, 2, 0);
        push(t, HOST_EV_BUTTONUP, t->sx, t->sy, 2, 0);
    }
}

int touch_wait(const Touch *t, uint32_t now)
{
    uint32_t gone;
    if (!t->single || t->down || t->right)
        return -1;
    gone = now - t->single_at;
    return gone >= TOUCH_LONG_PRESS ? 0 : (int)(TOUCH_LONG_PRESS - gone);
}

int touch_next(Touch *t, HostEvent *e)
{
    if (t->head == t->tail)
        return 0;
    *e = t->queue[t->head];
    t->head = (t->head + 1) % TOUCH_QUEUE;
    return 1;
}
