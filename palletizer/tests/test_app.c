#define main game_main
#include "../src/main.c"
#undef main

static App app;
static int failures = 0;
static int checks = 0;

#define CHECK(condition)                                                    \
    do                                                                      \
    {                                                                       \
        checks++;                                                           \
        if (!(condition))                                                   \
        {                                                                   \
            fprintf(stderr, "%s:%d: %s\n", __func__, __LINE__, #condition); \
            failures++;                                                     \
        }                                                                   \
    } while (0)

static SDL_Point center(SDL_Rect rect)
{
    return (SDL_Point){rect.x + rect.w / 2, rect.y + rect.h / 2};
}

static void mouse_event(Uint32 type, SDL_Point point)
{
    SDL_Event event = {.type = type};
    if (type == SDL_MOUSEMOTION)
    {
        event.motion.x = point.x;
        event.motion.y = point.y;
    }
    else
    {
        event.button.button = SDL_BUTTON_LEFT;
        event.button.x = point.x;
        event.button.y = point.y;
    }
    handle_event(&app, &event);
    draw(&app);
}

static void press(SDL_Point point)
{
    mouse_event(SDL_MOUSEMOTION, point);
    mouse_event(SDL_MOUSEBUTTONDOWN, point);
}

static void release(SDL_Point point)
{
    mouse_event(SDL_MOUSEMOTION, point);
    mouse_event(SDL_MOUSEBUTTONUP, point);
}

static void click(SDL_Rect rect)
{
    press(center(rect));
    release(center(rect));
}

static void press_key(SDL_Keycode key, bool repeat)
{
    SDL_Event event = {.type = SDL_KEYDOWN};
    event.key.keysym.sym = key;
    event.key.repeat = repeat;
    handle_event(&app, &event);
    draw(&app);
}

static void key(SDL_Keycode code)
{
    press_key(code, false);
}

static void type(const char *text)
{
    for (; *text; text++)
    {
        SDL_Event event = {.type = SDL_TEXTINPUT};
        event.text.text[0] = *text;
        handle_event(&app, &event);
    }
    draw(&app);
}

static void wheel(SDL_Point point, int direction)
{
    mouse_event(SDL_MOUSEMOTION, point);
    SDL_Event event = {.type = SDL_MOUSEWHEEL};
    event.wheel.y = direction;
    handle_event(&app, &event);
    draw(&app);
}

static void go_to_menu(void)
{
    set_focus(&app, FIELD_NONE);
    while (current_screen(&app) != SCREEN_MENU)
        key(SDLK_ESCAPE);
    app.generator_menu = false;
}

static void play(Instance *instance)
{
    go_to_menu();
    CHECK(start_game(&app, instance, INSTANCE_DIR "/case.dat"));
    push_screen(&app, SCREEN_PLAY);
    draw(&app);
}

static Instance *make_instance(int width, int height, int count, const int sizes[][2])
{
    Instance *instance = instance_create(count, width, height);
    for (int i = 0; i < count; i++)
    {
        instance->boxes[i].id = i;
        instance->boxes[i].rank = i;
        instance->boxes[i].width = sizes[i][0];
        instance->boxes[i].height = sizes[i][1];
    }
    return instance;
}

static SDL_Point find_box_on_screen(const Table *table, int index)
{
    for (int y = table->list.y; y < WINDOW_SIZE; y += 2)
        for (int x = 0; x < WINDOW_SIZE; x += 2)
            if (table_box_at(table, (SDL_Point){x, y}) == index)
                return (SDL_Point){x, y};
    return (SDL_Point){-1, -1};
}

static SDL_Point cell_point(const Table *table, int x, int y)
{
    return (SDL_Point){table->board.x + x * table->cell + table->cell / 2,
                       table->board.y + y * table->cell + table->cell / 2};
}

static void drag_box(Table *table, int index, int x, int y)
{
    press(find_box_on_screen(table, index));
    SDL_Point target = {table->board.x + x * table->cell + table->grab.x + 2,
                        table->board.y + y * table->cell + table->grab.y + 2};
    release(target);
}

static void test_generator_menu(void)
{
    static const SDL_Rect *const buttons[] = {&GENERATOR_CUTTING, &GENERATOR_RANDOM};

    for (int i = 0; i < 2; i++)
    {
        go_to_menu();
        click(MENU_PLAY);
        CHECK(app.generator_menu && current_screen(&app) == SCREEN_MENU);
        click(GENERATOR_WIDTH);
        type("30");
        CHECK(strcmp(app.fields[FIELD_WIDTH], "30") == 0);
        click(GENERATOR_HEIGHT);
        key(SDLK_BACKSPACE);
        key(SDLK_BACKSPACE);
        type("1x5");
        CHECK(strcmp(app.fields[FIELD_HEIGHT], "15") == 0);
        click(GENERATOR_DIFFICULTY);
        type("2.5");
        CHECK(strcmp(app.fields[FIELD_DIFFICULTY], "2.5") == 0);
        click(*buttons[i]);
        CHECK(app.random_generator == (i == 1));
        click(MENU_PLAY);
        CHECK(current_screen(&app) == SCREEN_PLAY);
        CHECK(app.play.instance->width == 30 && app.play.instance->height == 15);
        CHECK(access(app.play_path, R_OK) == 0);

        Instance *saved = instance_load(app.play_path);
        CHECK(saved && saved->count == app.play.instance->count);
        instance_free(saved);
    }

    go_to_menu();
    click(MENU_PLAY);
    click(GENERATOR_WIDTH);
    key(SDLK_BACKSPACE);
    key(SDLK_BACKSPACE);
    key(SDLK_BACKSPACE);
    key(SDLK_RETURN);
    CHECK(app.focus == FIELD_NONE);
    click(MENU_PLAY);
    CHECK(app.play.instance->width == 20);

    go_to_menu();
    click(MENU_PLAY);
    key(SDLK_ESCAPE);
    CHECK(!app.generator_menu);
}

static void test_drag_and_win(void)
{
    static const int sizes[][2] = {{10, 4}, {10, 6}};
    achievements_set(app.achievements, ACHIEVEMENT_WIN, false);
    play(make_instance(10, 10, 2, sizes));
    Table *table = &app.play;

    drag_box(table, 0, 0, 0);
    CHECK(table->instance->boxes[0].placed && table->instance->boxes[0].y == 0);
    drag_box(table, 1, 0, 2);
    CHECK(!table->instance->boxes[1].placed);
    drag_box(table, 0, 0, 6);
    CHECK(table->instance->boxes[0].placed && table->instance->boxes[0].y == 6);

    press(find_box_on_screen(table, 0));
    release((SDL_Point){PLAY_LIST.w / 2, 600});
    CHECK(!table->instance->boxes[0].placed);

    drag_box(table, 0, 0, 0);
    CHECK(!app.won);
    drag_box(table, 1, 0, 4);
    CHECK(app.won && app.achievements[ACHIEVEMENT_WIN]);

    click(PLAY_AGAIN);
    CHECK(!app.won && current_screen(&app) == SCREEN_PLAY && instance_placed_count(app.play.instance) == 0);
}

static void test_rotation(void)
{
    static const int sizes[][2] = {{2, 6}, {4, 4}, {1, 1}};
    play(make_instance(8, 8, 3, sizes));
    Table *table = &app.play;
    Box *box = &table->instance->boxes[0];

    drag_box(table, 1, 4, 0);
    drag_box(table, 0, 0, 0);
    CHECK(box->placed);
    key(SDLK_r);
    CHECK(box->width == 2 && box->placed);

    press(find_box_on_screen(table, 0));
    key(SDLK_r);
    CHECK(box->width == 6);
    release(cell_point(table, 5, 2));
    CHECK(box->placed && box->width == 2 && !box->rotated && instance_is_valid(table->instance));

    press(find_box_on_screen(table, 0));
    key(SDLK_r);
    release((SDL_Point){table->board.x + table->grab.x + 2, table->board.y + 5 * table->cell + table->grab.y + 2});
    CHECK(box->placed && box->width == 6 && box->rotated && box->x == 0 && box->y == 5);
    press(find_box_on_screen(table, 0));
    int width = box->width;
    key(SDLK_r);
    press_key(SDLK_r, true);
    press_key(SDLK_r, true);
    CHECK(box->width != width);
    release((SDL_Point){PLAY_LIST.w / 2, 700});
    CHECK(!box->placed);
}

static void test_solvers_and_win(void)
{
    achievements_set(app.achievements, ACHIEVEMENT_WIN, false);
    for (size_t i = 0; i < SDL_arraysize(SOLVER_BUTTONS); i++)
    {
        play(generate_by_cutting(20, 20, 5, 2));
        click(PLAY_SOLVERS);
        CHECK(app.solver_menu);
        click(SOLVER_BUTTONS[i].rect);
        CHECK(!app.solver_menu);
        CHECK(instance_placed_count(app.play.instance) > 0 && instance_is_valid(app.play.instance));
    }

    play(generate_by_cutting(20, 20, 5, 2));
    click(PLAY_SOLVERS);
    click(SOLVER_BUTTONS[0].rect);
    CHECK(instance_all_placed(app.play.instance));
    SDL_Point point = find_box_on_screen(&app.play, 0);
    press(point);
    release(point);
    CHECK(!app.won && !app.achievements[ACHIEVEMENT_WIN]);
    CHECK(strstr(app.message, ": ") && strstr(app.message, "100.0 % filled"));

    static const int sizes[][2] = {{10, 4}, {10, 6}};
    play(make_instance(10, 10, 2, sizes));
    click(PLAY_SOLVERS);
    click(SOLVER_BUTTONS[0].rect);
    for (int i = 0; i < 2; i++)
    {
        press(find_box_on_screen(&app.play, i));
        release((SDL_Point){PLAY_LIST.w / 2, 700});
    }
    CHECK(instance_placed_count(app.play.instance) == 0 && !app.won);
    for (int i = 0; i < 2; i++)
        drag_box(&app.play, i, 0, app.play.instance->boxes[i].height == 4 ? 0 : 4);
    CHECK(app.won && app.achievements[ACHIEVEMENT_WIN]);
    click(PLAY_SOLVERS);
    click(PLAY_SOLVERS);
    CHECK(!app.solver_menu);
}

static int row_of(const FileList *files, const char *name)
{
    for (int i = 0; i < files->count; i++)
        if (strcmp(files->names[i], name) == 0)
            return i;
    return -1;
}

static void open_file(FileList *files, SDL_Rect list, const char *name)
{
    int row = row_of(files, name);
    CHECK(row >= 0);
    files->scroll = 0;
    files_scroll(files, list, row * ROW_HEIGHT);
    click(files_row(files, list, row));
}

static void test_save_and_load(void)
{
    static const int sizes[][2] = {{2, 5}, {3, 3}, {4, 1}};
    Instance *instance = make_instance(9, 9, 3, sizes);
    CHECK(instance_save(instance, INSTANCE_DIR "/case.dat"));
    instance_free(instance);

    go_to_menu();
    click(MENU_LOAD);
    CHECK(current_screen(&app) == SCREEN_LOAD);
    open_file(&app.instances, INSTANCE_LIST, "case.dat");
    CHECK(current_screen(&app) == SCREEN_PLAY && app.play.instance->count == 3);

    Table *table = &app.play;
    press(find_box_on_screen(table, 0));
    key(SDLK_r);
    release((SDL_Point){table->board.x + table->grab.x + 2, table->board.y + table->grab.y + 2});
    drag_box(table, 1, 6, 6);
    CHECK(table->instance->boxes[0].placed && table->instance->boxes[0].width == 5);
    click(PLAY_SAVE);
    CHECK(access(SAVE_DIR "/case_save.sol", R_OK) == 0 && strcmp(app.message, "Game saved") == 0);

    click(BACK);
    CHECK(current_screen(&app) == SCREEN_LOAD && !app.message[0]);
    CHECK(row_of(&app.saves, "case_save.sol") >= 0);
    go_to_menu();
    click(MENU_LOAD);
    open_file(&app.saves, SAVE_LIST, "case_save.sol");
    CHECK(current_screen(&app) == SCREEN_PLAY);
    CHECK(app.play.instance->boxes[0].placed && app.play.instance->boxes[0].width == 5);
    CHECK(app.play.instance->boxes[1].x == 6 && app.play.instance->boxes[1].y == 6);
    CHECK(!app.play.instance->boxes[2].placed);

    FILE *file = fopen(INSTANCE_DIR "/broken.dat", "w");
    fputs("not an instance\n", file);
    fclose(file);
    click(PLAY_LOAD);
    open_file(&app.instances, INSTANCE_LIST, "broken.dat");
    CHECK(current_screen(&app) == SCREEN_LOAD && app.message[0]);
    click(BACK);
    CHECK(current_screen(&app) == SCREEN_PLAY && app.play.instance->count == 3);
}

static void test_load_scroll(void)
{
    char path[PATH_SIZE];
    for (int i = 0; i < 180; i++)
    {
        static const int sizes[][2] = {{1, 1}};
        Instance *instance = make_instance(3, 3, 1, sizes);
        snprintf(path, sizeof(path), INSTANCE_DIR "/bp2d_%d_3_3.dat", i);
        instance_save(instance, path);
        instance_free(instance);
    }
    go_to_menu();
    click(MENU_LOAD);
    CHECK(row_of(&app.instances, "bp2d_9_3_3.dat") < row_of(&app.instances, "bp2d_10_3_3.dat"));
    for (int i = 0; i < 70; i++)
        wheel(center(INSTANCE_LIST), -1);
    SDL_Rect last = files_row(&app.instances, INSTANCE_LIST, app.instances.count - 1);
    CHECK(last.y + last.h <= INSTANCE_LIST.y + INSTANCE_LIST.h);
    for (int i = 0; i < 70; i++)
        wheel(center(INSTANCE_LIST), 1);
    CHECK(app.instances.scroll == 0);
}

static void test_custom(void)
{
    achievements_set(app.achievements, ACHIEVEMENT_CUSTOM, false);
    go_to_menu();
    click(MENU_CUSTOM);
    CHECK(current_screen(&app) == SCREEN_CUSTOM);
    click(CUSTOM_WIDTH);
    type("12");
    click(CUSTOM_HEIGHT);
    type("8");
    click(CUSTOM_EDITOR);
    type("3 4");
    key(SDLK_RETURN);
    type("rh");
    key(SDLK_BACKSPACE);
    key(SDLK_BACKSPACE);
    type("5 2");
    key(SDLK_RETURN);
    type("50 50");
    key(SDLK_UP);
    key(SDLK_HOME);
    key(SDLK_BACKSPACE);
    CHECK(strcmp(app.editor.lines[0], "3 45 2") == 0 && app.editor.line_count == 2);
    key(SDLK_RETURN);
    CHECK(strcmp(app.editor.lines[1], "5 2") == 0 && app.editor.line_count == 3);
    click(CUSTOM_SAVE);
    CHECK(app.custom.instance->width == 12 && app.custom.instance->height == 8);
    CHECK(app.custom.instance->count == 2);
    CHECK(app.achievements[ACHIEVEMENT_CUSTOM]);

    drag_box(&app.custom, 0, 9, 4);
    CHECK(app.custom.instance->boxes[0].placed && app.custom.instance->boxes[0].x == 9);
    bool show_cells = app.show_cells;
    key(SDLK_h);
    CHECK(app.show_cells != show_cells);
    click(CUSTOM_BACK);
    CHECK(current_screen(&app) == SCREEN_MENU);
    click(MENU_LOAD);
    int found = 0;
    for (int i = 0; i < app.instances.count; i++)
        found += strncmp(app.instances.names[i], "bp2d_2_12_8_h", 13) == 0;
    CHECK(found == 1);
}

static void test_navigation_and_achievements(void)
{
    go_to_menu();
    click(MENU_CREDITS);
    CHECK(current_screen(&app) == SCREEN_CREDITS);
    wheel(center(PLAY_LIST), -1);
    click(BACK);
    CHECK(current_screen(&app) == SCREEN_MENU);

    achievements_set(app.achievements, ACHIEVEMENT_HELLO, false);
    click(MASCOT);
    CHECK(app.achievements[ACHIEVEMENT_HELLO]);
    click(MENU_ACHIEVEMENTS);
    CHECK(current_screen(&app) == SCREEN_ACHIEVEMENTS);
    for (int i = 0; i < ACHIEVEMENT_COUNT; i++)
    {
        achievements_set(app.achievements, (Achievement)i, true);
        bool stored[ACHIEVEMENT_COUNT];
        achievements_load(stored);
        CHECK(stored[i]);
        click(achievement_reset(i));
        achievements_load(stored);
        CHECK(!stored[i] && !app.achievements[i]);
    }

    click(BACK);
    click(MENU_CREDITS);
    app.running = true;
    push_screen(&app, SCREEN_PLAY);
    key(SDLK_ESCAPE);
    press_key(SDLK_ESCAPE, true);
    CHECK(current_screen(&app) == SCREEN_CREDITS);
    for (int i = 0; i < 40; i++)
        push_screen(&app, i % 2 ? SCREEN_PLAY : SCREEN_LOAD);
    go_to_menu();
    CHECK(current_screen(&app) == SCREEN_MENU);
}

static void test_large_instances(void)
{
    static const struct
    {
        int width, height;
        double difficulty;
    } cases[] = {{200, 200, 3}, {200, 200, 9}, {200, 20, 1}, {20, 200, 2}, {500, 500, 5}};

    for (size_t i = 0; i < SDL_arraysize(cases); i++)
    {
        for (int random = 0; random < 2; random++)
        {
            Instance *instance = random
                                     ? generate_by_random_placement(cases[i].width, cases[i].height, 3, cases[i].difficulty)
                                     : generate_by_cutting(cases[i].width, cases[i].height, 3, cases[i].difficulty);
            int count = instance->count;
            play(instance);
            SDL_Rect screen = {0, 0, WINDOW_SIZE, WINDOW_SIZE};
            SDL_Rect visible;
            CHECK(SDL_IntersectRect(&screen, &app.play.board, &visible) && SDL_RectEquals(&visible, &app.play.board));

            for (size_t s = 0; s < SDL_arraysize(SOLVER_BUTTONS); s++)
            {
                click(PLAY_SOLVERS);
                Uint32 start = SDL_GetTicks();
                click(SOLVER_BUTTONS[s].rect);
                Uint32 elapsed = SDL_GetTicks() - start;
                if (elapsed > 1500)
                    fprintf(stderr, "%s: %d boxes in %dx%d took %u ms\n", SOLVER_BUTTONS[s].label, count,
                            cases[i].width, cases[i].height, elapsed);
                CHECK(elapsed <= 1500);
            }
        }
    }
}

static void test_boxes_stay_visible(void)
{
    static const int sizes[][2] = {{20, 2}, {2, 20}, {20, 16}};
    play(make_instance(20, 20, 3, sizes));
    Table *table = &app.play;
    CHECK(find_box_on_screen(table, 0).x >= 0);

    int right = 0;
    for (int x = 0; x < WINDOW_SIZE; x++)
    {
        SDL_Point point = find_box_on_screen(table, 0);
        point.x = x;
        if (table_box_at(table, point) == 0)
            right = x;
    }
    CHECK(right < PLAY_LIST.x + PLAY_LIST.w - 1);

    drag_box(table, 0, 0, 0);
    CHECK(table->instance->boxes[0].placed);
    press(find_box_on_screen(table, 0));
    release((SDL_Point){PLAY_LIST.w / 2, 500});
    CHECK(!table->instance->boxes[0].placed);
}

int main(int argc, char **argv)
{
    char directory[] = "/tmp/palletizer_XXXXXX";
    char *assets = argc == 2 ? realpath(argv[1], NULL) : NULL;
    if (!assets || !mkdtemp(directory) || chdir(directory) != 0 || symlink(assets, "assets") != 0)
        return EXIT_FAILURE;
    free(assets);

    SDL_SetHint(SDL_HINT_VIDEODRIVER, "dummy");
    if (!app_init(&app))
        return EXIT_FAILURE;

    test_generator_menu();
    test_drag_and_win();
    test_rotation();
    test_solvers_and_win();
    test_save_and_load();
    test_load_scroll();
    test_custom();
    test_navigation_and_achievements();
    test_boxes_stay_visible();
    test_large_instances();
    app_quit(&app);

    printf("%d checks, %d failed\n", checks, failures);
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
