#include "achievements.h"

#include <cjson/cJSON.h>
#include <stdio.h>
#include <stdlib.h>

#define ACHIEVEMENTS_FILE "achievements.json"
#define MAX_FILE_SIZE 1024

static const char *const KEYS[ACHIEVEMENT_COUNT] = {"win_a_game", "create_custom_game", "say_hello"};

void achievements_load(bool unlocked[ACHIEVEMENT_COUNT])
{
    for (int i = 0; i < ACHIEVEMENT_COUNT; i++)
        unlocked[i] = false;

    FILE *file = fopen(ACHIEVEMENTS_FILE, "r");
    if (!file)
        return;

    char data[MAX_FILE_SIZE + 1];
    size_t length = fread(data, 1, MAX_FILE_SIZE, file);
    data[length] = '\0';
    fclose(file);

    cJSON *json = cJSON_Parse(data);
    for (int i = 0; i < ACHIEVEMENT_COUNT; i++)
    {
        const cJSON *item = cJSON_GetObjectItem(json, KEYS[i]);
        unlocked[i] = cJSON_IsTrue(item) || (cJSON_IsNumber(item) && item->valueint != 0);
    }
    cJSON_Delete(json);
}

void achievements_set(bool unlocked[ACHIEVEMENT_COUNT], Achievement achievement, bool value)
{
    if (unlocked[achievement] == value)
        return;
    unlocked[achievement] = value;

    cJSON *json = cJSON_CreateObject();
    for (int i = 0; i < ACHIEVEMENT_COUNT; i++)
        cJSON_AddNumberToObject(json, KEYS[i], unlocked[i]);
    char *text = cJSON_Print(json);

    FILE *file = fopen(ACHIEVEMENTS_FILE, "w");
    if (file && text)
        fprintf(file, "%s\n", text);
    if (file)
        fclose(file);
    free(text);
    cJSON_Delete(json);
}
