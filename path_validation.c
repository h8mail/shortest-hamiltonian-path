#include <math.h>
#include <stdlib.h>
#include "search_internal.h"

/* внутри поиска матрица уже проверена, изменяется только порядок городов */
bool is_path_valid(const SearchInputData *input, 
                   const uint16_t        *city_sequence_order,
                         uint16_t         city_in_route) {
    uint16_t previous, index, city;
    bool     is_valid;

    is_valid = input != NULL && input->distance_matrix != NULL && city_sequence_order != NULL
               && city_in_route >= 2 && city_in_route == input->count_selected_cities;
    for (index = 0; index < city_in_route && is_valid; index++) {
        city = city_sequence_order[index];
        if (city >= city_in_route || input->distance_matrix[city] == NULL) {
            is_valid = false;
        } else if (index > 0 && input->distance_matrix[city_sequence_order[index - 1]][city] < 0.0) {
            is_valid = false;
        }
        for (previous = 0; is_valid && previous < index; previous++) {
            is_valid = city_sequence_order[previous] != city;
        }
    }
    return is_valid;
}

bool validate_path(const SearchInputData *input, 
                   const uint16_t    *city_sequence_order,
                         uint16_t     city_in_route) {
    return input != NULL && city_sequence_order != NULL && search_input_status(input) == SEARCH_OK
           && is_path_valid(input, city_sequence_order, city_in_route);
}

/* перестановка сохраняет набор вершин, достаточно проверить дуги */
long double sum_path_distance(const SearchInputData *input, const uint16_t *city_sequence_order) {
    bool          is_valid = input != NULL && input->distance_matrix != NULL && city_sequence_order != NULL;
    long double   distance = 0.0L;
    const double *row;
    uint16_t      index;


    for (index = 1; is_valid && index < input->count_selected_cities; index++) {
        row      = input->distance_matrix[city_sequence_order[index - 1]];
        is_valid = row != NULL && row[city_sequence_order[index]] >= 0.0;
        if (is_valid) {
            distance += row[city_sequence_order[index]];
        }
    }
    if (!is_valid) {
        distance = -1.0L;
    }
    return distance;
}

bool get_path_distance(const SearchInputData *input, const uint16_t *city_sequence_order,
                       uint16_t city_in_route, double *distance) {
    bool is_valid = distance != NULL && validate_path(input, city_sequence_order, city_in_route);

    if (is_valid) {
        *distance = (double)sum_path_distance(input, city_sequence_order);
        is_valid = isfinite(*distance) && *distance >= 0.0;
    }
    return is_valid;
}

SearchStatus validate_result(const SearchInputData *input, const SearchResult *result) {
    double       computed_distance;
    SearchStatus status = SEARCH_ERR_ARGUMENT;

    if (input != NULL && result != NULL) {
        status = result->status;
    }
    if (status == SEARCH_OK
        && (!get_path_distance(input, result->city_sequence_order, result->city_in_route,
                               &computed_distance)
            || !isfinite(result->total_distance)
            || computed_distance != result->total_distance)) {
        status = SEARCH_ERR_INVALID_RESULT;
    }
    return status;
}

bool free_search_result(SearchResult *result) {
    if (result != NULL) {
        free(result->city_sequence_order);
        result->city_sequence_order = NULL;
        result->city_in_route       = 0;
    }
    return result != NULL;
}

const char *search_status_name(SearchStatus status) {
    const char *name;

    switch (status) {
    case SEARCH_OK:
        name = "успешно";
        break;
    case SEARCH_ERR_ARGUMENT:
        name = "некорректные аргументы";
        break;
    case SEARCH_ERR_MEMORY:
        name = "недостаточно памяти";
        break;
    case SEARCH_ERR_SIZE:
        name = "размер задачи превышает предел";
        break;
    case SEARCH_ERR_NO_PATH:
        name = "гамильтонова пути нет";
        break;
    case SEARCH_ERR_NO_SOLUTION:
        name = "жадный алгоритм не смог построить начальный путь";
        break;
    case SEARCH_ERR_INVALID_RESULT:
        name = "некорректный маршрут или его длина";
        break;
    default:
        name = "неизвестный код";
        break;
    }
    return name;
}
