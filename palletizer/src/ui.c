#include "ui.h"

#include <SDL2/SDL_image.h>
#include <stdio.h>
#include <string.h>

#define FONT_DIR "assets/fonts/"
#define CARET_BLINK_MS 500
#define CARET_WIDTH 3
#define BUTTON_PADDING 6
#define MIN_GRID_CELL 5
#define MIN_FRAME_CELL 10

const SDL_Color COLOR_BACKGROUND = {10, 7, 22, 255};
const SDL_Color COLOR_PANEL = {22, 16, 40, 255};
const SDL_Color COLOR_BOARD = {31, 23, 56, 255};
const SDL_Color COLOR_BUTTON = {45, 34, 76, 255};
const SDL_Color COLOR_BUTTON_ACTIVE = {90, 68, 150, 255};
const SDL_Color COLOR_TEXT = {240, 235, 255, 255};
const SDL_Color COLOR_PRIMARY = {236, 72, 153, 255};
const SDL_Color COLOR_DANGER = {244, 63, 94, 255};
const SDL_Color COLOR_HIGHLIGHT = {251, 191, 36, 255};
const SDL_Color COLOR_GOLD = {255, 215, 0, 255};

static const SDL_Color BOX_COLORS[] = {
    {168, 85, 247, 255}, {99, 102, 241, 255}, {59, 130, 246, 255}, {34, 211, 238, 255},
    {236, 72, 153, 255}, {244, 63, 94, 255}, {251, 191, 36, 255}, {163, 230, 53, 255}};

static const struct
{
    const char *path;
    int size;
} FONT_FILES[FONT_COUNT] = {
    [FONT_MAIN] = {FONT_DIR "PixelifySans.ttf", 32},
    [FONT_TITLE] = {FONT_DIR "PixelifySans.ttf", 110},
    [FONT_LARGE] = {FONT_DIR "PixelOperator.ttf", 48},
    [FONT_MEDIUM] = {FONT_DIR "PixelOperator.ttf", 40},
    [FONT_SMALL] = {FONT_DIR "PixelOperator.ttf", 20},
};

static SDL_Window *window;
static SDL_Renderer *renderer;
static SDL_Texture *canvas;
static TTF_Font *fonts[FONT_COUNT];

bool ui_init(void)
{
    if (SDL_Init(SDL_INIT_VIDEO) != 0 || TTF_Init() != 0)
    {
        fprintf(stderr, "SDL initialisation failed: %s\n", SDL_GetError());
        return false;
    }

    SDL_Rect usable;
    int size = WINDOW_SIZE;
    if (SDL_GetDisplayUsableBounds(0, &usable) == 0)
        size = SDL_min(size, SDL_min(usable.w, usable.h) * 95 / 100);

    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "linear");
    window = SDL_CreateWindow("Palletizer", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                              size, size, SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE);
    renderer = window ? SDL_CreateRenderer(window, -1, 0) : NULL;
    if (!renderer)
    {
        fprintf(stderr, "Window creation failed: %s\n", SDL_GetError());
        return false;
    }
    SDL_RenderSetLogicalSize(renderer, WINDOW_SIZE, WINDOW_SIZE);
    canvas = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, WINDOW_SIZE, WINDOW_SIZE);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

    for (int i = 0; i < FONT_COUNT; i++)
    {
        fonts[i] = TTF_OpenFont(FONT_FILES[i].path, FONT_FILES[i].size);
        if (!fonts[i])
        {
            fprintf(stderr, "%s\nRun the program from the project root.\n", TTF_GetError());
            return false;
        }
    }
    TTF_SetFontWrappedAlign(fonts[FONT_SMALL], TTF_WRAPPED_ALIGN_CENTER);
    return true;
}

void ui_quit(void)
{
    for (int i = 0; i < FONT_COUNT; i++)
        if (fonts[i])
            TTF_CloseFont(fonts[i]);
    if (canvas)
        SDL_DestroyTexture(canvas);
    if (renderer)
        SDL_DestroyRenderer(renderer);
    if (window)
        SDL_DestroyWindow(window);
    TTF_Quit();
    SDL_Quit();
}

SDL_Renderer *ui_renderer(void)
{
    return renderer;
}

SDL_Texture *ui_load_image(const char *path)
{
    SDL_Texture *texture = IMG_LoadTexture(renderer, path);
    if (!texture)
        fprintf(stderr, "Cannot load %s: %s\n", path, IMG_GetError());
    return texture;
}

bool ui_contains(SDL_Rect rect, SDL_Point point)
{
    return SDL_PointInRect(&point, &rect);
}

int ui_text_width(FontId font, const char *text)
{
    int width = 0;
    TTF_SizeUTF8(fonts[font], text, &width, NULL);
    return width;
}

int ui_line_height(FontId font)
{
    return TTF_FontHeight(fonts[font]);
}

static void set_color(SDL_Color color)
{
    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
}

void ui_clear(void)
{
    if (canvas)
        SDL_SetRenderTarget(renderer, canvas);
    set_color(COLOR_BACKGROUND);
    SDL_RenderClear(renderer);
}

void ui_present(void)
{
    if (canvas)
    {
        SDL_SetRenderTarget(renderer, NULL);
        set_color(COLOR_BACKGROUND);
        SDL_RenderClear(renderer);
        SDL_RenderCopy(renderer, canvas, NULL, NULL);
    }
    SDL_RenderPresent(renderer);
}

void ui_clip(const SDL_Rect *rect)
{
    SDL_RenderSetClipRect(renderer, rect);
}

void ui_fill(SDL_Rect rect, SDL_Color color)
{
    set_color(color);
    SDL_RenderFillRect(renderer, &rect);
}

void ui_outline(SDL_Rect rect, SDL_Color color, int thickness)
{
    set_color(color);
    for (int i = 0; i < thickness; i++)
    {
        SDL_Rect border = {rect.x - i, rect.y - i, rect.w + 2 * i, rect.h + 2 * i};
        SDL_RenderDrawRect(renderer, &border);
    }
}

static SDL_Texture *text_texture(FontId font, const char *text, SDL_Color color, int wrap, SDL_Point *size)
{
    *size = (SDL_Point){0, 0};
    if (!text[0])
        return NULL;

    SDL_Surface *surface = wrap > 0
                               ? TTF_RenderUTF8_Blended_Wrapped(fonts[font], text, color, (Uint32)wrap)
                               : TTF_RenderUTF8_Blended(fonts[font], text, color);
    if (!surface)
        return NULL;

    SDL_Texture *texture = SDL_CreateTextureFromSurface(renderer, surface);
    *size = (SDL_Point){surface->w, surface->h};
    SDL_FreeSurface(surface);
    return texture;
}

static void draw_and_free(SDL_Texture *texture, SDL_Rect target, double angle)
{
    if (!texture)
        return;
    SDL_RenderCopyEx(renderer, texture, NULL, &target, angle, NULL, SDL_FLIP_NONE);
    SDL_DestroyTexture(texture);
}

void ui_text(FontId font, const char *text, int x, int y, SDL_Color color)
{
    SDL_Point size;
    SDL_Texture *texture = text_texture(font, text, color, 0, &size);
    draw_and_free(texture, (SDL_Rect){x, y, size.x, size.y}, 0.0);
}

void ui_text_centered(FontId font, const char *text, SDL_Rect rect, SDL_Color color)
{
    SDL_Point size;
    SDL_Texture *texture = text_texture(font, text, color, 0, &size);
    int available = rect.w - 2 * BUTTON_PADDING;
    if (size.x > available)
    {
        size.y = size.y * available / size.x;
        size.x = available;
    }
    draw_and_free(texture, (SDL_Rect){rect.x + (rect.w - size.x) / 2, rect.y + (rect.h - size.y) / 2, size.x, size.y}, 0.0);
}

void ui_text_wrapped(FontId font, const char *text, SDL_Rect rect, SDL_Color color)
{
    SDL_Point size;
    SDL_Texture *texture = text_texture(font, text, color, rect.w, &size);
    draw_and_free(texture, (SDL_Rect){rect.x + (rect.w - size.x) / 2, rect.y, size.x, size.y}, 0.0);
}

void ui_text_pulsing(FontId font, const char *text, int x, int y, SDL_Color color, double angle)
{
    float cycle = (float)(SDL_GetTicks() % 3000) / 3000.0f;
    float scale = cycle < 0.5f ? 1.0f + 0.4f * cycle : 1.4f - 0.4f * cycle;

    SDL_Point size;
    SDL_Texture *texture = text_texture(font, text, color, 0, &size);
    int width = (int)(size.x * scale), height = (int)(size.y * scale);
    draw_and_free(texture, (SDL_Rect){x - width / 2, y - height / 2, width, height}, angle);
}

void ui_button(SDL_Rect rect, const char *label, SDL_Color color)
{
    ui_fill(rect, color);
    ui_text_centered(FONT_MAIN, label, rect, COLOR_TEXT);
}

void ui_caret(int x, int y, int height)
{
    if ((SDL_GetTicks() / CARET_BLINK_MS) % 2 == 0)
        ui_fill((SDL_Rect){x, y, CARET_WIDTH, height}, COLOR_HIGHLIGHT);
}

static void draw_grid(SDL_Rect rect, int cell, SDL_Color color)
{
    set_color(color);
    for (int x = rect.x; x <= rect.x + rect.w; x += cell)
        SDL_RenderDrawLine(renderer, x, rect.y, x, rect.y + rect.h);
    for (int y = rect.y; y <= rect.y + rect.h; y += cell)
        SDL_RenderDrawLine(renderer, rect.x, y, rect.x + rect.w, y);
}

void ui_board(SDL_Rect rect, int cell)
{
    ui_fill(rect, COLOR_BOARD);
    if (cell >= MIN_GRID_CELL)
        draw_grid(rect, cell, COLOR_PANEL);
    ui_outline(rect, COLOR_HIGHLIGHT, 1);
}

static Uint8 lighten(Uint8 channel)
{
    return (Uint8)(channel * 0.65f + 255 * 0.35f);
}

void ui_box(const Box *box, SDL_Rect rect, int cell, bool show_cells, bool selected)
{
    SDL_Color color = BOX_COLORS[box->rank % (int)SDL_arraysize(BOX_COLORS)];

    if (show_cells)
    {
        ui_fill(rect, color);
        if (cell >= MIN_GRID_CELL)
            draw_grid(rect, cell, COLOR_BACKGROUND);
        else if (rect.w > 2 && rect.h > 2)
            ui_outline(rect, COLOR_BACKGROUND, 1);
        if (cell >= MIN_FRAME_CELL)
            ui_outline((SDL_Rect){rect.x + 2, rect.y + 2, rect.w - 3, rect.h - 3}, COLOR_BACKGROUND, 2);
    }
    else
    {
        int border = SDL_min(5, cell / 3);
        ui_fill(rect, (SDL_Color){lighten(color.r), lighten(color.g), lighten(color.b), 255});
        ui_fill((SDL_Rect){rect.x + border, rect.y + border, rect.w - 2 * border, rect.h - 2 * border}, color);
    }
    if (selected)
        ui_outline(rect, COLOR_HIGHLIGHT, 3);
}

void editor_init(TextEditor *editor)
{
    memset(editor, 0, sizeof(*editor));
    editor->line_count = 1;
}

void editor_insert(TextEditor *editor, const char *text)
{
    for (; *text; text++)
    {
        char *line = editor->lines[editor->line];
        size_t length = strlen(line);
        if (*text < ' ' || *text > '~' || length + 1 >= TEXT_MAX_COLUMNS)
            continue;
        memmove(&line[editor->column + 1], &line[editor->column], length - (size_t)editor->column + 1);
        line[editor->column++] = *text;
    }
}

static void remove_line(TextEditor *editor, int index)
{
    memmove(editor->lines[index], editor->lines[index + 1],
            (size_t)(editor->line_count - index - 1) * TEXT_MAX_COLUMNS);
    editor->line_count--;
    memset(editor->lines[editor->line_count], 0, TEXT_MAX_COLUMNS);
}

static void editor_backspace(TextEditor *editor)
{
    char *line = editor->lines[editor->line];
    if (editor->column > 0)
    {
        memmove(&line[editor->column - 1], &line[editor->column], strlen(line) - (size_t)editor->column + 1);
        editor->column--;
        return;
    }
    if (editor->line == 0)
        return;

    char *previous = editor->lines[editor->line - 1];
    size_t length = strlen(previous);
    if (length + strlen(line) + 1 > TEXT_MAX_COLUMNS)
        return;
    memcpy(&previous[length], line, strlen(line) + 1);
    remove_line(editor, editor->line);
    editor->line--;
    editor->column = (int)length;
}

static void editor_newline(TextEditor *editor)
{
    if (editor->line_count == TEXT_MAX_LINES)
        return;
    int next = editor->line + 1;
    memmove(editor->lines[next + 1 < TEXT_MAX_LINES ? next + 1 : next], editor->lines[next],
            (size_t)(editor->line_count - next) * TEXT_MAX_COLUMNS);
    editor->line_count++;

    char *line = editor->lines[editor->line];
    memset(editor->lines[next], 0, TEXT_MAX_COLUMNS);
    memcpy(editor->lines[next], &line[editor->column], strlen(line) - (size_t)editor->column + 1);
    line[editor->column] = '\0';
    editor->line = next;
    editor->column = 0;
}

void editor_key(TextEditor *editor, SDL_Keycode key)
{
    int length = (int)strlen(editor->lines[editor->line]);

    if (key == SDLK_BACKSPACE)
        editor_backspace(editor);
    else if (key == SDLK_RETURN || key == SDLK_KP_ENTER)
        editor_newline(editor);
    else if (key == SDLK_LEFT && editor->column > 0)
        editor->column--;
    else if (key == SDLK_RIGHT && editor->column < length)
        editor->column++;
    else if (key == SDLK_UP && editor->line > 0)
        editor->line--;
    else if (key == SDLK_DOWN && editor->line + 1 < editor->line_count)
        editor->line++;
    else if (key == SDLK_HOME)
        editor->column = 0;
    else if (key == SDLK_END)
        editor->column = length;

    length = (int)strlen(editor->lines[editor->line]);
    editor->column = SDL_min(editor->column, length);
}
