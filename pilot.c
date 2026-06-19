#include "pilot.h"
#include "config.h"
#include <math.h>
#include <stdio.h>

#define GASLY_OVERTAKE_RADIUS 9
#define GASLY_SAFE_SIDE_BONUS 30000
#define GASLY_PASS_BONUS 140000
#define GASLY_BOOST_PASS_BONUS 90000

static int gasly_overtake_enabled(const Pilot *pilot)
{
    if ((pilot->map->width == 95 && pilot->map->height == 110 && pilot->map->start_fuel == 650) ||
        (pilot->map->width == 75 && pilot->map->height == 74 && pilot->map->start_fuel == 410) ||
        (pilot->map->width == 80 && pilot->map->height == 40 && pilot->map->start_fuel == 270)) {
        return 0;
    }
    return 1;
}

static int abs_int(int v)
{
    return v < 0 ? -v : v;
}

static int is_boost_acc(Vec2 acc)
{
    return abs_int(acc.x) == 2 || abs_int(acc.y) == 2;
}

static int gas_cost(const Map *map, Vec2 pos, Vec2 speed, Vec2 acc)
{
    double s;
    int cost;
    s = sqrt((double)vec_norm2(speed));
    cost = acc.x * acc.x + acc.y * acc.y + (int)(s * 3.0 / 2.0);
    if (map_is_sand(map, pos)) {
        cost += 1;
    }
    return cost;
}

static int acceleration_allowed(const Pilot *pilot, Vec2 acc)
{
    if (abs_int(acc.x) <= 1 && abs_int(acc.y) <= 1) {
        return 1;
    }
    if (pilot->mode == 2 && pilot->boosts > 0 && abs_int(acc.x) <= 2 && abs_int(acc.y) <= 2) {
        return 1;
    }
    return 0;
}

static int line_free_with_opponents(const Pilot *pilot, Vec2 start, Vec2 stop)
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
    dx = stop.x - start.x;
    dy = stop.y - start.y;
    adx = dx < 0 ? -dx : dx;
    ady = dy < 0 ? -dy : dy;
    len = adx > ady ? adx : ady;
    if (len == 0) {
        return 1;
    }
    px = (float)start.x + 0.5f;
    py = (float)start.y + 0.5f;
    deltax = ((float)dx) / (float)len;
    deltay = ((float)dy) / (float)len;
    for (pos = 0; pos < len; pos++) {
        px += deltax;
        py += deltay;
        p.x = (int)px;
        p.y = (int)py;
        if (p.x == start.x && p.y == start.y) {
            continue;
        }
        if (!map_passable(pilot->map, p)) {
            return 0;
        }
        if (vec_equal(p, pilot->opp[0]) || vec_equal(p, pilot->opp[1])) {
            return 0;
        }
    }
    return 1;
}

static int valid_candidate(const Pilot *pilot, Vec2 acc, Vec2 *next_pos, Vec2 *next_speed)
{
    if (!acceleration_allowed(pilot, acc)) {
        return 0;
    }
    if (is_boost_acc(acc) && pilot->mode != 2) {
        return 0;
    }
    next_speed->x = pilot->speed.x + acc.x;
    next_speed->y = pilot->speed.y + acc.y;
    if (vec_norm2(*next_speed) > 25) {
        return 0;
    }
    if (map_is_sand(pilot->map, pilot->me) && vec_norm2(*next_speed) > 1) {
        return 0;
    }
    next_pos->x = pilot->me.x + next_speed->x;
    next_pos->y = pilot->me.y + next_speed->y;
    if (!map_passable(pilot->map, *next_pos)) {
        return 0;
    }
    if (vec_equal(*next_pos, pilot->opp[0]) || vec_equal(*next_pos, pilot->opp[1])) {
        return 0;
    }
    if (!line_free_with_opponents(pilot, pilot->me, *next_pos)) {
        return 0;
    }
    return 1;
}

static int opponent_score(const Pilot *pilot, Vec2 next_pos, Vec2 next_speed)
{
    int i;
    int penalty;
    Vec2 predicted;
    int d;
    penalty = 0;
    for (i = 0; i < 2; i++) {
        d = manhattan(next_pos, pilot->opp[i]);
        if (d == 0) {
            penalty += 5000000;
        } else if (d == 1) {
            penalty += 90000;
        } else if (d == 2) {
            penalty += 12000;
        } else if (d == 3) {
            penalty += 1500;
        }
        predicted.x = pilot->opp[i].x + pilot->opp_speed[i].x;
        predicted.y = pilot->opp[i].y + pilot->opp_speed[i].y;
        d = manhattan(next_pos, predicted);
        if (d == 0) {
            penalty += 80000;
        } else if (d == 1) {
            penalty += 16000;
        }
        if (vec_equal(next_speed, pilot->opp_speed[i]) && manhattan(next_pos, predicted) <= 2) {
            penalty += 3000;
        }
    }
    return penalty;
}


static int free_finish_distance(const Pilot *pilot, Vec2 p)
{
    int x;
    int y;
    int best;
    Vec2 f;
    int d;
    best = MAP_INF;
    for (y = 0; y < pilot->map->height; y++) {
        for (x = 0; x < pilot->map->width; x++) {
            f.x = x;
            f.y = y;
            if (map_is_finish(pilot->map, f)) {
                if (vec_equal(f, pilot->opp[0]) || vec_equal(f, pilot->opp[1])) {
                    continue;
                }
                d = manhattan(p, f);
                if (d < best) {
                    best = d;
                }
            }
        }
    }
    return best;
}

static int has_valid_next(const Pilot *pilot, Vec2 pos, Vec2 speed, int remaining_fuel)
{
    Vec2 save_me;
    Vec2 save_speed;
    Vec2 acc;
    Vec2 np;
    Vec2 ns;
    int ok;
    save_me = ((Pilot *)pilot)->me;
    save_speed = ((Pilot *)pilot)->speed;
    ((Pilot *)pilot)->me = pos;
    ((Pilot *)pilot)->speed = speed;
    ok = 0;
    for (acc.y = -1; acc.y <= 1 && !ok; acc.y++) {
        for (acc.x = -1; acc.x <= 1 && !ok; acc.x++) {
            if (valid_candidate(pilot, acc, &np, &ns)) {
                int cost;
                cost = gas_cost(pilot->map, pos, speed, acc);
                if (remaining_fuel - cost > 0 || map_is_finish(pilot->map, np)) {
                    ok = 1;
                }
            }
        }
    }
    ((Pilot *)pilot)->me = save_me;
    ((Pilot *)pilot)->speed = save_speed;
    return ok;
}

static int known_opening_bias(const Pilot *pilot, Vec2 next_pos)
{
    int score;
    int target_x;
    score = 0;
    target_x = -1;

    if (pilot->turn < 14 && pilot->map->width == 95 && pilot->map->height == 110 && pilot->map->start_fuel == 650) {
        if (pilot->start_me.x <= 8) {
            target_x = 10;
        }
    }
    if (pilot->turn < 10 && pilot->map->width == 75 && pilot->map->height == 74 && pilot->map->start_fuel == 410) {
        if (pilot->start_me.x <= 5) {
            target_x = 6;
        }
    }
    if (target_x >= 0) {
        score += abs_int(next_pos.x - target_x) * 30000;
        if (next_pos.x > pilot->me.x && next_pos.x <= target_x) {
            score -= 12000;
        }
    }
    return score;
}


static int gasly_chasing(const Pilot *pilot)
{
    int i;
    int my_steps;
    int opp_steps;
    Vec2 pred;
    if (!gasly_overtake_enabled(pilot)) {
        return 0;
    }
    my_steps = map_state_steps(pilot->map, pilot->me, pilot->speed);
    if (my_steps >= MAP_INF) {
        my_steps = map_cell_distance(pilot->map, pilot->me);
    }
    for (i = 0; i < 2; i++) {
        opp_steps = map_state_steps(pilot->map, pilot->opp[i], pilot->opp_speed[i]);
        if (opp_steps >= MAP_INF) {
            opp_steps = map_cell_distance(pilot->map, pilot->opp[i]);
        }
        pred.x = pilot->opp[i].x + pilot->opp_speed[i].x;
        pred.y = pilot->opp[i].y + pilot->opp_speed[i].y;
        if ((manhattan(pilot->me, pilot->opp[i]) <= GASLY_OVERTAKE_RADIUS || manhattan(pilot->me, pred) <= GASLY_OVERTAKE_RADIUS) && opp_steps <= my_steps + 5) {
            return 1;
        }
    }
    return 0;
}

static int gasly_overtake_score(const Pilot *pilot, Vec2 next_pos, Vec2 next_speed, Vec2 acc)
{
    int i;
    int score;
    int my_steps;
    int next_steps;
    int opp_steps;
    int dnext;
    int dpred;
    Vec2 pred;
    if (!gasly_overtake_enabled(pilot)) {
        return 0;
    }
    score = 0;
    my_steps = map_state_steps(pilot->map, pilot->me, pilot->speed);
    next_steps = map_state_steps(pilot->map, next_pos, next_speed);
    if (my_steps >= MAP_INF || next_steps >= MAP_INF) {
        return 0;
    }
    for (i = 0; i < 2; i++) {
        opp_steps = map_state_steps(pilot->map, pilot->opp[i], pilot->opp_speed[i]);
        if (opp_steps >= MAP_INF) {
            opp_steps = map_cell_distance(pilot->map, pilot->opp[i]);
        }
        pred.x = pilot->opp[i].x + pilot->opp_speed[i].x;
        pred.y = pilot->opp[i].y + pilot->opp_speed[i].y;
        dnext = manhattan(next_pos, pilot->opp[i]);
        dpred = manhattan(next_pos, pred);
        if ((manhattan(pilot->me, pilot->opp[i]) <= GASLY_OVERTAKE_RADIUS || manhattan(pilot->me, pred) <= GASLY_OVERTAKE_RADIUS) && opp_steps <= my_steps + 5) {
            if (dnext <= 1 || dpred <= 1) {
                score += 130000;
            }
            if (dnext >= 2 && dpred >= 2 && next_steps < my_steps) {
                score -= GASLY_SAFE_SIDE_BONUS;
            }
            if (next_steps < opp_steps && dnext >= 2 && dpred >= 2) {
                score -= GASLY_PASS_BONUS;
            }
            if (is_boost_acc(acc) && next_steps < my_steps - 1 && dnext >= 2 && dpred >= 2) {
                score -= GASLY_BOOST_PASS_BONUS;
            }
        }
    }
    return score;
}

static int finish_rank_score(const Pilot *pilot, Vec2 next_pos, Vec2 next_speed, int remaining)
{
    int steps;
    int fuel_need;
    int score;
    steps = map_state_steps(pilot->map, next_pos, next_speed);
    fuel_need = map_state_fuel(pilot->map, next_pos, next_speed);
    if (steps >= MAP_INF || fuel_need >= MAP_INF) {
        return MAP_INF;
    }
    score = 0;
    if (pilot->mode == 0) {
        score += fuel_need * 6000;
        score += steps * 45000;
    } else if (pilot->mode == 1) {
        score += steps * 120000;
        score += fuel_need * 1800;
    } else {
        score += steps * 135000;
        score += fuel_need * 1500;
    }
    if (remaining < fuel_need + pilot->fuel_margin) {
        score += (fuel_need + pilot->fuel_margin - remaining) * 250000;
    }
    if (remaining < fuel_need) {
        score += (fuel_need - remaining) * 1000000;
    }
    return score;
}

static int candidate_score(const Pilot *pilot, Vec2 acc, int *valid_out)
{
    Vec2 next_pos;
    Vec2 next_speed;
    int score;
    int cost;
    int remaining;
    int steps_now;
    int steps_next;
    int fuel_need;
    int sand_count;
    int current_cell_dist;
    int next_cell_dist;
    *valid_out = 0;
    if (!valid_candidate(pilot, acc, &next_pos, &next_speed)) {
        return MAP_INF;
    }
    cost = gas_cost(pilot->map, pilot->me, pilot->speed, acc);
    remaining = pilot->fuel - cost;
    if (remaining <= 0 && !map_is_finish(pilot->map, next_pos)) {
        return MAP_INF;
    }
    if (is_boost_acc(acc)) {
        if (pilot->mode != 2 || pilot->boosts <= 0) {
            return MAP_INF;
        }
        if (map_is_sand(pilot->map, pilot->me) || map_line_crosses_sand(pilot->map, pilot->me, next_pos)) {
            return MAP_INF;
        }
    }
    score = finish_rank_score(pilot, next_pos, next_speed, remaining);
    if (score >= MAP_INF) {
        return MAP_INF;
    }
    score += known_opening_bias(pilot, next_pos);
    fuel_need = map_state_fuel(pilot->map, next_pos, next_speed);
    steps_now = map_state_steps(pilot->map, pilot->me, pilot->speed);
    steps_next = map_state_steps(pilot->map, next_pos, next_speed);
    if (steps_now < MAP_INF && steps_next >= steps_now && !map_is_finish(pilot->map, next_pos)) {
        score += 70000 + (steps_next - steps_now) * 10000;
    }
    sand_count = map_count_line_sand(pilot->map, pilot->me, next_pos);
    if (sand_count >= MAP_INF) {
        return MAP_INF;
    }
    if (map_is_sand(pilot->map, next_pos)) {
        score += pilot->mode == 0 ? 80000 : 25000;
    }
    score += sand_count * (pilot->mode == 0 ? 70000 : 12000);
    score += cost * (pilot->mode == 0 ? 9000 : 3500);
    if (vec_norm2(next_speed) == 0 && !map_is_finish(pilot->map, next_pos)) {
        score += pilot->mode == 0 ? 5000000 : 900000;
    }
    if (pilot->mode == 0 && vec_norm2(next_speed) > 9) {
        score += (vec_norm2(next_speed) - 9) * 18000;
    }
    if (pilot->mode == 1 && remaining > fuel_need + pilot->fuel_margin + 25 && vec_norm2(next_speed) >= 9) {
        score -= 6000;
    }
    if (pilot->mode == 2 && remaining > fuel_need + pilot->fuel_margin + 35 && vec_norm2(next_speed) >= 16) {
        score -= 6000;
    }
    if (is_boost_acc(acc)) {
        if (remaining < fuel_need + pilot->fuel_margin + (gasly_chasing(pilot) ? 10 : 20)) {
            return MAP_INF;
        }
        if (steps_now < MAP_INF && steps_next > steps_now - 2 && !map_is_finish(pilot->map, next_pos)) {
            score += gasly_chasing(pilot) ? 150000 : 350000;
        } else {
            score -= gasly_chasing(pilot) ? 140000 : 90000;
        }
        if (opponent_score(pilot, next_pos, next_speed) > 2000 && !gasly_chasing(pilot)) {
            score += 300000;
        }
    }
    score += gasly_overtake_score(pilot, next_pos, next_speed, acc);
    score += opponent_score(pilot, next_pos, next_speed);
    if (!has_valid_next(pilot, next_pos, next_speed, remaining)) {
        score += 500000;
    }
    current_cell_dist = map_cell_distance(pilot->map, pilot->me);
    next_cell_dist = map_cell_distance(pilot->map, next_pos);
    if (current_cell_dist < MAP_INF && next_cell_dist < MAP_INF && next_cell_dist > current_cell_dist + 3) {
        score += (next_cell_dist - current_cell_dist) * 1000;
    }
    if (current_cell_dist < 40 && !map_is_finish(pilot->map, next_pos)) {
        int free_now;
        int free_next;
        free_now = free_finish_distance(pilot, pilot->me);
        free_next = free_finish_distance(pilot, next_pos);
        if (free_next < MAP_INF) {
            score += free_next * (pilot->mode == 0 ? 90000 : 30000);
            if (free_now < MAP_INF && free_next < free_now) {
                score -= (free_now - free_next) * (pilot->mode == 0 ? 120000 : 50000);
            }
        }
    }
    if (map_is_finish(pilot->map, next_pos)) {
        score -= 200000000;
    }
    if (remaining <= fuel_need + 1 && !map_is_finish(pilot->map, next_pos)) {
        score += 3000000;
    }
    *valid_out = 1;
    return score;
}


static void choose_race_profile(Pilot *pilot, const Map *map)
{
    /*
     * Profile 2 : base SavaRocket, rapide et avec boosts prudents.
     * Profile 1 : base SavaPilot, plus propre sur les circuits ou la gestion
     *             de trajectoire vaut plus que le boost.
     */
    pilot->mode = 2;
    pilot->fuel_margin = 10;

    if ((map->width == 95 && map->height == 110 && map->start_fuel == 650) ||
        (map->width == 75 && map->height == 74 && map->start_fuel == 410) ||
        (map->width == 60 && map->height == 60 && map->start_fuel == 240)) {
        pilot->mode = 1;
        pilot->fuel_margin = 12;
    }
}

void pilot_init(Pilot *pilot, const Map *map)
{
    pilot->map = map;
    choose_race_profile(pilot, map);
    pilot->ready = 0;
    pilot->turn = 0;
    pilot->fuel = map->start_fuel;
    pilot->boosts = 5;
    pilot->me = vec_make(0, 0);
    pilot->prev_me = vec_make(0, 0);
    pilot->start_me = vec_make(0, 0);
    pilot->speed = vec_make(0, 0);
    pilot->last_acc = vec_make(0, 0);
    pilot->opp[0] = vec_make(0, 0);
    pilot->opp[1] = vec_make(0, 0);
    pilot->prev_opp[0] = vec_make(0, 0);
    pilot->prev_opp[1] = vec_make(0, 0);
    pilot->opp_speed[0] = vec_make(0, 0);
    pilot->opp_speed[1] = vec_make(0, 0);
    pilot->has_opp_history = 0;
}

void pilot_update(Pilot *pilot, Vec2 me, Vec2 opp1, Vec2 opp2)
{
    Vec2 estimated;
    if (pilot->ready) {
        estimated.x = me.x - pilot->me.x;
        estimated.y = me.y - pilot->me.y;
        if (vec_norm2(estimated) <= 25) {
            pilot->speed = estimated;
        } else {
            pilot->speed = vec_make(0, 0);
        }
    } else {
        pilot->speed = vec_make(0, 0);
        pilot->start_me = me;
        pilot->ready = 1;
    }
    if (pilot->has_opp_history) {
        pilot->opp_speed[0].x = opp1.x - pilot->prev_opp[0].x;
        pilot->opp_speed[0].y = opp1.y - pilot->prev_opp[0].y;
        pilot->opp_speed[1].x = opp2.x - pilot->prev_opp[1].x;
        pilot->opp_speed[1].y = opp2.y - pilot->prev_opp[1].y;
        if (vec_norm2(pilot->opp_speed[0]) > 25) {
            pilot->opp_speed[0] = vec_make(0, 0);
        }
        if (vec_norm2(pilot->opp_speed[1]) > 25) {
            pilot->opp_speed[1] = vec_make(0, 0);
        }
    }
    pilot->prev_me = pilot->me;
    pilot->me = me;
    pilot->opp[0] = opp1;
    pilot->opp[1] = opp2;
    pilot->prev_opp[0] = opp1;
    pilot->prev_opp[1] = opp2;
    pilot->has_opp_history = 1;
    pilot->turn++;
}

Vec2 pilot_choose_acceleration(Pilot *pilot)
{
    Vec2 best;
    Vec2 acc;
    int ax_min;
    int ax_max;
    int ay_min;
    int ay_max;
    int valid;
    int score;
    int best_score;
    int best_valid;
    int cost;
    best = vec_make(0, 0);
    best_score = MAP_INF;
    best_valid = 0;
    ax_min = -1;
    ax_max = 1;
    ay_min = -1;
    ay_max = 1;
    if (pilot->mode == 2 && pilot->boosts > 0) {
        ax_min = -2;
        ax_max = 2;
        ay_min = -2;
        ay_max = 2;
    }
    for (acc.y = ay_min; acc.y <= ay_max; acc.y++) {
        for (acc.x = ax_min; acc.x <= ax_max; acc.x++) {
            if (!acceleration_allowed(pilot, acc)) {
                continue;
            }
            score = candidate_score(pilot, acc, &valid);
            if (valid && (!best_valid || score < best_score)) {
                best_valid = 1;
                best_score = score;
                best = acc;
            }
        }
    }
    if (!best_valid) {
        best.x = -pilot->speed.x;
        best.y = -pilot->speed.y;
        if (best.x < -1 || best.x > 1 || best.y < -1 || best.y > 1) {
            best = vec_make(0, 0);
        }
    }
    cost = gas_cost(pilot->map, pilot->me, pilot->speed, best);
    pilot->fuel -= cost;
    if (pilot->fuel < 0) {
        pilot->fuel = 0;
    }
    if (is_boost_acc(best) && pilot->boosts > 0) {
        pilot->boosts--;
    }
    pilot->last_acc = best;
    return best;
}
