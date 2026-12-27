// A ball that bounces around. Click to give it a kick, use the arrow keys to push it.
#include "moki.h"

static double x = 100, y = 60;          // where the ball is
static double dx = 3, dy = 0;           // how far it goes at each step
static int bounces;

#define SIZE 18

void app_start(void)
{
    mk_window("Bouncing ball", 520, 360);
    mk_every(20);                       // app_tick runs 50 times a second
}

void app_tick(int ms)
{
    dy = dy + 0.25;                     // gravity
    x = x + dx;
    y = y + dy;
    if (x < SIZE)                { x = SIZE;                dx = -dx; bounces++; }
    if (x > mk_width() - SIZE)   { x = mk_width() - SIZE;   dx = -dx; bounces++; }
    if (y > mk_height() - SIZE)  { y = mk_height() - SIZE;  dy = -dy * 0.9; bounces++; }
    if (y < SIZE)                { y = SIZE;                dy = -dy; bounces++; }
}

void app_draw(void)
{
    int key = mk_key();

    if (key == MK_LEFT)  dx = dx - 1;
    if (key == MK_RIGHT) dx = dx + 1;
    if (key == MK_UP)    dy = dy - 5;
    if (mk_pressed(0, 0, mk_width(), mk_height())) dy = dy - 8;

    mk_background(MK_DARK);
    mk_circle((int)x, (int)y, SIZE, MK_YELLOW);
    mk_circle((int)x - 5, (int)y - 6, 4, MK_WHITE);
    mk_text(12, 10, "Bounces: %d", bounces);
}
