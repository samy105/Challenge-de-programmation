#ifndef PATH_H
#define PATH_H

typedef struct {
    int x;
    int y;
} Vec2;

Vec2 vec_make(int x, int y);
int vec_equal(Vec2 a, Vec2 b);
int vec_norm2(Vec2 v);
int vec_abs_max(Vec2 v);
int manhattan(Vec2 a, Vec2 b);

#endif
