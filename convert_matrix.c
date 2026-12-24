#include "text_input.h"

#define LINE_SIZE 512

typedef struct {
    uint16_t city_count;
    double  *distance;
    bool    *seen;
} Matrix;

static char *trim(char *text) {
    char *end;

    if (text != NULL) {
        text = skip_whitespace(text);
        end  = text + strlen(text);
        while (end > text && strchr(WHITESPACE, end[-1]) != NULL) {
            end--;
        }
        *end = '\0';
    }
    return text;
}

/* пустое поле не должно сдвигать остальные столбцы */
static bool split_fields(char *line, char *fields[4]) {
    char   *next;
    uint8_t index;
    bool    success;

    success = line != NULL && fields != NULL;
    if (success) {
        for (index = 0; index < 4 && success; index++) {
            next    = strchr(line, ',');
            success = index < 3 ? next != NULL : next == NULL;
            if (next != NULL) {
                *next = '\0';
                next++;
            }
            fields[index] = trim(line);
            line          = next;
        }
    }
    return success;
}

static bool read_header(FILE *file) {
    char  line[LINE_SIZE];
    char *text    = line;
    bool  success = read_line(file, line, sizeof(line));

    if (success && strncmp(text, "\xEF\xBB\xBF", 3) == 0) {
        text += 3;
    }
    return success && strcmp(trim(text), "FROM_ID,TO_ID,DURATION_H,DIST_KM") == 0;
}

static bool parse_distance(char *text, double *value) {
    bool  success = false;

    if (text != NULL && value != NULL) {
        if (strcmp(text, "null") == 0 || strcmp(text, "NULL") == 0) {
            *value = -1.0;
            success = true;
        } else {
            success = parse_double(&text, value)
                      && *text == '\0'
                      && (*value == -1.0 || *value >= 0.0);
        }
    }
    return success;
}

static bool store_distance(char   *fields[4],
                           Matrix *matrix,
                           size_t  line_number) {
    uint16_t row;
    uint16_t column;
    uint32_t index;
    double   distance;
    bool     success = false;

    if (fields != NULL && matrix != NULL
        && matrix->distance != NULL && matrix->seen != NULL) {
        if (parse_numbers(fields[0], &row, 1, 1, matrix->city_count) != 1
            || parse_numbers(fields[1], &column, 1, 1, matrix->city_count) != 1
            || !parse_distance(fields[3], &distance)
            || distance > SEARCH_MAX_DISTANCE(matrix->city_count)) {
            printf("ошибка: неверные данные в строке %zu\n", line_number);
        } else {
            index = (uint32_t)(row - 1) * matrix->city_count
                    + (uint32_t)(column - 1);
            success = !matrix->seen[index];
            if (!success) {
                printf("ошибка: строка %zu, повтор пары %d и %d\n",
                       line_number, row, column);
            } else {
                matrix->distance[index] = row == column ? 0.0 : distance;
                matrix->seen[index]     = true;
            }
        }
    }
    return success;
}

static bool load_from_csv(FILE *file, Matrix *matrix) {
    char     line[LINE_SIZE];
    char    *fields[4];
    char    *text;
    size_t   line_number = 1;
    uint32_t pair_count  = 0;
    uint32_t cell_count  = 0;
    bool     success     = file != NULL && matrix != NULL && matrix->city_count >= 2;

    if (success && !read_header(file)) {
        printf("ошибка: ожидается заголовок FROM_ID,TO_ID,DURATION_H,DIST_KM\n");
        success = false;
    }
    if (success) {
        cell_count       = (uint32_t)matrix->city_count * matrix->city_count;
        matrix->distance = calloc(cell_count, sizeof(*matrix->distance));
        matrix->seen     = calloc(cell_count, sizeof(*matrix->seen));
        success          = matrix->distance != NULL && matrix->seen != NULL;
    }
    while (success && fgets(line, sizeof(line), file) != NULL) {
        line_number++;
        success = strchr(line, '\n') != NULL || feof(file);
        text    = trim(line);
        if (!success) {
            printf("ошибка: слишком длинная строка %zu\n", line_number);
        } else if (*text != '\0' && !split_fields(text, fields)) {
            printf("ошибка: в строке %zu должно быть четыре поля\n", line_number);
            success = false;
        } else if (*text != '\0') {
            success = store_distance(fields, matrix, line_number);
            pair_count += success;
        }
    }
    if (success && pair_count != cell_count) {
        printf("ошибка: прочитано %zu пар из %zu\n", (size_t)pair_count, (size_t)cell_count);
        success = false;
    }
    return success && !ferror(file);
}

static bool save_to_txt(FILE *file, const Matrix *matrix) {
    uint32_t index = 0;
    char     separator;
    uint16_t row;
    uint16_t column;
    bool     success;

    success = file != NULL
              && matrix != NULL
              && matrix->distance != NULL
              && fprintf(file, "%d\n", matrix->city_count) > 0;
    for (row = 0; success && row < matrix->city_count; row++) {
        for (column = 0; success && column < matrix->city_count; column++) {
            separator = column + 1 == matrix->city_count ? '\n' : ' ';
            success   = fprintf(file, "%.17g%c",
                                matrix->distance[index++], separator) > 0;
        }
    }
    return success && fflush(file) == 0;
}

int main(int argc, char *argv[]) {
    Matrix matrix    = {0};
    char   output_file[64];
    FILE  *file      = NULL;
    int    exit_code = EXIT_FAILURE;
    bool   success;

    if (argc == 1) {
        matrix.city_count = 44;
    } else if (argc == 2 && argv != NULL) {
        if (parse_numbers(argv[1], &matrix.city_count, 1, 2, UINT16_MAX) != 1) {
            matrix.city_count = 0;
        }
    }
    success = matrix.city_count >= 2;
    if (success) {
        file    = fopen("ors_matrix.csv", "r");
        success = load_from_csv(file, &matrix);
        if (!success) {
            printf("ошибка чтения файла ors_matrix.csv или выделения памяти\n");
        }
    } else {
        printf("укажите количество городов от 2 до %d\n", UINT16_MAX);
    }
    if (file != NULL && fclose(file) != 0) {
        success = false;
    }
    if (success) {
        snprintf(output_file, sizeof(output_file), "matrix_%d.txt", matrix.city_count);
        file    = fopen(output_file, "w");
        success = save_to_txt(file, &matrix);
        if (file != NULL && fclose(file) != 0) {
            success = false;
        }
        printf("%s %s\n", success ? "готово: создан файл" : "ошибка записи файла", output_file);
    }
    free(matrix.seen);
    free(matrix.distance);
    if (success) {
        exit_code = EXIT_SUCCESS;
    }
    return exit_code;
}
