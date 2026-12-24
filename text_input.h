#ifndef TEXT_INPUT_H
#define TEXT_INPUT_H

#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "search_api.h"

#define WHITESPACE " \t\r\n\v\f"

static inline bool matrix_fits(uint16_t city_count) {
    return city_count >= 2;
}

/* длинную строку нельзя разбирать как несколько записей */
static inline bool read_line(FILE *file, char *line, uint32_t size) {
    bool success;

    success = file != NULL && line != NULL && size > 1 && size <= INT_MAX;
    if (success) {
        success = fgets(line, (int)size, file) != NULL && !ferror(file)
                  && (strchr(line, '\n') != NULL || feof(file));
    }
    return success;
}

static inline uint32_t number_line_size(uint16_t number_count) {
    uint32_t size = 0;

    if (number_count > 0) {
        size = 512u + 32u * number_count;
    }
    return size;
}

static inline char *read_number_line(FILE *file, uint16_t number_count) {
    char    *line = NULL;
    uint32_t size = number_line_size(number_count);

    if (file != NULL && size > 0) {
        line = malloc((size_t)size);
        if (line != NULL && !read_line(file, line, size)) {
            free(line);
            line = NULL;
        }
    }
    return line;
}

static inline char *skip_whitespace(char *text) {
    if (text != NULL) {
        text += strspn(text, WHITESPACE);
    }
    return text;
}

static inline bool only_whitespace(const char *text) {
    return text != NULL && text[strspn(text, WHITESPACE)] == '\0';
}

static inline bool parse_double(char **cursor, double *value) {
    char *start;
    char *end;
    bool  success;

    success = cursor != NULL && *cursor != NULL && value != NULL;
    if (success) {
        start = skip_whitespace(*cursor);
        *value = strtod(start, &end);

        success = end != start && isfinite(*value) && strchr(WHITESPACE, *end) != NULL;
        if (success && *value == 0.0) {
            /* отличаем записанный ноль от слишком малого числа */
            start += strspn(start, "+-0.");
            success = start == end || *start == 'e' || *start == 'E';
        } else if (success) {
            success = fabs(*value) >= DBL_MIN;
        }
        *cursor = end;
    }
    return success;
}

static inline uint16_t parse_numbers(char *cursor, uint16_t *numbers, uint16_t capacity,
                                     uint16_t minimum, uint16_t maximum) {
    char    *end;
    long     value;
    uint16_t number_count = 0;
    bool     success      = cursor != NULL && numbers != NULL;

    if (success && strncmp(cursor, "\xEF\xBB\xBF", 3) == 0) {
        cursor += 3;
    }
    while (success && number_count < capacity && !only_whitespace(cursor)) {
        errno   = 0;
        value   = strtol(cursor, &end, 10);
        success = errno != ERANGE && end != cursor && value >= minimum && value <= maximum
                  && strchr(WHITESPACE, *end) != NULL;
        if (success) {
            numbers[number_count++] = (uint16_t)value;
            cursor = end;
        }
    }
    if (!success || !only_whitespace(cursor)) {
        number_count = 0;
    }
    return number_count;
}

/* число городов проверяем до записи в короткий беззнаковый тип */
static inline bool read_city_count(FILE *file, uint16_t *city_count) {
    char *line    = city_count != NULL ? read_number_line(file, 1) : NULL;
    bool  success = line != NULL && parse_numbers(line, city_count, 1, 2, UINT16_MAX) == 1;

    free(line);
    return success;
}

#endif
