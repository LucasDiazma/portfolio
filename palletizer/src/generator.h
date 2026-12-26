#ifndef GENERATOR_H
#define GENERATOR_H

#include "instance.h"

Instance *generate_by_cutting(int width, int height, unsigned int seed, double difficulty);
Instance *generate_by_random_placement(int width, int height, unsigned int seed, double difficulty);

#endif
