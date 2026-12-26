#ifndef ACHIEVEMENTS_H
#define ACHIEVEMENTS_H

#include <stdbool.h>

typedef enum
{
    ACHIEVEMENT_WIN,
    ACHIEVEMENT_CUSTOM,
    ACHIEVEMENT_HELLO,
    ACHIEVEMENT_COUNT
} Achievement;

void achievements_load(bool unlocked[ACHIEVEMENT_COUNT]);
void achievements_set(bool unlocked[ACHIEVEMENT_COUNT], Achievement achievement, bool value);

#endif
