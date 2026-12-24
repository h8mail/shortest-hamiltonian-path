#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "data_loader.h"
#include "console.h"
#include "text_input.h"

#define METHOD_COUNT 3

/* в русских названиях один символ может занимать несколько байтов */
static bool print_padded(const char *text, uint8_t width) {
    uint8_t char_count = 0;
    bool    success    = text != NULL && printf("%s", text) >= 0;

    if (success) {
        while (char_count < width && *text != '\0') {
            if (((unsigned char)*text & 0xC0) != 0x80) {
                char_count++;
            }
            text++;
        }
        if (char_count < width) {
            success = printf("%*s", width - char_count, "") >= 0;
        }
    }
    return success;
}

static bool print_city_menu(const CityGraph *graph) {
    uint16_t index;
    uint16_t left_count;
    bool     success = graph != NULL && graph->city_names != NULL;

    if (success) {
        left_count = (uint16_t)((graph->city_count + 1u) / 2u);
        success = printf("\nсписок доступных городов (%d шт.):\n", graph->city_count) >= 0;
        for (index = 0; success && index < left_count; index++) {
            success = printf("%3d. ", index + 1) >= 0
                      && print_padded(graph->city_names[index], 28);
            if (success && index + left_count < graph->city_count) {
                success = printf("%3d. ", index + left_count + 1) >= 0
                          && print_padded(graph->city_names[index + left_count], 28);
            }
            success = success && putchar('\n') != EOF;
        }
    }
    return success;
}

/* остаток длинной строки не должен попадать в следующий ответ */
static bool read_console_line(char *line, uint32_t size) {
    int  ch;
    bool success = read_line(stdin, line, size);

    if (!success && line != NULL && size > 1 && !feof(stdin) && !ferror(stdin)) {
        do {
            ch = getchar();
        } while (ch != '\n' && ch != EOF);
        printf("ошибка: слишком длинная строка\n");
    }
    return success;
}

/* номера в меню начинаются с единицы, индексы в матрице с нуля */
static bool read_city_list(uint16_t total_cities, uint16_t selected_count,
                           uint16_t *selected_cities) {
    uint32_t size     = number_line_size(selected_count);
    char    *line     = size > 0 ? malloc((size_t)size) : NULL;
    bool    *used     = total_cities > 0 ? malloc((size_t)total_cities * sizeof(*used)) : NULL;
    bool     is_valid = false;
    uint16_t index;
    uint16_t city;

    if (line == NULL || used == NULL) {
        printf("ошибка: недостаточно памяти для выбора городов\n");
    }
    while (line != NULL && used != NULL && selected_cities != NULL
           && !is_valid && !feof(stdin) && !ferror(stdin)) {
        printf("введите номера городов через пробел:\n");
        if (read_console_line(line, size)) {
            is_valid = parse_numbers(line, selected_cities, selected_count, 1,
                                     total_cities) == selected_count;
            if (!is_valid) {
                printf("ошибка: номера должны быть от 1 до %d, всего — %d\n",
                       total_cities, selected_count);
            }
        }
        memset(used, 0, (size_t)total_cities * sizeof(*used));
        for (index = 0; is_valid && index < selected_count; index++) {
            city = (uint16_t)(selected_cities[index] - 1);
            if (used[city]) {
                printf("ошибка: город номер %d указан повторно\n", city + 1);
                is_valid = false;
            }
            used[city]             = true;
            selected_cities[index] = city;
        }
    }
    free(line);
    free(used);
    return is_valid;
}

static uint16_t select_cities(uint16_t total_cities, uint16_t *selected_cities) {
    char     line[128];
    uint16_t selected_count = 0;

    while (selected_cities != NULL && total_cities >= 2 && selected_count == 0
           && !feof(stdin) && !ferror(stdin)) {
        printf("\nвведите количество городов: ");
        if (read_console_line(line, sizeof(line))
            && parse_numbers(line, &selected_count, 1, 2, total_cities) != 1) {
            printf("ошибка: введите целое число от 2 до %d\n", total_cities);
            selected_count = 0;
        }
    }
    if (selected_count > 0 && !read_city_list(total_cities, selected_count, selected_cities)) {
        selected_count = 0;
    }
    return selected_count;
}

bool print_distance(double distance) {
    bool success = printf("%.3f км", distance) >= 0;

    return success;
}

static bool validate_methods(const uint16_t *method_numbers, uint8_t method_count,
                             const uint8_t *city_limits, uint16_t city_count) {
    bool    used[METHOD_COUNT] = {0};
    uint8_t index;
    uint8_t method_index;
    bool    is_valid           = method_numbers != NULL && city_limits != NULL
                                 && method_count > 0 && method_count <= METHOD_COUNT;

    if (is_valid) {
        for (index = 0; index < method_count; index++) {
            method_index = (uint8_t)(method_numbers[index] - 1);
            if (used[method_index]) {
                printf("ошибка: алгоритм %d указан повторно\n", method_index + 1);
                is_valid = false;
            } else if (city_limits[method_index] > 0 && city_count > city_limits[method_index]) {
                printf("алгоритм %d недоступен: выбрано городов — %d, максимум — %d\n",
                       method_index + 1, city_count, city_limits[method_index]);
                is_valid = false;
            }
            used[method_index] = true;
        }
    }
    return is_valid;
}

/* проверяем весь список до запуска первого алгоритма */
static uint8_t read_methods(uint16_t city_count, const uint8_t *city_limits,
                            uint16_t *method_numbers) {
    char     line[128];
    uint8_t  method_count = 0;

    while (method_numbers != NULL && city_limits != NULL && method_count == 0
           && !feof(stdin) && !ferror(stdin)) {
        printf("введите номера алгоритмов через пробел: ");
        if (read_console_line(line, sizeof(line))) {
            method_count = (uint8_t)parse_numbers(line, method_numbers, METHOD_COUNT, 1, METHOD_COUNT);
            if (method_count == 0) {
                printf("ошибка: введите номера от 1 до %d через пробел\n", METHOD_COUNT);
            } else if (!validate_methods(method_numbers, method_count, city_limits, city_count)) {
                method_count = 0;
            }
        }
    }
    return method_count;
}

static bool run_selected_methods(const SearchInputData *input,
                                 const char *const *city_names,
                                 RunMethod          run_method) {
    const char *method_labels[] = {
        "1. поиск с возвратом",
        "2. метод ветвей и границ",
        "3. комбинированный"
    };
    SearchMethod methods[] = {
        method_backtracking,
        method_branch_and_bound,
        method_combined_annealing
    };

    const uint8_t city_limits[METHOD_COUNT] = {
        SEARCH_BACKTRACKING_MAX_CITIES, 0, 0
    };
    uint16_t     method_numbers[METHOD_COUNT];
    uint8_t      index;
    uint8_t      method_index;
    uint8_t      method_count = 0;
    SearchStatus status;
    bool         success;

    if (input != NULL && city_names != NULL && run_method != NULL) {
        printf("\nвыберите один или несколько алгоритмов:\n");
        for (index = 0; index < METHOD_COUNT; index++) {
            printf("  %s", method_labels[index]);
            if (city_limits[index] > 0) {
                printf(" (максимум %d)", city_limits[index]);
            }
            printf("\n");
        }
        method_count = read_methods(input->count_selected_cities, city_limits, method_numbers);
    }
    success = method_count > 0;
    if (success) {
        printf("\nрезультаты поиска, выбрано городов: %d\n", input->count_selected_cities);
    }
    for (index = 0; index < method_count; index++) {
        method_index = (uint8_t)(method_numbers[index] - 1);
        if (!print_padded(method_labels[method_index], 36)) {
            status = SEARCH_ERR_ARGUMENT;
        } else {
            status = run_method(methods[method_index], input, city_names);
        }
        success = success && status == SEARCH_OK;
    }
    return success;
}

typedef struct {
    const char   **city_names;
    const double **rows;
    double        *matrix;
} Subgraph;

/* порядок строк и столбцов совпадает с порядком выбранных городов */
static bool build_subgraph(Subgraph *subgraph, const CityGraph *graph,
                           const uint16_t *selected_cities, uint16_t selected_count) {
    uint16_t row;
    uint16_t column;
    bool     success = subgraph != NULL && graph != NULL && selected_cities != NULL
                       && graph->distance != NULL && graph->city_names != NULL
                       && selected_count <= graph->city_count && selected_count >= 2;

    for (row = 0; success && row < selected_count; row++) {
        success = selected_cities[row] < graph->city_count
                  && graph->distance[selected_cities[row]] != NULL
                  && graph->city_names[selected_cities[row]] != NULL;
    }
    if (success) {
        subgraph->rows       = malloc((size_t)selected_count * sizeof(*subgraph->rows));
        subgraph->matrix     = malloc((size_t)selected_count * selected_count * sizeof(double));
        subgraph->city_names = malloc((size_t)selected_count * sizeof(*subgraph->city_names));
        success = subgraph->rows != NULL && subgraph->matrix != NULL
                  && subgraph->city_names != NULL;
        if (!success) {
            printf("ошибка: не удалось выделить память для подграфа\n");
        }
    }
    for (row = 0; success && row < selected_count; row++) {
        const double *source = graph->distance[selected_cities[row]];
        double       *target = subgraph->matrix + (size_t)row * selected_count;

        subgraph->city_names[row] = graph->city_names[selected_cities[row]];
        for (column = 0; column < selected_count; column++) {
            target[column] = source[selected_cities[column]];
        }
        subgraph->rows[row] = target;
    }
    return success;
}

static bool run_interactive(const CityGraph *graph, RunMethod run_method) {
    Subgraph    subgraph        = {0};
    uint16_t   *selected_cities = NULL;
    SearchInputData input;
    uint16_t    selected_count  = 0;
    bool        success;

    success = graph != NULL
              && graph->city_names != NULL
              && graph->distance != NULL
              && graph->city_count >= 2;
    if (success) {
        selected_cities = calloc(graph->city_count, sizeof(*selected_cities));
        success         = selected_cities != NULL;
        if (!success) {
            printf("ошибка: недостаточно памяти для списка городов\n");
        }
    }
    if (success && print_city_menu(graph)) {
        selected_count = select_cities(graph->city_count, selected_cities);
    }
    success = selected_count > 0
              && build_subgraph(&subgraph, graph, selected_cities, selected_count);
    if (success) {
        input.count_selected_cities = selected_count;
        input.distance_matrix       = subgraph.rows;
        success          = run_selected_methods(&input, subgraph.city_names, run_method);
    }
    free(subgraph.matrix);
    free(subgraph.city_names);
    free(subgraph.rows);
    free(selected_cities);
    return success;
}

int run_console(int argc, char *argv[], RunMethod run_method) {
    CityGraph   graph       = {0};
    const char *cities_file = argv != NULL && argc >= 2 ? argv[1] : "cities_44.txt";
    const char *matrix_file = argv != NULL && argc >= 3 ? argv[2] : "matrix_44.txt";
    int         status      = EXIT_FAILURE;

    if (run_method == NULL || argv == NULL || cities_file == NULL || matrix_file == NULL) {
        printf("ошибка: неверные параметры запуска\n");
    } else if (argc > 3) {
        printf("укажите только файл городов и файл матрицы\n");
    } else if (load_graph(&graph, cities_file, matrix_file)) {
        printf("загружено городов: %d\n", graph.city_count);
        if (run_interactive(&graph, run_method)) {
            status = EXIT_SUCCESS;
        }
        free_graph(&graph);
    }
    printf("\nНажмите Enter для выхода...");
    fflush(stdout);
    getchar();
    return status;
}
