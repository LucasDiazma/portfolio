#include "instance.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LINE_SIZE 256
#define NAME_SIZE 256

Instance *instance_create(int count, int width, int height)
{
    Instance *instance = malloc(sizeof(*instance));
    if (!instance)
        return NULL;

    instance->width = width;
    instance->height = height;
    instance->count = count > 0 ? count : 0;
    instance->boxes = calloc((size_t)instance->count + 1, sizeof(Box));
    if (!instance->boxes)
    {
        free(instance);
        return NULL;
    }
    return instance;
}

void instance_free(Instance *instance)
{
    if (!instance)
        return;
    free(instance->boxes);
    free(instance);
}

Instance *instance_load(const char *path)
{
    FILE *file = fopen(path, "r");
    if (!file)
        return NULL;

    char line[LINE_SIZE];
    int declared = 0, width = 0, height = 0;
    if (!fgets(line, sizeof(line), file) ||
        sscanf(line, "%d %d %d", &declared, &width, &height) != 3 ||
        declared < 0 || width <= 0 || height <= 0)
    {
        fclose(file);
        return NULL;
    }

    Instance *instance = instance_create(declared, width, height);
    if (!instance)
    {
        fclose(file);
        return NULL;
    }

    int loaded = 0;
    while (loaded < declared && fgets(line, sizeof(line), file))
    {
        int id = 0, box_width = 0, box_height = 0;
        int fields = sscanf(line, "%d %d %d", &id, &box_width, &box_height);

        if (fields == 2 && loaded == 0)
        {
            box_height = box_width;
            box_width = id;
            id = 0;
        }
        else if (fields != 3)
        {
            continue;
        }
        if (box_width <= 0 || box_height <= 0)
            continue;

        Box *box = &instance->boxes[loaded];
        box->id = id;
        box->rank = loaded;
        box->width = box_width;
        box->height = box_height;
        loaded++;
    }
    fclose(file);

    if (loaded < declared)
        fprintf(stderr, "%s: %d boxes declared, %d read\n", path, declared, loaded);
    instance->count = loaded;
    return instance;
}

bool instance_save(const Instance *instance, const char *path)
{
    FILE *file = fopen(path, "w");
    if (!file)
        return false;

    fprintf(file, "%d %d %d\n", instance->count, instance->width, instance->height);
    for (int i = 0; i < instance->count; i++)
    {
        const Box *box = &instance->boxes[i];
        fprintf(file, "%d %d %d\n", box->id, box->width, box->height);
    }
    return fclose(file) == 0;
}

static void base_name(const char *path, char *out, size_t size)
{
    const char *slash = strrchr(path, '/');
    snprintf(out, size, "%s", slash ? slash + 1 : path);

    char *dot = strrchr(out, '.');
    if (dot && (strcmp(dot, ".dat") == 0 || strcmp(dot, ".sol") == 0))
        *dot = '\0';
}

static void rotate_box(Box *box)
{
    int width = box->width;
    box->width = box->height;
    box->height = width;
    box->rotated = !box->rotated;
}

static Box *find_unplaced_box(Instance *instance, int id)
{
    for (int i = 0; i < instance->count; i++)
        if (instance->boxes[i].id == id && !instance->boxes[i].placed)
            return &instance->boxes[i];
    return NULL;
}

Instance *solution_load(const char *path, const char *instance_dir, char *instance_path, int path_size)
{
    FILE *file = fopen(path, "r");
    if (!file)
        return NULL;

    char raw_name[NAME_SIZE], objective[32];
    int rotation_allowed = 0, objective_value = 0;
    if (fscanf(file, "%255s %d", raw_name, &rotation_allowed) != 2 ||
        fscanf(file, "%31s %d", objective, &objective_value) != 2)
    {
        fclose(file);
        return NULL;
    }

    char name[NAME_SIZE];
    base_name(raw_name, name, sizeof(name));
    snprintf(instance_path, (size_t)path_size, "%s/%s.dat", instance_dir, name);

    Instance *instance = instance_load(instance_path);
    if (!instance)
    {
        fclose(file);
        return NULL;
    }

    int id, x, y, rotation;
    while (fscanf(file, "%d %d %d %d", &id, &x, &y, &rotation) == 4)
    {
        Box *box = find_unplaced_box(instance, id);
        if (!box)
            continue;
        bool rotate = rotation_allowed && rotation == 1;
        if (rotate)
            rotate_box(box);
        if (box_fits(instance, box, x, y))
        {
            box->x = x;
            box->y = y;
            box->placed = true;
        }
        else if (rotate)
        {
            rotate_box(box);
        }
    }
    fclose(file);
    return instance;
}

bool solution_save(const Instance *instance, const char *instance_path, const char *save_dir)
{
    char name[NAME_SIZE], path[2 * NAME_SIZE];
    base_name(instance_path, name, sizeof(name));
    snprintf(path, sizeof(path), "%s/%s_save.sol", save_dir, name);

    FILE *file = fopen(path, "w");
    if (!file)
        return false;

    bool any_rotated = false;
    for (int i = 0; i < instance->count; i++)
        any_rotated |= instance->boxes[i].placed && instance->boxes[i].rotated;

    fprintf(file, "%s %d\n", name, any_rotated);
    fprintf(file, "max_nb %d\n", instance_placed_count(instance));
    for (int i = 0; i < instance->count; i++)
    {
        const Box *box = &instance->boxes[i];
        if (box->placed)
            fprintf(file, "%d %d %d %d\n", box->id, box->x, box->y, box->rotated);
    }
    return fclose(file) == 0;
}

void instance_clear_placement(Instance *instance)
{
    for (int i = 0; i < instance->count; i++)
        instance->boxes[i].placed = false;
}

static bool boxes_overlap(const Box *a, const Box *b)
{
    return a->x < b->x + b->width && b->x < a->x + a->width &&
           a->y < b->y + b->height && b->y < a->y + a->height;
}

bool box_fits(const Instance *instance, const Box *box, int x, int y)
{
    Box moved = *box;
    moved.x = x;
    moved.y = y;

    if (x < 0 || y < 0 || x + box->width > instance->width || y + box->height > instance->height)
        return false;

    for (int i = 0; i < instance->count; i++)
    {
        const Box *other = &instance->boxes[i];
        if (other != box && other->placed && boxes_overlap(&moved, other))
            return false;
    }
    return true;
}

int instance_placed_count(const Instance *instance)
{
    int placed = 0;
    for (int i = 0; i < instance->count; i++)
        placed += instance->boxes[i].placed;
    return placed;
}

bool instance_all_placed(const Instance *instance)
{
    return instance->count > 0 && instance_placed_count(instance) == instance->count;
}

bool instance_is_valid(const Instance *instance)
{
    for (int i = 0; i < instance->count; i++)
    {
        const Box *box = &instance->boxes[i];
        if (box->placed && !box_fits(instance, box, box->x, box->y))
            return false;
    }
    return true;
}

double instance_coverage(const Instance *instance)
{
    double area = 0.0;
    for (int i = 0; i < instance->count; i++)
    {
        const Box *box = &instance->boxes[i];
        if (box->placed)
            area += (double)box->width * box->height;
    }
    return 100.0 * area / ((double)instance->width * instance->height);
}
