#include "solvers.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define SEARCH_TIME_LIMIT_MS 150.0
#define EXACT_SEARCH_MAX_BOXES 25
#define CLOCK_CHECK_INTERVAL 256

typedef struct
{
    int x, y, width, height;
} Rect;

typedef struct
{
    Rect *items;
    int count;
    int capacity;
} RectList;

typedef int (*BoxOrder)(const void *, const void *);

static int min_int(int a, int b)
{
    return a < b ? a : b;
}

static int max_int(int a, int b)
{
    return a > b ? a : b;
}

static long box_area(const Box *box)
{
    return (long)box->width * box->height;
}

static int compare_long(long a, long b)
{
    return (a > b) - (a < b);
}

static int by_rank(const void *a, const void *b)
{
    return ((const Box *)a)->rank - ((const Box *)b)->rank;
}

static int by_area_desc(const void *a, const void *b)
{
    const Box *left = a, *right = b;
    int order = compare_long(box_area(right), box_area(left));
    if (order == 0)
        order = max_int(right->width, right->height) - max_int(left->width, left->height);
    return order ? order : by_rank(a, b);
}

static int by_height_desc(const void *a, const void *b)
{
    const Box *left = a, *right = b;
    int order = right->height - left->height;
    if (order == 0)
        order = right->width - left->width;
    return order ? order : by_rank(a, b);
}

static void reset(Instance *instance, BoxOrder order)
{
    instance_clear_placement(instance);
    qsort(instance->boxes, (size_t)instance->count, sizeof(Box), order);
}

static void place(Box *box, int x, int y)
{
    box->x = x;
    box->y = y;
    box->placed = true;
}

static void grid_fill(unsigned char *grid, int stride, const Box *box, unsigned char value)
{
    for (int row = box->y; row < box->y + box->height; row++)
        memset(&grid[row * stride + box->x], value, (size_t)box->width);
}

static int grid_blocking_column(const unsigned char *grid, int stride, int x, int y, int width, int height)
{
    for (int row = y; row < y + height; row++)
    {
        const unsigned char *cells = &grid[row * stride + x];
        const unsigned char *blocked = memrchr(cells, 1, (size_t)width);
        if (blocked)
            return x + (int)(blocked - cells);
    }
    return -1;
}

static bool grid_is_free(const unsigned char *grid, int stride, int x, int y, int width, int height)
{
    return grid_blocking_column(grid, stride, x, y, width, height) < 0;
}

static int grid_first_fit(const unsigned char *grid, const Instance *instance, const Box *box, int start)
{
    int stride = instance->width;
    int x = start % stride;
    for (int y = start / stride; y <= instance->height - box->height; y++, x = 0)
    {
        while (x <= stride - box->width)
        {
            int blocked = grid_blocking_column(grid, stride, x, y, box->width, box->height);
            if (blocked < 0)
                return y * stride + x;
            x = blocked + 1;
        }
    }
    return -1;
}

static void place_remaining_first_fit(Instance *instance)
{
    int width = instance->width, height = instance->height;
    unsigned char *grid = calloc((size_t)width * height, 1);
    int *next_start = calloc((size_t)(width + 1) * (height + 1), sizeof(int));
    long free_area = (long)width * height;

    for (int i = 0; grid && i < instance->count; i++)
    {
        if (!instance->boxes[i].placed)
            continue;
        grid_fill(grid, width, &instance->boxes[i], 1);
        free_area -= box_area(&instance->boxes[i]);
    }

    for (int i = 0; grid && next_start && i < instance->count; i++)
    {
        Box *box = &instance->boxes[i];
        if (box->placed || box->width > width || box->height > height || box_area(box) > free_area)
            continue;

        int *start = &next_start[box->height * (width + 1) + box->width];
        if (*start >= 0)
            *start = grid_first_fit(grid, instance, box, *start);
        if (*start < 0)
            continue;
        place(box, *start % width, *start / width);
        grid_fill(grid, width, box, 1);
        free_area -= box_area(box);
    }
    free(grid);
    free(next_start);
}

static void solve_first_fit(Instance *instance)
{
    reset(instance, by_rank);
    place_remaining_first_fit(instance);
}

static void solve_shelf(Instance *instance)
{
    reset(instance, by_area_desc);

    int shelf_y = 0;
    bool shelf_opened = true;
    while (shelf_opened)
    {
        int shelf_height = 0;
        int cursor_x = 0;
        shelf_opened = false;

        for (int i = 0; i < instance->count; i++)
        {
            Box *box = &instance->boxes[i];
            if (box->placed || cursor_x + box->width > instance->width)
                continue;
            if (!shelf_opened)
            {
                if (shelf_y + box->height > instance->height)
                    continue;
                shelf_height = box->height;
                shelf_opened = true;
            }
            if (box->height <= shelf_height)
            {
                place(box, cursor_x, shelf_y);
                cursor_x += box->width;
            }
        }
        shelf_y += shelf_height;
    }
    place_remaining_first_fit(instance);
}

static void rects_push(RectList *list, Rect rect)
{
    if (rect.width <= 0 || rect.height <= 0)
        return;
    if (list->count == list->capacity)
    {
        int capacity = list->capacity ? 2 * list->capacity : 16;
        Rect *items = realloc(list->items, (size_t)capacity * sizeof(Rect));
        if (!items)
            return;
        list->items = items;
        list->capacity = capacity;
    }
    list->items[list->count++] = rect;
}

static Rect rects_take(RectList *list, int index)
{
    Rect rect = list->items[index];
    list->items[index] = list->items[--list->count];
    return rect;
}

static int rects_best_area_fit(const RectList *list, const Box *box)
{
    int best = -1;
    long best_waste = LONG_MAX;
    int best_side = INT_MAX;

    for (int i = 0; i < list->count; i++)
    {
        const Rect *rect = &list->items[i];
        if (box->width > rect->width || box->height > rect->height)
            continue;
        long waste = (long)rect->width * rect->height - box_area(box);
        int side = min_int(rect->width - box->width, rect->height - box->height);
        if (waste < best_waste || (waste == best_waste && side < best_side))
        {
            best = i;
            best_waste = waste;
            best_side = side;
        }
    }
    return best;
}

static void place_with_guillotine(Instance *instance, bool split_longest_side)
{
    RectList free_rects = {0};
    rects_push(&free_rects, (Rect){0, 0, instance->width, instance->height});

    for (int i = 0; i < instance->count; i++)
    {
        Box *box = &instance->boxes[i];
        int index = rects_best_area_fit(&free_rects, box);
        if (index < 0)
            continue;

        Rect rect = rects_take(&free_rects, index);
        place(box, rect.x, rect.y);

        int spare_width = rect.width - box->width;
        int spare_height = rect.height - box->height;
        bool full_height_right = split_longest_side && spare_width > spare_height;

        rects_push(&free_rects, (Rect){rect.x + box->width, rect.y, spare_width,
                                       full_height_right ? rect.height : box->height});
        rects_push(&free_rects, (Rect){rect.x, rect.y + box->height,
                                       full_height_right ? box->width : rect.width, spare_height});
    }
    free(free_rects.items);
}

static void solve_guillotine(Instance *instance)
{
    reset(instance, by_height_desc);
    place_with_guillotine(instance, false);
    place_remaining_first_fit(instance);
}

static double elapsed_ms(clock_t start)
{
    return 1000.0 * (double)(clock() - start) / CLOCKS_PER_SEC;
}

typedef struct
{
    Instance *instance;
    unsigned char *grid;
    Box *best_boxes;
    long best_area;
    long *remaining_area;
    clock_t start;
    unsigned long nodes;
    bool stopped;
} Search;

static void search_boxes(Search *search, int index, long area)
{
    Instance *instance = search->instance;

    if (search->stopped)
        return;
    if (++search->nodes % CLOCK_CHECK_INTERVAL == 0 && elapsed_ms(search->start) > SEARCH_TIME_LIMIT_MS)
    {
        search->stopped = true;
        return;
    }
    if (area > search->best_area)
    {
        search->best_area = area;
        memcpy(search->best_boxes, instance->boxes, (size_t)instance->count * sizeof(Box));
        if (area == search->remaining_area[0])
            search->stopped = true;
    }
    if (index == instance->count || area + search->remaining_area[index] <= search->best_area)
        return;

    Box *box = &instance->boxes[index];
    bool could_place = false;
    for (int y = 0; y <= instance->height - box->height && !search->stopped; y++)
    {
        for (int x = 0; x <= instance->width - box->width && !search->stopped; x++)
        {
            if (!grid_is_free(search->grid, instance->width, x, y, box->width, box->height))
                continue;
            could_place = true;
            place(box, x, y);
            grid_fill(search->grid, instance->width, box, 1);
            search_boxes(search, index + 1, area + box_area(box));
            grid_fill(search->grid, instance->width, box, 0);
            box->placed = false;
        }
    }
    if (!could_place)
        search_boxes(search, index + 1, area);
}

static void solve_by_backtracking(Instance *instance)
{
    size_t count = (size_t)instance->count;
    Search search = {
        .instance = instance,
        .grid = calloc((size_t)instance->width * instance->height, 1),
        .best_boxes = malloc((count + 1) * sizeof(Box)),
        .best_area = -1,
        .remaining_area = calloc(count + 1, sizeof(long)),
        .start = clock(),
    };

    if (search.grid && search.best_boxes && search.remaining_area)
    {
        for (int i = instance->count - 1; i >= 0; i--)
            search.remaining_area[i] = search.remaining_area[i + 1] + box_area(&instance->boxes[i]);
        search_boxes(&search, 0, 0);
        memcpy(instance->boxes, search.best_boxes, count * sizeof(Box));
    }
    free(search.grid);
    free(search.best_boxes);
    free(search.remaining_area);
}

static unsigned int next_random(unsigned int *state)
{
    *state ^= *state << 13;
    *state ^= *state >> 17;
    *state ^= *state << 5;
    return *state;
}

static void shuffle_boxes(Box *boxes, int count, unsigned int *state)
{
    for (int i = count - 1; i > 0; i--)
    {
        int j = (int)(next_random(state) % (unsigned int)(i + 1));
        Box box = boxes[i];
        boxes[i] = boxes[j];
        boxes[j] = box;
    }
}

static void solve_by_random_restarts(Instance *instance)
{
    size_t size = (size_t)instance->count * sizeof(Box);
    Box *best_boxes = malloc(size);
    if (!best_boxes)
    {
        place_remaining_first_fit(instance);
        return;
    }

    int trials = instance->count <= 80 ? 60 : 20;
    double best_coverage = -1.0;
    unsigned int state = 2463534242u;
    clock_t start = clock();

    for (int trial = 0; trial < trials && best_coverage < 100.0; trial++)
    {
        if (trial > 0 && elapsed_ms(start) > SEARCH_TIME_LIMIT_MS)
            break;
        if (trial > 0)
        {
            shuffle_boxes(instance->boxes, instance->count, &state);
            qsort(instance->boxes, (size_t)min_int(instance->count, 60), sizeof(Box), by_area_desc);
            instance_clear_placement(instance);
        }
        place_with_guillotine(instance, true);
        place_remaining_first_fit(instance);

        double coverage = instance_coverage(instance);
        if (coverage > best_coverage)
        {
            best_coverage = coverage;
            memcpy(best_boxes, instance->boxes, size);
        }
    }
    memcpy(instance->boxes, best_boxes, size);
    free(best_boxes);
}

static void solve_search(Instance *instance)
{
    reset(instance, by_area_desc);
    if (instance->count <= EXACT_SEARCH_MAX_BOXES)
        solve_by_backtracking(instance);
    else
        solve_by_random_restarts(instance);
    place_remaining_first_fit(instance);
}

const char *solver_name(Solver solver)
{
    static const char *names[SOLVER_COUNT] = {"first_fit", "search", "guillotine", "shelf"};
    return solver < SOLVER_COUNT ? names[solver] : "unknown";
}

void solve(Instance *instance, Solver solver)
{
    static void (*const solvers[SOLVER_COUNT])(Instance *) = {
        solve_first_fit, solve_search, solve_guillotine, solve_shelf};

    if (instance && instance->count > 0 && solver < SOLVER_COUNT)
        solvers[solver](instance);
}
