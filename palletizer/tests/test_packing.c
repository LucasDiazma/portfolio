#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "generator.h"
#include "instance.h"
#include "solvers.h"

static int failures = 0;

#define CHECK(condition)                                                    \
    do                                                                      \
    {                                                                       \
        if (!(condition))                                                   \
        {                                                                   \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
            failures++;                                                     \
        }                                                                   \
    } while (0)

static long total_area(const Instance *instance)
{
    long area = 0;
    for (int i = 0; i < instance->count; i++)
        area += (long)instance->boxes[i].width * instance->boxes[i].height;
    return area;
}

static void test_generators(void)
{
    static const int sizes[][2] = {{1, 1}, {3, 4}, {20, 20}, {60, 35}};

    for (int s = 0; s < 4; s++)
    {
        for (int level = 1; level <= 9; level++)
        {
            int width = sizes[s][0], height = sizes[s][1];
            Instance *cut = generate_by_cutting(width, height, 42u + (unsigned int)level, level);
            CHECK(cut && total_area(cut) == (long)width * height);
            solve(cut, SOLVER_FIRST_FIT);
            CHECK(instance_all_placed(cut));
            instance_free(cut);

            Instance *random = generate_by_random_placement(width, height, 42u + (unsigned int)level, level);
            CHECK(random && random->count > 0 && total_area(random) <= (long)width * height);
            instance_free(random);
        }
    }
}

static void test_solvers(void)
{
    for (unsigned int seed = 0; seed < 6; seed++)
    {
        for (int s = 0; s < SOLVER_COUNT; s++)
        {
            Instance *instance = generate_by_random_placement(30, 20, seed, 1 + seed % 3);
            long area = total_area(instance);
            solve(instance, (Solver)s);
            CHECK(instance_is_valid(instance));
            CHECK(instance_placed_count(instance) > 0);
            CHECK(total_area(instance) == area);
            instance_free(instance);
        }
    }
}

static void test_files(void)
{
    char directory[] = "/tmp/packing_XXXXXX";
    char path[128], solution[128], loaded_path[128];
    CHECK(mkdtemp(directory));
    snprintf(path, sizeof(path), "%s/case.dat", directory);
    snprintf(solution, sizeof(solution), "%s/case_save.sol", directory);

    Instance *instance = generate_by_cutting(25, 25, 7, 9);
    CHECK(instance->count > 99);
    CHECK(instance_save(instance, path));
    Instance *loaded = instance_load(path);
    CHECK(loaded && loaded->count == instance->count && total_area(loaded) == total_area(instance));
    instance_free(loaded);

    solve(instance, SOLVER_SHELF);
    CHECK(solution_save(instance, path, directory));
    loaded = solution_load(solution, directory, loaded_path, sizeof(loaded_path));
    CHECK(loaded && instance_placed_count(loaded) == instance_placed_count(instance));
    CHECK(strcmp(loaded_path, path) == 0);
    instance_free(loaded);
    instance_free(instance);

    FILE *file = fopen(path, "w");
    fputs("3 5 5\n2 4\n1 3 1\n", file);
    fclose(file);
    loaded = instance_load(path);
    CHECK(loaded && loaded->count == 2);
    CHECK(loaded->boxes[0].width == 2 && loaded->boxes[0].height == 4 && loaded->boxes[1].id == 1);
    instance_free(loaded);

    file = fopen(path, "w");
    fputs("4 10 10\n7 5 5\n7 5 5\n7 5 5\n7 5 5\n", file);
    fclose(file);
    instance = instance_load(path);
    solve(instance, SOLVER_FIRST_FIT);
    CHECK(solution_save(instance, path, directory));
    loaded = solution_load(solution, directory, loaded_path, sizeof(loaded_path));
    CHECK(loaded && instance_placed_count(loaded) == 4 && instance_is_valid(loaded));
    instance_free(loaded);
    instance_free(instance);

    CHECK(instance_load("/nonexistent/file.dat") == NULL);
    remove(path);
    remove(solution);
    rmdir(directory);
}

int main(void)
{
    test_generators();
    test_solvers();
    test_files();
    printf(failures ? "%d checks failed\n" : "All checks passed\n", failures);
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
