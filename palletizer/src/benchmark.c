#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "instance.h"
#include "solvers.h"

#define INSTANCE_DIR "instances"
#define PATH_SIZE 512

typedef struct
{
    double time_ms;
    double coverage;
    double placed;
    int runs;
} Totals;

static bool use_all_instances = false;

static int is_instance(const struct dirent *entry)
{
    const char *name = entry->d_name;
    size_t length = strlen(name);
    if (length <= 4 || strncmp(name, "bp2d_", 5) != 0 || strcmp(name + length - 4, ".dat") != 0)
        return 0;
    return use_all_instances || !strchr(name + 5, '_');
}

static void run_instance(const char *path, FILE *detail, Totals totals[SOLVER_COUNT])
{
    for (int s = 0; s < SOLVER_COUNT; s++)
    {
        Instance *instance = instance_load(path);
        if (!instance)
            return;

        clock_t start = clock();
        solve(instance, (Solver)s);
        double time_ms = 1000.0 * (double)(clock() - start) / CLOCKS_PER_SEC;

        if (!instance_is_valid(instance))
        {
            fprintf(stderr, "%s produced an invalid packing on %s\n", solver_name((Solver)s), path);
            exit(EXIT_FAILURE);
        }

        double coverage = instance_coverage(instance);
        double placed = 100.0 * instance_placed_count(instance) / instance->count;
        totals[s].time_ms += time_ms;
        totals[s].coverage += coverage;
        totals[s].placed += placed;
        totals[s].runs++;
        fprintf(detail, "%s,%s,%.6f,%.6f,%.6f\n", path, solver_name((Solver)s), time_ms, coverage, placed);
        instance_free(instance);
    }
}

static int usage(const char *program)
{
    fprintf(stderr, "Usage: %s [--all] [--detail FILE] [--summary FILE] [--max-boxes N]\n", program);
    return EXIT_FAILURE;
}

int main(int argc, char **argv)
{
    const char *detail_path = "results/stats_detail.csv";
    const char *summary_path = "results/stats_summary.csv";
    int max_boxes = 1000;

    for (int i = 1; i < argc; i++)
    {
        bool has_value = i + 1 < argc;
        if (strcmp(argv[i], "--all") == 0)
            use_all_instances = true;
        else if (strcmp(argv[i], "--detail") == 0 && has_value)
            detail_path = argv[++i];
        else if (strcmp(argv[i], "--summary") == 0 && has_value)
            summary_path = argv[++i];
        else if (strcmp(argv[i], "--max-boxes") == 0 && has_value)
            max_boxes = atoi(argv[++i]);
        else
            return usage(argv[0]);
    }

    struct dirent **entries;
    int entry_count = scandir(INSTANCE_DIR, &entries, is_instance, alphasort);
    if (entry_count <= 0)
    {
        fprintf(stderr, "No bp2d_*.dat instance found in %s/\n", INSTANCE_DIR);
        return EXIT_FAILURE;
    }

    FILE *detail = fopen(detail_path, "w");
    FILE *summary = fopen(summary_path, "w");
    if (!detail || !summary)
    {
        fprintf(stderr, "Cannot write %s or %s\n", detail_path, summary_path);
        return EXIT_FAILURE;
    }

    Totals totals[SOLVER_COUNT] = {0};
    int used = 0;
    fprintf(detail, "instance,solver,time_ms,coverage_pct,placed_boxes_pct\n");
    for (int i = 0; i < entry_count; i++)
    {
        char path[PATH_SIZE];
        snprintf(path, sizeof(path), "%s/%s", INSTANCE_DIR, entries[i]->d_name);
        free(entries[i]);

        Instance *instance = instance_load(path);
        bool usable = instance && instance->count > 0 && instance->count <= max_boxes;
        instance_free(instance);
        if (!usable)
        {
            fprintf(stderr, "Skipped %s\n", path);
            continue;
        }
        run_instance(path, detail, totals);
        used++;
    }
    free(entries);

    fprintf(summary, "solver,instances,mean_time_ms,mean_coverage_pct,mean_placed_boxes_pct\n");
    for (int s = 0; s < SOLVER_COUNT && used > 0; s++)
        fprintf(summary, "%s,%d,%.6f,%.6f,%.6f\n", solver_name((Solver)s), totals[s].runs,
                totals[s].time_ms / totals[s].runs, totals[s].coverage / totals[s].runs,
                totals[s].placed / totals[s].runs);

    fclose(detail);
    fclose(summary);
    printf("%d instances written to %s and %s\n", used, detail_path, summary_path);
    return EXIT_SUCCESS;
}
