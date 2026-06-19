#ifndef PILOT_H
#define PILOT_H

#include "map.h"
#include "path.h"

typedef struct {
    const Map *map;
    int ready;
    int turn;
    int fuel;
    int boosts;
    Vec2 me;
    Vec2 prev_me;
    Vec2 start_me;
    Vec2 speed;
    Vec2 last_acc;
    Vec2 opp[2];
    Vec2 prev_opp[2];
    Vec2 opp_speed[2];
    int has_opp_history;
    int mode;
    int fuel_margin;
} Pilot;

void pilot_init(Pilot *pilot, const Map *map);
void pilot_update(Pilot *pilot, Vec2 me, Vec2 opp1, Vec2 opp2);
Vec2 pilot_choose_acceleration(Pilot *pilot);

#endif
