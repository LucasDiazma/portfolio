#ifndef UI_H
#define UI_H

#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <stdbool.h>

#include "instance.h"

#define WINDOW_SIZE 1200
#define TEXT_MAX_LINES 200
#define TEXT_MAX_COLUMNS 32

typedef struct
{
    char lines[TEXT_MAX_LINES][TEXT_MAX_COLUMNS];
    int line_count;
    int line;
    int column;
} TextEditor;

typedef enum
{
    FONT_MAIN,
    FONT_TITLE,
    FONT_LARGE,
    FONT_MEDIUM,
    FONT_SMALL,
    FONT_COUNT
} FontId;

extern const SDL_Color COLOR_BACKGROUND;
extern const SDL_Color COLOR_PANEL;
extern const SDL_Color COLOR_BOARD;
extern const SDL_Color COLOR_BUTTON;
extern const SDL_Color COLOR_BUTTON_ACTIVE;
extern const SDL_Color COLOR_TEXT;
extern const SDL_Color COLOR_PRIMARY;
extern const SDL_Color COLOR_DANGER;
extern const SDL_Color COLOR_HIGHLIGHT;
extern const SDL_Color COLOR_GOLD;

bool ui_init(void);
void ui_quit(void);
SDL_Renderer *ui_renderer(void);
SDL_Texture *ui_load_image(const char *path);

bool ui_contains(SDL_Rect rect, SDL_Point point);
int ui_text_width(FontId font, const char *text);
int ui_line_height(FontId font);

void ui_clear(void);
void ui_present(void);
void ui_clip(const SDL_Rect *rect);
void ui_fill(SDL_Rect rect, SDL_Color color);
void ui_outline(SDL_Rect rect, SDL_Color color, int thickness);
void ui_text(FontId font, const char *text, int x, int y, SDL_Color color);
void ui_text_centered(FontId font, const char *text, SDL_Rect rect, SDL_Color color);
void ui_text_wrapped(FontId font, const char *text, SDL_Rect rect, SDL_Color color);
void ui_text_pulsing(FontId font, const char *text, int x, int y, SDL_Color color, double angle);
void ui_button(SDL_Rect rect, const char *label, SDL_Color color);
void ui_caret(int x, int y, int height);
void ui_board(SDL_Rect rect, int cell);
void ui_box(const Box *box, SDL_Rect rect, int cell, bool show_cells, bool selected);

void editor_init(TextEditor *editor);
void editor_insert(TextEditor *editor, const char *text);
void editor_key(TextEditor *editor, SDL_Keycode key);

#endif
