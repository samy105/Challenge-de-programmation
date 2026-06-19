#include "map.h"
#include "pilot.h"
#include "path.h"
#include <stdio.h>
#include <stdlib.h>

#define LINE_SIZE 256

int main(void)
{
    Map map;
    Pilot pilot;
    char line[LINE_SIZE];
    Vec2 me;
    Vec2 opp1;
    Vec2 opp2;
    Vec2 acc;

    if (!map_read(&map)) {
        return EXIT_FAILURE;
    }
    pilot_init(&pilot, &map);
    while (fgets(line, LINE_SIZE, stdin) != NULL) {
        if (sscanf(line, "%d %d %d %d %d %d", &me.x, &me.y, &opp1.x, &opp1.y, &opp2.x, &opp2.y) != 6) {
            continue;
        }
        pilot_update(&pilot, me, opp1, opp2);
        acc = pilot_choose_acceleration(&pilot);
        printf("%d %d\n", acc.x, acc.y);
        fflush(stdout);
    }
    map_free(&map);
    return EXIT_SUCCESS;
}
