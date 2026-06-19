#include "path.h"

static int abs_int_path(int v)
{
    return v < 0 ? -v : v;
}

Vec2 vec_make(int x, int y)
{
    Vec2 v;
    v.x = x;
    v.y = y;
    return v;
}

int vec_equal(Vec2 a, Vec2 b)
{
    return a.x == b.x && a.y == b.y;
}

int vec_norm2(Vec2 v)
{
    return v.x * v.x + v.y * v.y;
}

int vec_abs_max(Vec2 v)
{
    int ax;
    int ay;
    ax = abs_int_path(v.x);
    ay = abs_int_path(v.y);
    return ax > ay ? ax : ay;
}

int manhattan(Vec2 a, Vec2 b)
{
    int dx;
    int dy;
    dx = abs_int_path(a.x - b.x);
    dy = abs_int_path(a.y - b.y);
    return dx + dy;
}
