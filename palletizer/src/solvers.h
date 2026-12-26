#ifndef SOLVERS_H
#define SOLVERS_H

#include "instance.h"

typedef enum
{
    SOLVER_FIRST_FIT,
    SOLVER_SEARCH,
    SOLVER_GUILLOTINE,
    SOLVER_SHELF,
    SOLVER_COUNT
} Solver;

const char *solver_name(Solver solver);
void solve(Instance *instance, Solver solver);

#endif
