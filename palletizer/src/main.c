#include <dirent.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "achievements.h"
#include "generator.h"
#include "instance.h"
#include "solvers.h"
#include "ui.h"

#define INSTANCE_DIR "instances"
#define SAVE_DIR "save"
#define PROJECT_MARKER "assets/fonts/PixelifySans.ttf"

#define UNIT 20
#define PANEL_WIDTH 400
#define FRAME_MS 16
#define PATH_SIZE 512
#define FIELD_SIZE 16
#define FIELD_MAX_LENGTH 3
#define DEFAULT_BOARD_SIDE 20
#define MAX_BOARD_SIDE 200
#define MAX_PLAY_SIDE 760
#define MIN_CELL 1
#define MAX_CELL 80
#define SCROLL_STEP 40
#define FILE_SCROLL_FACTOR 6
#define ROW_HEIGHT 60
#define MIN_CLICK_SIZE 24
#define MESSAGE_MS 4000
#define MESSAGE_SIZE 128
#define MAX_SCREENS 16

typedef enum
{
    SCREEN_MENU,
    SCREEN_PLAY,
    SCREEN_LOAD,
    SCREEN_CUSTOM,
    SCREEN_CREDITS,
    SCREEN_ACHIEVEMENTS
} Screen;

typedef enum
{
    FIELD_WIDTH,
    FIELD_HEIGHT,
    FIELD_DIFFICULTY,
    FIELD_CUSTOM_WIDTH,
    FIELD_CUSTOM_HEIGHT,
    FIELD_CUSTOM_BOXES,
    FIELD_NONE
} Field;

typedef struct
{
    char **names;
    int count;
    int scroll;
} FileList;

typedef struct
{
    Instance *instance;
    SDL_Rect board;
    SDL_Rect list;
    int cell;
    int list_cell;
    int scroll;
    int selected;
    bool dragging;
    Box origin;
    SDL_Point grab;
} Table;

typedef struct
{
    bool running;
    Screen screens[MAX_SCREENS];
    int depth;
    SDL_Point mouse;

    Table play;
    char play_path[PATH_SIZE];
    bool won;
    bool solved_by_computer;
    bool solver_menu;
    bool show_cells;

    bool generator_menu;
    bool random_generator;
    char fields[FIELD_CUSTOM_BOXES][FIELD_SIZE];
    Field focus;
    bool replace_field;

    Table custom;
    TextEditor editor;

    FileList instances;
    FileList saves;
    int credits_scroll;

    char message[MESSAGE_SIZE];
    Uint32 message_end;

    bool achievements[ACHIEVEMENT_COUNT];
    SDL_Texture *mascot;
    SDL_Texture *trophies[ACHIEVEMENT_COUNT];
    SDL_Texture *achievement_images[ACHIEVEMENT_COUNT];
} App;

static const char *const CREDITS =
    "Project made by:\n"
    "- DIAZ Lucas\n"
    "- MOUSTAOUI Houda\n"
    "- PETITPREZ-RICHARD Maximilien\n\n"
    "In close collaboration with:\n"
    "- CLEMENCEAU Paul\n\n"
    "Roles:\n"
    "- Lead developer: DIAZ Lucas\n"
    "- Assistant developer: PETITPREZ-RICHARD Maximilien\n"
    "- Art direction: DIAZ Lucas\n"
    "- Credits, achievements, README: PETITPREZ-RICHARD Maximilien\n"
    "- Report: MOUSTAOUI Houda\n"
    "- Heuristics: PETITPREZ-RICHARD Maximilien, MOUSTAOUI Houda, DIAZ Lucas\n\n"
    "Optimisation project, 2025-2026, University of Bordeaux.";

static const SDL_Rect MENU_PLAY = {480, 560, 250, 50};
static const SDL_Rect MENU_CUSTOM = {480, 620, 250, 50};
static const SDL_Rect MENU_LOAD = {480, 680, 250, 50};
static const SDL_Rect CREDITS_AREA = {20, 110, 1160, 1060};
static const SDL_Rect MENU_CREDITS = {480, 740, 250, 50};
static const SDL_Rect MENU_ACHIEVEMENTS = {60, 890, 80, 80};
static const SDL_Rect MASCOT = {1040, 860, 130, 140};
static const SDL_Rect MASCOT_IMAGE = {720, 790, 524, 259};
static const SDL_Rect GENERATOR_PANEL = {760, 400, 410, 300};
static const SDL_Rect GENERATOR_WIDTH = {780, 420, 180, 50};
static const SDL_Rect GENERATOR_HEIGHT = {970, 420, 180, 50};
static const SDL_Rect GENERATOR_DIFFICULTY = {780, 480, 370, 50};
static const SDL_Rect GENERATOR_CUTTING = {780, 550, 370, 50};
static const SDL_Rect GENERATOR_RANDOM = {780, 610, 370, 50};

static const SDL_Rect PLAY_LOAD = {560, 40, 150, 50};
static const SDL_Rect PLAY_SAVE = {720, 40, 150, 50};
static const SDL_Rect PLAY_SOLVERS = {880, 40, 150, 50};
static const SDL_Rect BACK = {1040, 40, 130, 50};
static const SDL_Rect PLAY_MESSAGE = {420, 120, 750, 60};
static const SDL_Rect WON_BANNER = {600, 520, 400, 120};
static const SDL_Rect PLAY_AGAIN = {680, 660, 240, 80};

static const struct
{
    SDL_Rect rect;
    const char *label;
    Solver solver;
} SOLVER_BUTTONS[] = {
    {{720, 100, 150, 50}, "AUTO", SOLVER_FIRST_FIT},
    {{880, 100, 150, 50}, "LUCAS", SOLVER_SEARCH},
    {{720, 160, 150, 50}, "HOUDA", SOLVER_SHELF},
    {{880, 160, 150, 50}, "MAX", SOLVER_GUILLOTINE},
};

static const SDL_Rect PLAY_BOARD_AREA = {PANEL_WIDTH + UNIT, 230, 760, 950};
static const SDL_Rect PLAY_LIST = {0, 0, PANEL_WIDTH, WINDOW_SIZE};

static const SDL_Rect CUSTOM_WIDTH = {20, 200, 170, 40};
static const SDL_Rect CUSTOM_HEIGHT = {210, 200, 170, 40};
static const SDL_Rect CUSTOM_EDITOR = {20, 300, 360, 280};
static const SDL_Rect CUSTOM_LIST = {20, 600, 360, 580};
static const SDL_Rect CUSTOM_SAVE = {880, 230, 150, 50};
static const SDL_Rect CUSTOM_BACK = {1040, 230, 130, 50};
static const SDL_Rect CUSTOM_MESSAGE = {410, 230, 460, 50};
static const SDL_Rect CUSTOM_BOARD_AREA = {PANEL_WIDTH + UNIT, 300, 760, 880};

static const SDL_Rect LOAD_MESSAGE = {120, 40, 900, 50};
static const SDL_Rect INSTANCE_LIST = {120, 170, 420, 1000};
static const SDL_Rect SAVE_LIST = {620, 170, 420, 1000};

static const SDL_Rect TROPHY_SHELF = {920, 160, 250, 800};

static Screen current_screen(const App *app)
{
    return app->screens[app->depth];
}

static void show_message(App *app, const char *format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    vsnprintf(app->message, sizeof(app->message), format, arguments);
    va_end(arguments);
    app->message_end = SDL_GetTicks() + MESSAGE_MS;
}

static void draw_message(const App *app, SDL_Rect rect)
{
    if (app->message[0] && !SDL_TICKS_PASSED(SDL_GetTicks(), app->message_end))
        ui_text_centered(FONT_MAIN, app->message, rect, COLOR_HIGHLIGHT);
}

static void set_focus(App *app, Field field)
{
    app->focus = field;
    app->replace_field = true;
    if (field == FIELD_NONE)
        SDL_StopTextInput();
    else
        SDL_StartTextInput();
}

static void table_layout(Table *table, SDL_Rect area)
{
    const Instance *instance = table->instance;
    int cell = SDL_min(area.w / instance->width, area.h / instance->height);
    table->cell = SDL_clamp(cell, MIN_CELL, MAX_CELL);
    table->board.w = instance->width * table->cell;
    table->board.h = instance->height * table->cell;
    table->board.x = area.x + (area.w - table->board.w) / 2;
    table->board.y = area.y + (area.h - table->board.h) / 2;

    int longest_side = 1;
    for (int i = 0; i < instance->count; i++)
        longest_side = SDL_max(longest_side, SDL_max(instance->boxes[i].width, instance->boxes[i].height));
    table->list_cell = SDL_clamp((table->list.w - 3 * UNIT) / longest_side, 1, table->cell);
}

static void table_set(Table *table, Instance *instance, SDL_Rect area)
{
    instance_free(table->instance);
    table->instance = instance;
    table->scroll = 0;
    table->selected = -1;
    table->dragging = false;
    table_layout(table, area);
}

static int table_list_height(const Table *table)
{
    int height = UNIT;
    for (int i = 0; i < table->instance->count; i++)
        if (!table->instance->boxes[i].placed)
            height += table->instance->boxes[i].height * table->list_cell + UNIT;
    return height;
}

static void table_scroll(Table *table, int delta)
{
    int limit = SDL_max(table_list_height(table) - table->list.h, 0);
    table->scroll = SDL_clamp(table->scroll + delta, 0, limit);
}

static int table_list_top(const Table *table)
{
    return table->list.y + UNIT - table->scroll;
}

static SDL_Rect table_list_rect(const Table *table, const Box *box, int *y)
{
    SDL_Rect rect = {table->list.x + UNIT, *y, box->width * table->list_cell, box->height * table->list_cell};
    *y += rect.h + UNIT;
    return rect;
}

static SDL_Rect table_board_rect(const Table *table, const Box *box)
{
    return (SDL_Rect){table->board.x + box->x * table->cell, table->board.y + box->y * table->cell,
                      box->width * table->cell, box->height * table->cell};
}

static SDL_Rect table_dragged_rect(const Table *table, SDL_Point mouse)
{
    const Box *box = &table->instance->boxes[table->selected];
    return (SDL_Rect){mouse.x - table->grab.x, mouse.y - table->grab.y,
                      box->width * table->cell, box->height * table->cell};
}

static SDL_Rect clickable_area(SDL_Rect rect)
{
    int width = SDL_max(rect.w, MIN_CLICK_SIZE), height = SDL_max(rect.h, MIN_CLICK_SIZE);
    return (SDL_Rect){rect.x - (width - rect.w) / 2, rect.y - (height - rect.h) / 2, width, height};
}

static int table_box_at(const Table *table, SDL_Point mouse)
{
    int y = table_list_top(table);
    for (int i = 0; i < table->instance->count; i++)
    {
        const Box *box = &table->instance->boxes[i];
        if (box->placed)
        {
            if (ui_contains(table_board_rect(table, box), mouse))
                return i;
            continue;
        }
        SDL_Rect rect = table_list_rect(table, box, &y);
        if (ui_contains(table->list, mouse) && ui_contains(clickable_area(rect), mouse))
            return i;
    }
    return -1;
}

static void table_grab(Table *table, SDL_Point mouse)
{
    table->selected = table_box_at(table, mouse);
    if (table->selected < 0)
        return;

    const Box *box = &table->instance->boxes[table->selected];
    SDL_Rect rect = table_board_rect(table, box);
    if (!box->placed)
    {
        int y = table_list_top(table);
        for (int i = 0; i <= table->selected; i++)
            if (!table->instance->boxes[i].placed)
                rect = table_list_rect(table, &table->instance->boxes[i], &y);
    }

    int scale = box->placed ? table->cell : table->list_cell;
    table->grab.x = SDL_clamp(mouse.x - rect.x, 0, rect.w - 1) * table->cell / scale;
    table->grab.y = SDL_clamp(mouse.y - rect.y, 0, rect.h - 1) * table->cell / scale;
    table->origin = *box;
    table->dragging = true;
}

static int floor_div(int value, int divisor)
{
    return value >= 0 ? value / divisor : -((-value + divisor - 1) / divisor);
}

static void table_cancel_drag(Table *table)
{
    if (table->dragging)
        table->instance->boxes[table->selected] = table->origin;
    table->dragging = false;
}

static bool table_drop(Table *table, SDL_Point mouse)
{
    if (!table->dragging)
        return false;

    Instance *instance = table->instance;
    Box *box = &instance->boxes[table->selected];
    SDL_Rect rect = table_dragged_rect(table, mouse);
    int x = floor_div(rect.x - table->board.x + table->cell / 2, table->cell);
    int y = floor_div(rect.y - table->board.y + table->cell / 2, table->cell);
    x = SDL_max(SDL_min(x, instance->width - box->width), 0);
    y = SDL_max(SDL_min(y, instance->height - box->height), 0);

    if (ui_contains(table->list, mouse) || !SDL_HasIntersection(&rect, &table->board))
    {
        box->placed = false;
    }
    else if (box_fits(instance, box, x, y))
    {
        box->x = x;
        box->y = y;
        box->placed = true;
    }
    else if (table->origin.placed)
    {
        *box = table->origin;
    }
    table->dragging = false;
    table_scroll(table, 0);
    return true;
}

static void swap_ints(int *a, int *b)
{
    int value = *a;
    *a = *b;
    *b = value;
}

static void table_rotate_selected(Table *table)
{
    if (table->selected < 0)
        return;

    Box *box = &table->instance->boxes[table->selected];
    swap_ints(&box->width, &box->height);
    if (box->placed && !table->dragging && !box_fits(table->instance, box, box->x, box->y))
    {
        swap_ints(&box->width, &box->height);
        return;
    }
    box->rotated = !box->rotated;
    if (table->dragging)
        swap_ints(&table->grab.x, &table->grab.y);
    table_scroll(table, 0);
}

static void draw_scrollbar(SDL_Rect list, int content, int scroll)
{
    if (content <= list.h)
        return;
    SDL_Rect track = {list.x + list.w - 14, list.y + 6, 8, list.h - 12};
    int thumb = SDL_max((int)((long)track.h * list.h / content), 18);
    int offset = (int)((long)(track.h - thumb) * scroll / (content - list.h));
    ui_fill(track, COLOR_BACKGROUND);
    ui_fill((SDL_Rect){track.x, track.y + offset, track.w, thumb}, COLOR_BUTTON_ACTIVE);
}

static void table_draw(const Table *table, SDL_Point mouse, bool show_cells)
{
    const Instance *instance = table->instance;
    ui_board(table->board, table->cell);

    int y = table_list_top(table);
    for (int i = 0; i < instance->count; i++)
    {
        const Box *box = &instance->boxes[i];
        bool selected = i == table->selected;
        bool dragged = table->dragging && selected;
        if (box->placed)
        {
            if (!dragged)
                ui_box(box, table_board_rect(table, box), table->cell, show_cells, selected);
            continue;
        }
        SDL_Rect rect = table_list_rect(table, box, &y);
        if (dragged || !SDL_HasIntersection(&rect, &table->list))
            continue;
        ui_clip(&table->list);
        ui_box(box, rect, table->list_cell, show_cells, selected);
        ui_clip(NULL);
    }
    draw_scrollbar(table->list, table_list_height(table), table->scroll);

    if (table->selected >= 0)
    {
        const Box *box = &instance->boxes[table->selected];
        if (table->dragging)
            ui_box(box, table_dragged_rect(table, mouse), table->cell, show_cells, true);
        else if (box->placed)
            ui_box(box, table_board_rect(table, box), table->cell, show_cells, true);
    }
}

static int compare_names(const void *a, const void *b)
{
    return strverscmp(*(char *const *)a, *(char *const *)b);
}

static void files_free(FileList *files)
{
    for (int i = 0; i < files->count; i++)
        free(files->names[i]);
    free(files->names);
    *files = (FileList){0};
}

static void files_read(FileList *files, const char *directory, const char *extension)
{
    files_free(files);
    DIR *handle = opendir(directory);
    if (!handle)
        return;

    struct dirent *entry;
    while ((entry = readdir(handle)))
    {
        const char *dot = strrchr(entry->d_name, '.');
        if (!dot || strcmp(dot, extension) != 0)
            continue;
        char **names = realloc(files->names, (size_t)(files->count + 1) * sizeof(char *));
        if (!names)
            break;
        files->names = names;
        files->names[files->count++] = strdup(entry->d_name);
    }
    closedir(handle);
    if (files->count > 0)
        qsort(files->names, (size_t)files->count, sizeof(char *), compare_names);
}

static SDL_Rect files_row(const FileList *files, SDL_Rect list, int index)
{
    return (SDL_Rect){list.x, list.y + index * ROW_HEIGHT - files->scroll, list.w, ROW_HEIGHT - 10};
}

static void files_scroll(FileList *files, SDL_Rect list, int delta)
{
    int limit = SDL_max(files->count * ROW_HEIGHT - list.h, 0);
    files->scroll = SDL_clamp(files->scroll + delta, 0, limit);
}

static int files_at(const FileList *files, SDL_Rect list, SDL_Point mouse)
{
    if (!ui_contains(list, mouse))
        return -1;
    for (int i = 0; i < files->count; i++)
        if (ui_contains(files_row(files, list, i), mouse))
            return i;
    return -1;
}

static void files_draw(const FileList *files, SDL_Rect list, const char *title)
{
    ui_text_centered(FONT_MAIN, title, (SDL_Rect){list.x, list.y - 60, list.w, 50}, COLOR_TEXT);
    ui_clip(&list);
    for (int i = 0; i < files->count; i++)
    {
        SDL_Rect row = files_row(files, list, i);
        if (!SDL_HasIntersection(&row, &list))
            continue;
        ui_fill(row, COLOR_BUTTON);
        ui_text_centered(FONT_MEDIUM, files->names[i], row, COLOR_TEXT);
    }
    ui_clip(NULL);
    draw_scrollbar((SDL_Rect){list.x, list.y, list.w + 20, list.h}, files->count * ROW_HEIGHT, files->scroll);
}

static void refresh_files(App *app)
{
    int instance_scroll = app->instances.scroll, save_scroll = app->saves.scroll;
    files_read(&app->instances, INSTANCE_DIR, ".dat");
    files_read(&app->saves, SAVE_DIR, ".sol");
    files_scroll(&app->instances, INSTANCE_LIST, instance_scroll);
    files_scroll(&app->saves, SAVE_LIST, save_scroll);
}

static void push_screen(App *app, Screen screen)
{
    if (app->depth + 1 == MAX_SCREENS)
        memmove(&app->screens[1], &app->screens[2], (MAX_SCREENS - 2) * sizeof(Screen));
    else
        app->depth++;
    app->screens[app->depth] = screen;
    app->message[0] = '\0';
}

static void pop_screen(App *app)
{
    if (app->depth > 0)
        app->depth--;
    app->message[0] = '\0';
    if (current_screen(app) == SCREEN_LOAD)
        refresh_files(app);
}

static bool start_game(App *app, Instance *instance, const char *path)
{
    const char *error = NULL;
    if (!instance || instance->count == 0)
        error = "This file cannot be read";
    else if (instance->width > MAX_PLAY_SIDE || instance->height > MAX_PLAY_SIDE)
        error = "This bin is too large to be displayed";

    if (error)
    {
        show_message(app, "%s", error);
        instance_free(instance);
        return false;
    }
    app->play.list = PLAY_LIST;
    table_set(&app->play, instance, PLAY_BOARD_AREA);
    snprintf(app->play_path, sizeof(app->play_path), "%s", path);
    app->won = false;
    app->solved_by_computer = instance_all_placed(instance);
    app->solver_menu = false;
    app->message[0] = '\0';
    return true;
}

static int field_int(const App *app, Field field)
{
    int value = atoi(app->fields[field]);
    return value > 0 ? SDL_min(value, MAX_BOARD_SIDE) : DEFAULT_BOARD_SIDE;
}

static void normalise_fields(App *app)
{
    static const Field sizes[] = {FIELD_WIDTH, FIELD_HEIGHT, FIELD_CUSTOM_WIDTH, FIELD_CUSTOM_HEIGHT};
    for (size_t i = 0; i < SDL_arraysize(sizes); i++)
        snprintf(app->fields[sizes[i]], FIELD_SIZE, "%d", field_int(app, sizes[i]));

    double difficulty = SDL_clamp(atof(app->fields[FIELD_DIFFICULTY]), 1.0, 9.0);
    snprintf(app->fields[FIELD_DIFFICULTY], FIELD_SIZE, "%.2g", difficulty);
}

static bool generate_game(App *app)
{
    normalise_fields(app);
    int width = field_int(app, FIELD_WIDTH);
    int height = field_int(app, FIELD_HEIGHT);
    double difficulty = atof(app->fields[FIELD_DIFFICULTY]);
    unsigned int seed = (unsigned int)time(NULL) ^ SDL_GetTicks();

    Instance *instance = app->random_generator
                             ? generate_by_random_placement(width, height, seed, difficulty)
                             : generate_by_cutting(width, height, seed, difficulty);
    if (!instance)
        return false;

    char path[PATH_SIZE];
    snprintf(path, sizeof(path), INSTANCE_DIR "/bp2d_%d_%d_%d_%u.dat", instance->count, width, height, seed);
    if (!instance_save(instance, path))
        fprintf(stderr, "Cannot write %s\n", path);
    return start_game(app, instance, path);
}

static void open_load_screen(App *app)
{
    refresh_files(app);
    push_screen(app, SCREEN_LOAD);
}

static bool is_blank(const char *text)
{
    return text[strspn(text, " \t")] == '\0';
}

static Instance *custom_instance(const App *app, int *ignored)
{
    Instance *instance = instance_create(app->editor.line_count, field_int(app, FIELD_CUSTOM_WIDTH),
                                         field_int(app, FIELD_CUSTOM_HEIGHT));
    if (!instance)
        return NULL;

    int longest = SDL_max(instance->width, instance->height);
    int shortest = SDL_min(instance->width, instance->height);
    instance->count = 0;
    *ignored = 0;
    for (int i = 0; i < app->editor.line_count; i++)
    {
        const char *line = app->editor.lines[i];
        int width, height;
        if (is_blank(line))
            continue;
        if (sscanf(line, "%d %d", &width, &height) != 2 || width <= 0 || height <= 0 ||
            SDL_max(width, height) > longest || SDL_min(width, height) > shortest)
        {
            (*ignored)++;
            continue;
        }
        Box *box = &instance->boxes[instance->count];
        box->id = instance->count;
        box->rank = instance->count;
        box->width = width;
        box->height = height;
        instance->count++;
    }
    return instance;
}

static unsigned int instance_hash(const Instance *instance)
{
    unsigned int hash = 2166136261u;
    hash = (hash ^ (unsigned int)instance->width) * 16777619u;
    hash = (hash ^ (unsigned int)instance->height) * 16777619u;
    for (int i = 0; i < instance->count; i++)
    {
        hash = (hash ^ (unsigned int)instance->boxes[i].width) * 16777619u;
        hash = (hash ^ (unsigned int)instance->boxes[i].height) * 16777619u;
    }
    return hash;
}

static void save_custom(App *app)
{
    normalise_fields(app);
    int ignored;
    Instance *instance = custom_instance(app, &ignored);
    if (!instance)
        return;

    if (instance->count == 0)
    {
        show_message(app, "Write at least one box that fits in the bin");
    }
    else
    {
        char path[PATH_SIZE];
        snprintf(path, sizeof(path), INSTANCE_DIR "/bp2d_%d_%d_%d_h%08X.dat", instance->count,
                 instance->width, instance->height, instance_hash(instance));
        if (!instance_save(instance, path))
            show_message(app, "The level could not be saved");
        else
        {
            achievements_set(app->achievements, ACHIEVEMENT_CUSTOM, true);
            if (ignored > 0)
                show_message(app, "Level saved, invalid lines ignored: %d", ignored);
            else
                show_message(app, "Level saved");
        }
    }
    table_set(&app->custom, instance, CUSTOM_BOARD_AREA);
}

static void field_text(App *app, const char *input)
{
    char *text = app->fields[app->focus];
    for (; *input; input++)
    {
        bool digit = *input >= '0' && *input <= '9';
        bool separator = *input == '.' || *input == ',';
        if (!digit && !separator)
            continue;
        if (app->replace_field && digit)
            text[0] = '\0';
        app->replace_field = false;

        size_t length = strlen(text);
        if (length >= FIELD_MAX_LENGTH ||
            (separator && (app->focus != FIELD_DIFFICULTY || length == 0 || strchr(text, '.'))))
            continue;
        text[length] = separator ? '.' : *input;
        text[length + 1] = '\0';
    }
}

static void handle_text(App *app, const char *input)
{
    if (app->focus == FIELD_CUSTOM_BOXES)
        editor_insert(&app->editor, input);
    else if (app->focus != FIELD_NONE)
        field_text(app, input);
}

static bool handle_field_key(App *app, SDL_Keycode key)
{
    if (app->focus == FIELD_NONE)
        return false;
    if (key == SDLK_ESCAPE)
        set_focus(app, FIELD_NONE);
    else if (app->focus == FIELD_CUSTOM_BOXES)
        editor_key(&app->editor, key);
    else if (key == SDLK_RETURN || key == SDLK_KP_ENTER)
        set_focus(app, FIELD_NONE);
    else if (key == SDLK_BACKSPACE && app->fields[app->focus][0])
    {
        app->fields[app->focus][strlen(app->fields[app->focus]) - 1] = '\0';
        app->replace_field = false;
    }
    return true;
}

static void draw_field(const App *app, Field field, SDL_Rect rect, const char *label)
{
    char text[64];
    snprintf(text, sizeof(text), "%s: %s", label, app->fields[field]);
    ui_button(rect, text, app->focus == field ? COLOR_BUTTON_ACTIVE : COLOR_BUTTON);
}

static void draw_title(int left)
{
    int width = WINDOW_SIZE - left;
    ui_text_centered(FONT_TITLE, "PALLETIZATION", (SDL_Rect){left, 40, width, 120}, COLOR_TEXT);
    ui_text_centered(FONT_MAIN, "Version 1.1.2", (SDL_Rect){left, 160, width, 50}, COLOR_TEXT);
}

static void click_menu(App *app)
{
    static const struct
    {
        const SDL_Rect *rect;
        Field field;
    } fields[] = {{&GENERATOR_WIDTH, FIELD_WIDTH},
                  {&GENERATOR_HEIGHT, FIELD_HEIGHT},
                  {&GENERATOR_DIFFICULTY, FIELD_DIFFICULTY}};

    set_focus(app, FIELD_NONE);
    if (app->generator_menu)
    {
        for (size_t i = 0; i < SDL_arraysize(fields); i++)
        {
            if (ui_contains(*fields[i].rect, app->mouse))
            {
                set_focus(app, fields[i].field);
                return;
            }
        }
        if (ui_contains(GENERATOR_CUTTING, app->mouse))
            app->random_generator = false;
        else if (ui_contains(GENERATOR_RANDOM, app->mouse))
            app->random_generator = true;
    }
    else if (ui_contains(MASCOT, app->mouse))
    {
        achievements_set(app->achievements, ACHIEVEMENT_HELLO, true);
    }

    if (ui_contains(MENU_PLAY, app->mouse))
    {
        if (!app->generator_menu)
            app->generator_menu = true;
        else if (generate_game(app))
        {
            app->generator_menu = false;
            push_screen(app, SCREEN_PLAY);
        }
    }
    else if (ui_contains(MENU_CUSTOM, app->mouse))
        push_screen(app, SCREEN_CUSTOM);
    else if (ui_contains(MENU_LOAD, app->mouse))
        open_load_screen(app);
    else if (ui_contains(MENU_CREDITS, app->mouse))
    {
        app->credits_scroll = 0;
        push_screen(app, SCREEN_CREDITS);
    }
    else if (ui_contains(MENU_ACHIEVEMENTS, app->mouse))
        push_screen(app, SCREEN_ACHIEVEMENTS);

    if (current_screen(app) != SCREEN_MENU)
        app->generator_menu = false;
}

static void draw_menu(const App *app)
{
    SDL_Renderer *renderer = ui_renderer();
    draw_title(0);
    ui_text_pulsing(FONT_MAIN, "Welcome !!", 200, 130, COLOR_GOLD, 30.0);
    SDL_RenderCopy(renderer, app->trophies[ACHIEVEMENT_WIN], NULL, &MENU_ACHIEVEMENTS);

    ui_button(MENU_PLAY, "PLAY", COLOR_PRIMARY);
    ui_button(MENU_CUSTOM, "CUSTOM", COLOR_BUTTON);
    ui_button(MENU_LOAD, "LOAD", COLOR_BUTTON);
    ui_button(MENU_CREDITS, "CREDITS", COLOR_BUTTON);

    if (!app->generator_menu)
    {
        SDL_RenderCopy(renderer, app->mascot, NULL, &MASCOT_IMAGE);
        return;
    }
    ui_fill(GENERATOR_PANEL, COLOR_BOARD);
    draw_field(app, FIELD_WIDTH, GENERATOR_WIDTH, "Width");
    draw_field(app, FIELD_HEIGHT, GENERATOR_HEIGHT, "Height");
    draw_field(app, FIELD_DIFFICULTY, GENERATOR_DIFFICULTY, "Difficulty");
    ui_button(GENERATOR_CUTTING, "Cutting generator", app->random_generator ? COLOR_BUTTON : COLOR_BUTTON_ACTIVE);
    ui_button(GENERATOR_RANDOM, "Random generator", app->random_generator ? COLOR_BUTTON_ACTIVE : COLOR_BUTTON);
}

static bool press_play(App *app)
{
    if (app->won && ui_contains(PLAY_AGAIN, app->mouse))
    {
        generate_game(app);
        return true;
    }

    if (app->solver_menu)
    {
        app->solver_menu = false;
        for (size_t i = 0; i < SDL_arraysize(SOLVER_BUTTONS); i++)
        {
            if (ui_contains(SOLVER_BUTTONS[i].rect, app->mouse))
            {
                Instance *instance = app->play.instance;
                solve(instance, SOLVER_BUTTONS[i].solver);
                app->solved_by_computer = true;
                app->play.selected = -1;
                table_scroll(&app->play, 0);
                show_message(app, "%s: %d/%d boxes, %.1f %% filled", SOLVER_BUTTONS[i].label,
                             instance_placed_count(instance), instance->count, instance_coverage(instance));
                return true;
            }
        }
        if (ui_contains(PLAY_SOLVERS, app->mouse))
            return true;
    }

    if (ui_contains(BACK, app->mouse))
        pop_screen(app);
    else if (ui_contains(PLAY_SOLVERS, app->mouse) && !app->won)
        app->solver_menu = true;
    else if (ui_contains(PLAY_LOAD, app->mouse))
        open_load_screen(app);
    else if (ui_contains(PLAY_SAVE, app->mouse))
    {
        bool saved = solution_save(app->play.instance, app->play_path, SAVE_DIR);
        show_message(app, saved ? "Game saved" : "The game could not be saved");
    }
    else
        return app->won;
    return true;
}

static void draw_play(const App *app)
{
    ui_fill(PLAY_LIST, COLOR_PANEL);
    ui_button(PLAY_LOAD, "LOAD", COLOR_DANGER);
    ui_button(PLAY_SAVE, "SAVE", COLOR_DANGER);
    ui_button(PLAY_SOLVERS, "SOLVERS", COLOR_DANGER);
    ui_button(BACK, "BACK", COLOR_BUTTON);
    if (app->solver_menu)
        for (size_t i = 0; i < SDL_arraysize(SOLVER_BUTTONS); i++)
            ui_button(SOLVER_BUTTONS[i].rect, SOLVER_BUTTONS[i].label, COLOR_BUTTON);

    table_draw(&app->play, app->mouse, app->show_cells);
    if (!app->solver_menu)
        draw_message(app, PLAY_MESSAGE);
    if (app->won)
    {
        ui_button(WON_BANNER, "YOU WON", COLOR_BUTTON_ACTIVE);
        ui_button(PLAY_AGAIN, "PLAY AGAIN", COLOR_PRIMARY);
    }
}

static void click_load(App *app)
{
    char path[PATH_SIZE], instance_path[PATH_SIZE];
    int index;

    if (ui_contains(BACK, app->mouse))
    {
        pop_screen(app);
    }
    else if ((index = files_at(&app->instances, INSTANCE_LIST, app->mouse)) >= 0)
    {
        snprintf(path, sizeof(path), INSTANCE_DIR "/%s", app->instances.names[index]);
        if (start_game(app, instance_load(path), path))
            push_screen(app, SCREEN_PLAY);
    }
    else if ((index = files_at(&app->saves, SAVE_LIST, app->mouse)) >= 0)
    {
        snprintf(path, sizeof(path), SAVE_DIR "/%s", app->saves.names[index]);
        Instance *instance = solution_load(path, INSTANCE_DIR, instance_path, sizeof(instance_path));
        if (start_game(app, instance, instance ? instance_path : path))
            push_screen(app, SCREEN_PLAY);
    }
}

static void draw_load(const App *app)
{
    files_draw(&app->instances, INSTANCE_LIST, "INSTANCES");
    files_draw(&app->saves, SAVE_LIST, "SAVED GAMES");
    ui_button(BACK, "BACK", COLOR_BUTTON);
    draw_message(app, LOAD_MESSAGE);
}

static void press_custom(App *app)
{
    set_focus(app, FIELD_NONE);
    if (ui_contains(CUSTOM_WIDTH, app->mouse))
        set_focus(app, FIELD_CUSTOM_WIDTH);
    else if (ui_contains(CUSTOM_HEIGHT, app->mouse))
        set_focus(app, FIELD_CUSTOM_HEIGHT);
    else if (ui_contains(CUSTOM_EDITOR, app->mouse))
        set_focus(app, FIELD_CUSTOM_BOXES);
    else if (ui_contains(CUSTOM_SAVE, app->mouse))
        save_custom(app);
    else if (ui_contains(CUSTOM_BACK, app->mouse))
        pop_screen(app);
    else
        table_grab(&app->custom, app->mouse);
}

static void draw_editor(const App *app)
{
    const TextEditor *editor = &app->editor;
    bool focused = app->focus == FIELD_CUSTOM_BOXES;
    SDL_Rect header = {CUSTOM_EDITOR.x, CUSTOM_EDITOR.y - 40, CUSTOM_EDITOR.w, 40};
    ui_fill(header, focused ? COLOR_BUTTON_ACTIVE : COLOR_BUTTON);
    ui_text_centered(FONT_SMALL, "One box per line: width height", header, COLOR_TEXT);
    ui_fill(CUSTOM_EDITOR, COLOR_BACKGROUND);
    ui_outline(CUSTOM_EDITOR, COLOR_HIGHLIGHT, 1);

    int line_height = ui_line_height(FONT_MAIN);
    int visible = (CUSTOM_EDITOR.h - UNIT) / line_height;
    int first = SDL_max(editor->line - visible + 1, 0);

    ui_clip(&CUSTOM_EDITOR);
    for (int i = first; i < editor->line_count && i < first + visible; i++)
    {
        int y = CUSTOM_EDITOR.y + 10 + (i - first) * line_height;
        ui_text(FONT_MAIN, editor->lines[i], CUSTOM_EDITOR.x + 10, y, COLOR_TEXT);
        if (focused && i == editor->line)
        {
            char before[TEXT_MAX_COLUMNS];
            snprintf(before, sizeof(before), "%.*s", editor->column, editor->lines[i]);
            ui_caret(CUSTOM_EDITOR.x + 10 + ui_text_width(FONT_MAIN, before), y, line_height);
        }
    }
    ui_clip(NULL);
}

static void draw_custom(const App *app)
{
    draw_title(PANEL_WIDTH);
    ui_fill((SDL_Rect){0, 0, PANEL_WIDTH, WINDOW_SIZE}, COLOR_PANEL);
    draw_field(app, FIELD_CUSTOM_WIDTH, CUSTOM_WIDTH, "Width");
    draw_field(app, FIELD_CUSTOM_HEIGHT, CUSTOM_HEIGHT, "Height");
    draw_editor(app);
    ui_fill(CUSTOM_LIST, COLOR_BUTTON);
    ui_outline(CUSTOM_LIST, COLOR_HIGHLIGHT, 1);
    ui_button(CUSTOM_SAVE, "SAVE", COLOR_DANGER);
    ui_button(CUSTOM_BACK, "BACK", COLOR_DANGER);
    draw_message(app, CUSTOM_MESSAGE);
    table_draw(&app->custom, app->mouse, app->show_cells);
}

static void scroll_credits(App *app, int delta)
{
    int lines = 1;
    for (const char *c = CREDITS; *c; c++)
        lines += *c == '\n';
    int limit = SDL_max(lines * ui_line_height(FONT_MEDIUM) - CREDITS_AREA.h, 0);
    app->credits_scroll = SDL_clamp(app->credits_scroll + delta, 0, limit);
}

static void draw_credits(const App *app)
{
    SDL_RenderCopy(ui_renderer(), app->mascot, NULL, &MASCOT_IMAGE);
    int y = CREDITS_AREA.y - app->credits_scroll;
    ui_clip(&CREDITS_AREA);
    const char *line = CREDITS;
    while (*line)
    {
        char text[256];
        size_t length = strcspn(line, "\n");
        snprintf(text, sizeof(text), "%.*s", (int)length, line);
        ui_text(FONT_MEDIUM, text, CREDITS_AREA.x, y, COLOR_TEXT);
        y += ui_line_height(FONT_MEDIUM);
        line += length + (line[length] == '\n');
    }
    ui_clip(NULL);
    ui_button(BACK, "BACK", COLOR_BUTTON);
}

static SDL_Rect achievement_column(int index)
{
    return (SDL_Rect){40 + 290 * index, 80, 250, 800};
}

static SDL_Rect achievement_reset(int index)
{
    SDL_Rect column = achievement_column(index);
    return (SDL_Rect){column.x, column.y + column.h + 30, column.w, 50};
}

static void click_achievements(App *app)
{
    if (ui_contains(BACK, app->mouse))
        pop_screen(app);
    for (int i = 0; i < ACHIEVEMENT_COUNT; i++)
        if (ui_contains(achievement_reset(i), app->mouse))
            achievements_set(app->achievements, (Achievement)i, false);
}

static void draw_achievements(const App *app)
{
    static const char *const titles[] = {"Winner", "Home made", "Hello!"};
    static const char *const details[] = {
        "Finish a level from the play menu!",
        "Create your own custom level!",
        "The mascot greets you in the main menu. Click on it to say hello back!"};
    static const SDL_Rect images[] = {{50, 490, 150, 112}, {5, 500, 240, 120}, {86, 500, 78, 78}};
    SDL_Renderer *renderer = ui_renderer();

    ui_button(BACK, "BACK", COLOR_BUTTON);
    ui_fill(TROPHY_SHELF, COLOR_BUTTON);
    ui_outline(TROPHY_SHELF, COLOR_GOLD, 1);

    for (int i = 0; i < ACHIEVEMENT_COUNT; i++)
    {
        bool unlocked = app->achievements[i];
        SDL_Color accent = unlocked ? COLOR_GOLD : COLOR_TEXT;
        SDL_Rect column = achievement_column(i);
        SDL_Rect image = images[i];
        image.x += column.x;
        image.y += column.y;

        char name[32];
        snprintf(name, sizeof(name), "Achievement %d", i + 1);
        ui_fill(column, COLOR_BUTTON);
        ui_text_centered(FONT_MEDIUM, name, (SDL_Rect){column.x, column.y, column.w, 80}, accent);
        ui_fill((SDL_Rect){column.x, column.y + 80, column.w, 1}, accent);
        ui_text_centered(FONT_MEDIUM, titles[i], (SDL_Rect){column.x, column.y + 130, column.w, 50}, COLOR_TEXT);
        ui_text_wrapped(FONT_SMALL, details[i], (SDL_Rect){column.x + 25, column.y + 280, column.w - 50, 0}, COLOR_TEXT);
        SDL_RenderCopy(renderer, app->achievement_images[i], NULL, &image);
        ui_button(achievement_reset(i), "RESET", COLOR_BUTTON);

        SDL_Rect shelf = {TROPHY_SHELF.x, TROPHY_SHELF.y + i * TROPHY_SHELF.h / 3, TROPHY_SHELF.w, TROPHY_SHELF.h / 3};
        ui_outline(shelf, COLOR_GOLD, 1);
        if (unlocked)
        {
            ui_outline(column, COLOR_GOLD, 1);
            SDL_Rect trophy = {shelf.x + 14, shelf.y + 27, 222, 211};
            SDL_RenderCopy(renderer, app->trophies[i], NULL, &trophy);
        }
    }
}

static void handle_press(App *app)
{
    Screen screen = current_screen(app);
    if (screen == SCREEN_PLAY && !press_play(app))
        table_grab(&app->play, app->mouse);
    else if (screen == SCREEN_CUSTOM)
        press_custom(app);
    else if (screen == SCREEN_MENU)
        click_menu(app);
    else if (screen == SCREEN_LOAD)
        click_load(app);
    else if (screen == SCREEN_CREDITS && ui_contains(BACK, app->mouse))
        pop_screen(app);
    else if (screen == SCREEN_ACHIEVEMENTS)
        click_achievements(app);
}

static void handle_release(App *app)
{
    if (current_screen(app) == SCREEN_CUSTOM)
        table_drop(&app->custom, app->mouse);
    else if (current_screen(app) == SCREEN_PLAY && table_drop(&app->play, app->mouse))
    {
        if (instance_placed_count(app->play.instance) == 0)
            app->solved_by_computer = false;
        if (instance_all_placed(app->play.instance) && !app->solved_by_computer)
        {
            app->won = true;
            achievements_set(app->achievements, ACHIEVEMENT_WIN, true);
        }
    }
}

static void handle_wheel(App *app, int direction)
{
    int delta = -direction * SCROLL_STEP;
    switch (current_screen(app))
    {
    case SCREEN_PLAY:
        table_scroll(&app->play, delta);
        break;
    case SCREEN_CUSTOM:
        if (ui_contains(CUSTOM_LIST, app->mouse))
            table_scroll(&app->custom, delta);
        break;
    case SCREEN_LOAD:
        if (ui_contains(INSTANCE_LIST, app->mouse))
            files_scroll(&app->instances, INSTANCE_LIST, FILE_SCROLL_FACTOR * delta);
        else if (ui_contains(SAVE_LIST, app->mouse))
            files_scroll(&app->saves, SAVE_LIST, FILE_SCROLL_FACTOR * delta);
        break;
    case SCREEN_CREDITS:
        scroll_credits(app, delta);
        break;
    default:
        break;
    }
}

static void handle_key(App *app, SDL_Keycode key, bool repeat)
{
    if (handle_field_key(app, key) || repeat)
        return;

    Screen screen = current_screen(app);
    Table *table = screen == SCREEN_CUSTOM ? &app->custom : &app->play;
    if (key == SDLK_ESCAPE)
    {
        if (table->instance)
            table_cancel_drag(table);
        if (screen == SCREEN_MENU)
            app->generator_menu = false;
        pop_screen(app);
    }
    else if ((screen == SCREEN_PLAY && !app->won) || screen == SCREEN_CUSTOM)
    {
        if (key == SDLK_h)
            app->show_cells = !app->show_cells;
        else if (key == SDLK_r)
            table_rotate_selected(table);
    }
}

static void handle_event(App *app, const SDL_Event *event)
{
    switch (event->type)
    {
    case SDL_QUIT:
        app->running = false;
        break;
    case SDL_MOUSEMOTION:
        app->mouse = (SDL_Point){event->motion.x, event->motion.y};
        break;
    case SDL_MOUSEBUTTONDOWN:
    case SDL_MOUSEBUTTONUP:
        if (event->button.button != SDL_BUTTON_LEFT)
            break;
        app->mouse = (SDL_Point){event->button.x, event->button.y};
        if (event->type == SDL_MOUSEBUTTONDOWN)
            handle_press(app);
        else
            handle_release(app);
        break;
    case SDL_MOUSEWHEEL:
        handle_wheel(app, event->wheel.y);
        break;
    case SDL_TEXTINPUT:
        handle_text(app, event->text.text);
        break;
    case SDL_KEYDOWN:
        handle_key(app, event->key.keysym.sym, event->key.repeat != 0);
        break;
    default:
        break;
    }
}

static void draw(const App *app)
{
    static void (*const screens[])(const App *) = {
        [SCREEN_MENU] = draw_menu,
        [SCREEN_PLAY] = draw_play,
        [SCREEN_LOAD] = draw_load,
        [SCREEN_CUSTOM] = draw_custom,
        [SCREEN_CREDITS] = draw_credits,
        [SCREEN_ACHIEVEMENTS] = draw_achievements,
    };
    ui_clear();
    screens[current_screen(app)](app);
    ui_present();
}

static bool app_init(App *app)
{
    static const char *const trophies[] = {"gold", "silver", "bronze"};
    static const char *const images[] = {"win", "custom", "hello"};
    char path[PATH_SIZE];

    *app = (App){.running = true, .show_cells = true, .focus = FIELD_NONE};
    if (!ui_init())
        return false;
    mkdir(INSTANCE_DIR, 0755);
    mkdir(SAVE_DIR, 0755);
    SDL_StopTextInput();

    for (int i = 0; i < FIELD_CUSTOM_BOXES; i++)
        strcpy(app->fields[i], i == FIELD_DIFFICULTY ? "2" : "20");
    editor_init(&app->editor);
    achievements_load(app->achievements);

    app->mascot = ui_load_image("assets/images/mascot.png");
    for (int i = 0; i < ACHIEVEMENT_COUNT; i++)
    {
        snprintf(path, sizeof(path), "assets/images/trophy_%s.png", trophies[i]);
        app->trophies[i] = ui_load_image(path);
        snprintf(path, sizeof(path), "assets/images/achievement_%s.png", images[i]);
        app->achievement_images[i] = ui_load_image(path);
    }

    app->custom.list = CUSTOM_LIST;
    Instance *empty = instance_create(0, 20, 20);
    if (!empty)
        return false;
    table_set(&app->custom, empty, CUSTOM_BOARD_AREA);
    return true;
}

static void app_quit(App *app)
{
    instance_free(app->play.instance);
    instance_free(app->custom.instance);
    files_free(&app->instances);
    files_free(&app->saves);
    ui_quit();
}

static void enter_project_root(void)
{
    static const char *const candidates[] = {"", "../"};
    if (access(PROJECT_MARKER, R_OK) == 0)
        return;

    char *base = SDL_GetBasePath();
    for (size_t i = 0; base && i < SDL_arraysize(candidates); i++)
    {
        char root[PATH_SIZE], marker[2 * PATH_SIZE];
        snprintf(root, sizeof(root), "%s%s", base, candidates[i]);
        snprintf(marker, sizeof(marker), "%s%s", root, PROJECT_MARKER);
        if (access(marker, R_OK) == 0 && chdir(root) == 0)
            break;
    }
    SDL_free(base);
}

int main(void)
{
    static App app;
    enter_project_root();
    if (!app_init(&app))
    {
        app_quit(&app);
        return EXIT_FAILURE;
    }

    while (app.running)
    {
        Uint32 start = SDL_GetTicks();
        SDL_Event event;
        while (SDL_PollEvent(&event))
            handle_event(&app, &event);
        draw(&app);

        Uint32 elapsed = SDL_GetTicks() - start;
        if (elapsed < FRAME_MS)
            SDL_Delay(FRAME_MS - elapsed);
    }
    app_quit(&app);
    return EXIT_SUCCESS;
}
