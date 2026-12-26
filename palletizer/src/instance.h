#ifndef INSTANCE_H
#define INSTANCE_H

#include <stdbool.h>

typedef struct
{
    int id;
    int rank;
    int width;
    int height;
    int x;
    int y;
    bool placed;
    bool rotated;
} Box;

typedef struct
{
    int width;
    int height;
    int count;
    Box *boxes;
} Instance;

Instance *instance_create(int count, int width, int height);
void instance_free(Instance *instance);

Instance *instance_load(const char *path);
bool instance_save(const Instance *instance, const char *path);

Instance *solution_load(const char *path, const char *instance_dir, char *instance_path, int path_size);
bool solution_save(const Instance *instance, const char *instance_path, const char *save_dir);

void instance_clear_placement(Instance *instance);
bool box_fits(const Instance *instance, const Box *box, int x, int y);
bool instance_all_placed(const Instance *instance);
bool instance_is_valid(const Instance *instance);
int instance_placed_count(const Instance *instance);
double instance_coverage(const Instance *instance);

#endif
