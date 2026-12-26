#include "generator.h"

#include <stdlib.h>
#include <string.h>

static int max_int(int a, int b)
{
    return a > b ? a : b;
}

static int min_int(int a, int b)
{
    return a < b ? a : b;
}

static bool area_is_free(const bool *occupied, int stride, int x, int y, int width, int height)
{
    for (int row = y; row < y + height; row++)
        for (int column = x; column < x + width; column++)
            if (occupied[row * stride + column])
                return false;
    return true;
}

static void add_box(Instance *instance, bool *occupied, int x, int y, int width, int height)
{
    for (int row = y; row < y + height; row++)
        memset(&occupied[row * instance->width + x], true, (size_t)width * sizeof(bool));

    Box *box = &instance->boxes[instance->count];
    box->id = instance->count;
    box->rank = instance->count;
    box->width = width;
    box->height = height;
    instance->count++;
}

static Instance *create_empty(int width, int height, bool **occupied)
{
    if (width <= 0 || height <= 0)
        return NULL;

    *occupied = calloc((size_t)width * height, sizeof(bool));
    Instance *instance = instance_create(width * height, width, height);
    if (!*occupied || !instance)
    {
        free(*occupied);
        instance_free(instance);
        return NULL;
    }
    instance->count = 0;
    return instance;
}

Instance *generate_by_cutting(int width, int height, unsigned int seed, double difficulty)
{
    bool *occupied;
    Instance *instance = create_empty(width, height, &occupied);
    if (!instance)
        return NULL;

    if (difficulty < 1.0)
        difficulty = 1.0;
    int max_width = max_int((int)(width / difficulty), 1);
    int max_height = max_int((int)(height / difficulty), 1);
    srand(seed);

    for (int y = 0; y < height; y++)
    {
        for (int x = 0; x < width; x++)
        {
            if (occupied[y * width + x])
                continue;

            int box_width = min_int(rand() % max_width + rand() % 2 + 1, width - x);
            int box_height = min_int(rand() % max_height + rand() % 2 + 1, height - y);
            while (!area_is_free(occupied, width, x, y, box_width, box_height))
            {
                if (box_width > 1)
                    box_width--;
                else
                    box_height--;
            }
            add_box(instance, occupied, x, y, box_width, box_height);
        }
    }

    free(occupied);
    return instance;
}

Instance *generate_by_random_placement(int width, int height, unsigned int seed, double difficulty)
{
    static const int size_divisor[] = {2, 3, 5};
    static const int attempts_per_cell[] = {2, 4, 8};

    bool *occupied;
    Instance *instance = create_empty(width, height, &occupied);
    if (!instance)
        return NULL;

    int level = min_int(max_int((int)difficulty, 1), 3) - 1;
    int max_width = max_int(width / size_divisor[level], 1);
    int max_height = max_int(height / size_divisor[level], 1);
    int remaining = width * height;
    long attempts = (long)remaining * attempts_per_cell[level];
    srand(seed);

    while (remaining > 0 && attempts-- > 0)
    {
        int x = rand() % width;
        int y = rand() % height;
        if (occupied[y * width + x])
            continue;

        int box_width = rand() % max_width + 1;
        int box_height = rand() % max_height + 1;
        if (level == 2 && rand() % 100 < 40)
        {
            if (rand() % 2)
                box_width = 1;
            else
                box_height = 1;
        }
        box_width = min_int(box_width, width - x);
        box_height = min_int(box_height, height - y);

        if (area_is_free(occupied, width, x, y, box_width, box_height))
        {
            add_box(instance, occupied, x, y, box_width, box_height);
            remaining -= box_width * box_height;
        }
    }

    free(occupied);
    return instance;
}
