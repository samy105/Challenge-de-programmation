#ifndef MAP_H
#define MAP_H

#include "path.h"

#define MAP_INF 1000000000
#define SPEED_MIN -5
#define SPEED_MAX 5
#define SPEED_SIDE 11
#define SPEED_COUNT 121

typedef struct {
    int width;
    int height;
    int start_fuel;
    char *cells;
    int *cell_dist;
    int *state_steps;
    int *state_fuel;
    int total_cells;
    int total_states;
} Map;

int map_read(Map *map);
void map_free(Map *map);
int map_inside(const Map *map, Vec2 p);
char map_cell(const Map *map, Vec2 p);
int map_passable(const Map *map, Vec2 p);
int map_is_sand(const Map *map, Vec2 p);
int map_is_finish(const Map *map, Vec2 p);
int map_cell_distance(const Map *map, Vec2 p);
int map_state_index(const Map *map, Vec2 p, Vec2 speed);
int map_state_steps(const Map *map, Vec2 p, Vec2 speed);
int map_state_fuel(const Map *map, Vec2 p, Vec2 speed);
int map_line_clear(const Map *map, Vec2 start, Vec2 stop);
int map_line_crosses_sand(const Map *map, Vec2 start, Vec2 stop);
int map_count_line_sand(const Map *map, Vec2 start, Vec2 stop);
void map_precompute(Map *map);

#endif
