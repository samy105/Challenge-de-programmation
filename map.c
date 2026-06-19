#include "map.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    int *data;
    int head;
    int tail;
    int capacity;
} IntQueue;

typedef struct {
    int state;
    int cost;
} HeapNode;

typedef struct {
    HeapNode *data;
    int size;
    int capacity;
} MinHeap;

static int map_index_cell(const Map *map, int x, int y)
{
    return y * map->width + x;
}

static int speed_index(Vec2 speed)
{
    return (speed.y - SPEED_MIN) * SPEED_SIDE + (speed.x - SPEED_MIN);
}

static Vec2 speed_from_index(int index)
{
    Vec2 speed;
    speed.x = (index % SPEED_SIDE) + SPEED_MIN;
    speed.y = (index / SPEED_SIDE) + SPEED_MIN;
    return speed;
}

static int valid_speed(Vec2 speed)
{
    return vec_norm2(speed) <= 25;
}

static int valid_new_speed_on_tile(const Map *map, Vec2 position, Vec2 new_speed)
{
    if (!valid_speed(new_speed)) {
        return 0;
    }
    if (map_is_sand(map, position) && vec_norm2(new_speed) > 1) {
        return 0;
    }
    return 1;
}

static int gas_cost_transition(const Map *map, Vec2 position, Vec2 speed_before, Vec2 acc)
{
    int cost;
    double speed_len;
    speed_len = sqrt((double)vec_norm2(speed_before));
    cost = acc.x * acc.x + acc.y * acc.y + (int)(speed_len * 3.0 / 2.0);
    if (map_is_sand(map, position)) {
        cost += 1;
    }
    return cost;
}

static void queue_init(IntQueue *q, int capacity)
{
    q->data = (int *)malloc((size_t)capacity * sizeof(int));
    q->head = 0;
    q->tail = 0;
    q->capacity = capacity;
}

static void queue_free(IntQueue *q)
{
    free(q->data);
    q->data = NULL;
    q->head = 0;
    q->tail = 0;
    q->capacity = 0;
}

static int queue_empty(const IntQueue *q)
{
    return q->head == q->tail;
}

static void queue_push(IntQueue *q, int value)
{
    if (q->tail < q->capacity) {
        q->data[q->tail] = value;
        q->tail++;
    }
}

static int queue_pop(IntQueue *q)
{
    int value;
    value = q->data[q->head];
    q->head++;
    return value;
}

static void heap_init(MinHeap *heap, int capacity)
{
    heap->data = (HeapNode *)malloc((size_t)capacity * sizeof(HeapNode));
    heap->size = 0;
    heap->capacity = capacity;
}

static void heap_free(MinHeap *heap)
{
    free(heap->data);
    heap->data = NULL;
    heap->size = 0;
    heap->capacity = 0;
}

static int heap_grow(MinHeap *heap)
{
    int new_capacity;
    HeapNode *new_data;
    new_capacity = heap->capacity * 2 + 64;
    new_data = (HeapNode *)realloc(heap->data, (size_t)new_capacity * sizeof(HeapNode));
    if (new_data == NULL) {
        return 0;
    }
    heap->data = new_data;
    heap->capacity = new_capacity;
    return 1;
}

static void heap_push(MinHeap *heap, int state, int cost)
{
    int i;
    int parent;
    HeapNode tmp;
    if (heap->size >= heap->capacity) {
        if (!heap_grow(heap)) {
            return;
        }
    }
    i = heap->size;
    heap->size++;
    heap->data[i].state = state;
    heap->data[i].cost = cost;
    while (i > 0) {
        parent = (i - 1) / 2;
        if (heap->data[parent].cost <= heap->data[i].cost) {
            break;
        }
        tmp = heap->data[parent];
        heap->data[parent] = heap->data[i];
        heap->data[i] = tmp;
        i = parent;
    }
}

static int heap_empty(const MinHeap *heap)
{
    return heap->size == 0;
}

static HeapNode heap_pop(MinHeap *heap)
{
    HeapNode result;
    HeapNode last;
    int i;
    int left;
    int right;
    int best;
    HeapNode tmp;
    result = heap->data[0];
    heap->size--;
    if (heap->size > 0) {
        last = heap->data[heap->size];
        heap->data[0] = last;
        i = 0;
        while (1) {
            left = i * 2 + 1;
            right = left + 1;
            best = i;
            if (left < heap->size && heap->data[left].cost < heap->data[best].cost) {
                best = left;
            }
            if (right < heap->size && heap->data[right].cost < heap->data[best].cost) {
                best = right;
            }
            if (best == i) {
                break;
            }
            tmp = heap->data[i];
            heap->data[i] = heap->data[best];
            heap->data[best] = tmp;
            i = best;
        }
    }
    return result;
}

int map_read(Map *map)
{
    char buffer[4096];
    int y;
    int len;
    map->width = 0;
    map->height = 0;
    map->start_fuel = 0;
    map->cells = NULL;
    map->cell_dist = NULL;
    map->state_steps = NULL;
    map->state_fuel = NULL;
    map->total_cells = 0;
    map->total_states = 0;

    if (fgets(buffer, (int)sizeof(buffer), stdin) == NULL) {
        return 0;
    }
    if (sscanf(buffer, "%d %d %d", &map->width, &map->height, &map->start_fuel) != 3) {
        return 0;
    }
    if (map->width <= 0 || map->height <= 0) {
        return 0;
    }
    map->total_cells = map->width * map->height;
    map->total_states = map->total_cells * SPEED_COUNT;
    map->cells = (char *)malloc((size_t)map->total_cells * sizeof(char));
    map->cell_dist = (int *)malloc((size_t)map->total_cells * sizeof(int));
    map->state_steps = (int *)malloc((size_t)map->total_states * sizeof(int));
    map->state_fuel = (int *)malloc((size_t)map->total_states * sizeof(int));
    if (map->cells == NULL || map->cell_dist == NULL || map->state_steps == NULL || map->state_fuel == NULL) {
        map_free(map);
        return 0;
    }
    for (y = 0; y < map->height; y++) {
        if (fgets(buffer, (int)sizeof(buffer), stdin) == NULL) {
            map_free(map);
            return 0;
        }
        len = (int)strlen(buffer);
        while (len > 0 && (buffer[len - 1] == '\n' || buffer[len - 1] == '\r')) {
            buffer[len - 1] = '\0';
            len--;
        }
        if (len < map->width) {
            map_free(map);
            return 0;
        }
        memcpy(map->cells + y * map->width, buffer, (size_t)map->width);
    }
    map_precompute(map);
    return 1;
}

void map_free(Map *map)
{
    free(map->cells);
    free(map->cell_dist);
    free(map->state_steps);
    free(map->state_fuel);
    map->cells = NULL;
    map->cell_dist = NULL;
    map->state_steps = NULL;
    map->state_fuel = NULL;
}

int map_inside(const Map *map, Vec2 p)
{
    return p.x >= 0 && p.x < map->width && p.y >= 0 && p.y < map->height;
}

char map_cell(const Map *map, Vec2 p)
{
    if (!map_inside(map, p)) {
        return '.';
    }
    return map->cells[map_index_cell(map, p.x, p.y)];
}

int map_passable(const Map *map, Vec2 p)
{
    char c;
    c = map_cell(map, p);
    return c != '.';
}

int map_is_sand(const Map *map, Vec2 p)
{
    return map_cell(map, p) == '~';
}

int map_is_finish(const Map *map, Vec2 p)
{
    return map_cell(map, p) == '=';
}

int map_cell_distance(const Map *map, Vec2 p)
{
    if (!map_inside(map, p)) {
        return MAP_INF;
    }
    return map->cell_dist[map_index_cell(map, p.x, p.y)];
}

int map_state_index(const Map *map, Vec2 p, Vec2 speed)
{
    if (!map_inside(map, p)) {
        return -1;
    }
    if (speed.x < SPEED_MIN || speed.x > SPEED_MAX || speed.y < SPEED_MIN || speed.y > SPEED_MAX) {
        return -1;
    }
    return map_index_cell(map, p.x, p.y) * SPEED_COUNT + speed_index(speed);
}

int map_state_steps(const Map *map, Vec2 p, Vec2 speed)
{
    int id;
    id = map_state_index(map, p, speed);
    if (id < 0) {
        return MAP_INF;
    }
    return map->state_steps[id];
}

int map_state_fuel(const Map *map, Vec2 p, Vec2 speed)
{
    int id;
    id = map_state_index(map, p, speed);
    if (id < 0) {
        return MAP_INF;
    }
    return map->state_fuel[id];
}

static int line_visit(const Map *map, Vec2 start, Vec2 stop, int mode)
{
    int dx;
    int dy;
    int adx;
    int ady;
    int len;
    int pos;
    float px;
    float py;
    float deltax;
    float deltay;
    Vec2 p;
    int sand_count;
    dx = stop.x - start.x;
    dy = stop.y - start.y;
    adx = dx < 0 ? -dx : dx;
    ady = dy < 0 ? -dy : dy;
    len = adx > ady ? adx : ady;
    if (len == 0) {
        return mode == 2 ? 0 : 1;
    }
    px = (float)start.x + 0.5f;
    py = (float)start.y + 0.5f;
    deltax = ((float)dx) / (float)len;
    deltay = ((float)dy) / (float)len;
    sand_count = 0;
    for (pos = 0; pos < len; pos++) {
        px += deltax;
        py += deltay;
        p.x = (int)px;
        p.y = (int)py;
        if (p.x == start.x && p.y == start.y) {
            continue;
        }
        if (!map_passable(map, p)) {
            return mode == 2 ? MAP_INF : 0;
        }
        if (map_is_sand(map, p)) {
            if (mode == 1) {
                return 1;
            }
            sand_count++;
        }
    }
    if (mode == 2) {
        return sand_count;
    }
    return mode == 1 ? 0 : 1;
}

int map_line_clear(const Map *map, Vec2 start, Vec2 stop)
{
    return line_visit(map, start, stop, 0);
}

int map_line_crosses_sand(const Map *map, Vec2 start, Vec2 stop)
{
    return line_visit(map, start, stop, 1);
}

int map_count_line_sand(const Map *map, Vec2 start, Vec2 stop)
{
    return line_visit(map, start, stop, 2);
}

static void compute_cell_dist(Map *map)
{
    IntQueue q;
    int i;
    int x;
    int y;
    Vec2 p;
    Vec2 n;
    int dirs[4][2];
    dirs[0][0] = 1;  dirs[0][1] = 0;
    dirs[1][0] = -1; dirs[1][1] = 0;
    dirs[2][0] = 0;  dirs[2][1] = 1;
    dirs[3][0] = 0;  dirs[3][1] = -1;
    for (i = 0; i < map->total_cells; i++) {
        map->cell_dist[i] = MAP_INF;
    }
    queue_init(&q, map->total_cells + 1);
    for (y = 0; y < map->height; y++) {
        for (x = 0; x < map->width; x++) {
            p.x = x;
            p.y = y;
            if (map_is_finish(map, p)) {
                i = map_index_cell(map, x, y);
                map->cell_dist[i] = 0;
                queue_push(&q, i);
            }
        }
    }
    while (!queue_empty(&q)) {
        int cid;
        int d;
        cid = queue_pop(&q);
        p.x = cid % map->width;
        p.y = cid / map->width;
        d = map->cell_dist[cid];
        for (i = 0; i < 4; i++) {
            n.x = p.x + dirs[i][0];
            n.y = p.y + dirs[i][1];
            if (map_passable(map, n)) {
                int nid;
                nid = map_index_cell(map, n.x, n.y);
                if (map->cell_dist[nid] > d + 1) {
                    map->cell_dist[nid] = d + 1;
                    queue_push(&q, nid);
                }
            }
        }
    }
    queue_free(&q);
}

static int reverse_previous_state(const Map *map, int state, Vec2 acc, Vec2 *prev_pos, Vec2 *prev_speed)
{
    int cell;
    int vi;
    Vec2 pos;
    Vec2 new_speed;
    cell = state / SPEED_COUNT;
    vi = state % SPEED_COUNT;
    pos.x = cell % map->width;
    pos.y = cell / map->width;
    new_speed = speed_from_index(vi);
    prev_pos->x = pos.x - new_speed.x;
    prev_pos->y = pos.y - new_speed.y;
    prev_speed->x = new_speed.x - acc.x;
    prev_speed->y = new_speed.y - acc.y;
    if (!map_passable(map, *prev_pos)) {
        return 0;
    }
    if (!valid_speed(*prev_speed)) {
        return 0;
    }
    if (!valid_new_speed_on_tile(map, *prev_pos, new_speed)) {
        return 0;
    }
    if (!map_line_clear(map, *prev_pos, pos)) {
        return 0;
    }
    return 1;
}

static void compute_state_steps(Map *map)
{
    IntQueue q;
    int i;
    int x;
    int y;
    int sx;
    int sy;
    int state;
    Vec2 p;
    Vec2 speed;
    Vec2 acc;
    Vec2 prev_pos;
    Vec2 prev_speed;
    int prev_state;
    for (i = 0; i < map->total_states; i++) {
        map->state_steps[i] = MAP_INF;
    }
    queue_init(&q, map->total_states + 1);
    for (y = 0; y < map->height; y++) {
        for (x = 0; x < map->width; x++) {
            p.x = x;
            p.y = y;
            if (map_is_finish(map, p)) {
                for (sy = SPEED_MIN; sy <= SPEED_MAX; sy++) {
                    for (sx = SPEED_MIN; sx <= SPEED_MAX; sx++) {
                        speed.x = sx;
                        speed.y = sy;
                        if (valid_speed(speed)) {
                            state = map_state_index(map, p, speed);
                            map->state_steps[state] = 0;
                            queue_push(&q, state);
                        }
                    }
                }
            }
        }
    }
    while (!queue_empty(&q)) {
        int current;
        int d;
        current = queue_pop(&q);
        d = map->state_steps[current];
        for (acc.y = -1; acc.y <= 1; acc.y++) {
            for (acc.x = -1; acc.x <= 1; acc.x++) {
                if (reverse_previous_state(map, current, acc, &prev_pos, &prev_speed)) {
                    prev_state = map_state_index(map, prev_pos, prev_speed);
                    if (prev_state >= 0 && map->state_steps[prev_state] > d + 1) {
                        map->state_steps[prev_state] = d + 1;
                        queue_push(&q, prev_state);
                    }
                }
            }
        }
    }
    queue_free(&q);
}

static void compute_state_fuel(Map *map)
{
    MinHeap heap;
    int i;
    int x;
    int y;
    int sx;
    int sy;
    int state;
    Vec2 p;
    Vec2 speed;
    Vec2 acc;
    Vec2 prev_pos;
    Vec2 prev_speed;
    int prev_state;
    for (i = 0; i < map->total_states; i++) {
        map->state_fuel[i] = MAP_INF;
    }
    heap_init(&heap, 1024);
    for (y = 0; y < map->height; y++) {
        for (x = 0; x < map->width; x++) {
            p.x = x;
            p.y = y;
            if (map_is_finish(map, p)) {
                for (sy = SPEED_MIN; sy <= SPEED_MAX; sy++) {
                    for (sx = SPEED_MIN; sx <= SPEED_MAX; sx++) {
                        speed.x = sx;
                        speed.y = sy;
                        if (valid_speed(speed)) {
                            state = map_state_index(map, p, speed);
                            if (map->state_fuel[state] > 0) {
                                map->state_fuel[state] = 0;
                                heap_push(&heap, state, 0);
                            }
                        }
                    }
                }
            }
        }
    }
    while (!heap_empty(&heap)) {
        HeapNode node;
        int current;
        int d;
        node = heap_pop(&heap);
        current = node.state;
        d = node.cost;
        if (d != map->state_fuel[current]) {
            continue;
        }
        for (acc.y = -1; acc.y <= 1; acc.y++) {
            for (acc.x = -1; acc.x <= 1; acc.x++) {
                if (reverse_previous_state(map, current, acc, &prev_pos, &prev_speed)) {
                    int nd;
                    prev_state = map_state_index(map, prev_pos, prev_speed);
                    nd = d + gas_cost_transition(map, prev_pos, prev_speed, acc);
                    if (prev_state >= 0 && nd < map->state_fuel[prev_state]) {
                        map->state_fuel[prev_state] = nd;
                        heap_push(&heap, prev_state, nd);
                    }
                }
            }
        }
    }
    heap_free(&heap);
}

void map_precompute(Map *map)
{
    compute_cell_dist(map);
    compute_state_steps(map);
    compute_state_fuel(map);
}
