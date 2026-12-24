#include "data_loader.h"
#include "text_input.h"

static bool read_city(FILE *file, char **name) {
    char   line[512];
    char  *start;
    size_t name_length;
    bool   success;

    success = file != NULL && name != NULL && read_line(file, line, sizeof(line));
    if (success) {
        start       = skip_whitespace(line);
        name_length = strcspn(start, WHITESPACE);
        success = name_length > 0 && name_length < 128;
    }
    if (success) {
        *name = malloc(name_length + 1);
        success = *name != NULL;
    }
    if (success) {
        memcpy(*name, start, name_length);
        (*name)[name_length] = '\0';
    }
    return success;
}

static bool read_row(FILE *file, double *row, uint16_t index, uint16_t city_count) {
    char    *line    = file != NULL && row != NULL ? read_number_line(file, city_count) : NULL;
    char    *cursor  = line;
    uint16_t column;
    bool     success = line != NULL;

    for (column = 0; column < city_count && success; column++) {
        success = parse_double(&cursor, &row[column]);
        if (success && index == column) {
            success = row[column] == 0.0;
        } else if (success) {
            success = row[column] == -1.0
                      || (row[column] >= 0.0 && row[column] <= SEARCH_MAX_DISTANCE(city_count));
        }
        if (!success) {
            printf("ошибка в матрице: строка %d, столбец %d\n",
                   index + 1, column + 1);
        }
    }
    success = success && only_whitespace(cursor);
    free(line);
    return success;
}

static bool end_of_data(FILE *file) {
    char extra;

    return file != NULL && fscanf(file, " %c", &extra) == EOF && !ferror(file);
}

static bool load_cities(CityGraph *graph, const char *file_path) {
    FILE    *file = file_path != NULL ? fopen(file_path, "r") : NULL;
    uint16_t city_count;
    bool     success;

    success = graph != NULL && file != NULL
              && read_city_count(file, &city_count) && city_count >= 2;
    if (success) {
        graph->city_names = calloc(city_count, sizeof(*graph->city_names));
        success           = graph->city_names != NULL;
    }
    while (success && graph->city_count < city_count) {
        success = read_city(file, &graph->city_names[graph->city_count]);
        if (success) {
            graph->city_count++;
        }
    }
    success = success && end_of_data(file);
    if (file != NULL && fclose(file) != 0) {
        success = false;
    }
    return success;
}

static bool load_matrix(CityGraph *graph, const char *file_path) {
    FILE    *file = file_path != NULL ? fopen(file_path, "r") : NULL;
    uint16_t city_count;
    uint16_t row;
    bool     success;

    success = graph != NULL && file != NULL
              && read_city_count(file, &city_count) && city_count == graph->city_count;
    if (success) {
        graph->distance = calloc(city_count, sizeof(*graph->distance));
        success         = graph->distance != NULL;
    }
    for (row = 0; success && row < city_count; row++) {
        graph->distance[row] = malloc((size_t)city_count * sizeof(double));

        success = graph->distance[row] != NULL
                  && read_row(file, graph->distance[row], row, city_count);
    }
    success = success && end_of_data(file);
    if (file != NULL && fclose(file) != 0) {
        success = false;
    }
    return success;
}

bool load_graph(CityGraph *graph, const char *cities_file, const char *matrix_file) {
    CityGraph loaded  = {0};
    bool      success = false;

    if (graph != NULL && cities_file != NULL && matrix_file != NULL) {
        if (!load_cities(&loaded, cities_file)) {
            printf("ошибка загрузки справочника: %s\n", cities_file);
        } else if (!load_matrix(&loaded, matrix_file)) {
            printf("ошибка загрузки матрицы: %s\n", matrix_file);
        } else {
            free_graph(graph);
            *graph = loaded;
            success = true;
        }
        if (!success) {
            free_graph(&loaded);
        }
    }
    return success;
}

bool free_graph(CityGraph *graph) {
    uint16_t index;

    if (graph != NULL) {
        for (index = 0; index < graph->city_count; index++) {
            if (graph->city_names != NULL) {
                free(graph->city_names[index]);
            }
            if (graph->distance != NULL) {
                free(graph->distance[index]);
            }
        }
        free(graph->city_names);
        free(graph->distance);
        *graph = (CityGraph){0};
    }
    return graph != NULL;
}
