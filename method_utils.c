#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "search_internal.h"

static bool valid_row(const double *row, uint16_t index, uint16_t city_count) {
    uint16_t column;
    double   value;
    bool     is_valid = row != NULL;

    for (column = 0; column < city_count && is_valid; column++) {
        value    = row[column];
        is_valid = isfinite(value) && value <= SEARCH_MAX_DISTANCE(city_count)
                   && (value >= 0.0 || value == -1.0) && (index != column || value == 0.0);
    }
    return is_valid;
}

SearchStatus search_input_status(const SearchInputData *input) {
    SearchStatus status = SEARCH_OK;
    uint16_t     row;

    if (input == NULL || input->distance_matrix == NULL || input->count_selected_cities < 2) {
        status = SEARCH_ERR_ARGUMENT;
    } else {
        for (row = 0; row < input->count_selected_cities && status == SEARCH_OK; row++) {
            if (!valid_row(input->distance_matrix[row], row, input->count_selected_cities)) {
                status = SEARCH_ERR_ARGUMENT;
            }
        }
    }
    return status;
}

static uint16_t nearest_city(const double *row, const bool *visited, uint16_t city_count) {
    uint16_t next = NO_CITY;
    uint16_t city;

    if (row != NULL && visited != NULL) {
        for (city = 0; city < city_count; city++) {
            if (!visited[city] && row[city] >= 0.0
                && (next == NO_CITY || row[city] < row[next])) {
                next = city;
            }
        }
    }
    return next;
}

/* отрицательная длина означает тупик для выбранного старта */
static long double build_greedy_path(const SearchInputData *input, uint16_t start,
                                     uint16_t *city_sequence_order, bool *visited) {
    uint16_t    position, next;
    uint16_t    city     = start;
    long double distance = -1.0L;

    if (input != NULL && input->distance_matrix != NULL && city_sequence_order != NULL && visited != NULL) {
        memset(visited, 0, (size_t)input->count_selected_cities * sizeof(*visited));
        visited[city]          = true;
        city_sequence_order[0] = city;
        distance               = 0.0;
        for (position = 1; position < input->count_selected_cities && distance >= 0.0; position++) {
            next = nearest_city(input->distance_matrix[city], visited, input->count_selected_cities);
            if (next == NO_CITY) {
                distance = -1.0;
            } else {
                distance += input->distance_matrix[city][next];
                visited[next]                 = true;
                city_sequence_order[position] = next;
                city                          = next;
            }
        }
    }
    return distance;
}

SearchResult search_greedy(const SearchInputData *input) {
    SearchResult result              = {0};
    uint16_t    *city_sequence_order = NULL;
    bool        *visited             = NULL;
    long double  best_distance       = DBL_MAX;
    long double  distance;
    uint16_t     start;


    result.status = search_input_status(input);
    if (input != NULL && result.status == SEARCH_OK) {
        city_sequence_order        = calloc(input->count_selected_cities, sizeof(*city_sequence_order));
        visited                    = calloc(input->count_selected_cities, sizeof(*visited));
        result.city_sequence_order = calloc(input->count_selected_cities, sizeof(*result.city_sequence_order));
        if (city_sequence_order == NULL || visited == NULL || result.city_sequence_order == NULL) {
            result.status = SEARCH_ERR_MEMORY;
        }
    }
    for (start = 0; result.status == SEARCH_OK && start < input->count_selected_cities; start++) {
        distance = build_greedy_path(input, start, city_sequence_order, visited);
        if (distance >= 0.0 && distance < best_distance) {
            memcpy(result.city_sequence_order, city_sequence_order,
                   (size_t)input->count_selected_cities * sizeof(*city_sequence_order));
            result.city_in_route = input->count_selected_cities;
            best_distance        = distance;
        }
    }
    free(visited);
    free(city_sequence_order);
    if (result.status == SEARCH_OK && result.city_in_route == 0) {
        result.status = SEARCH_ERR_NO_SOLUTION;
    }
    if (result.status != SEARCH_OK) {
        free_search_result(&result);
    } else {
        result.total_distance = (double)best_distance;
    }
    return result;
}

/* переворот меняет направление всех дуг внутри участка */
bool reverse_segment(uint16_t *city_sequence_order, uint16_t left, uint16_t right) {
    uint16_t temp_city;

    while (city_sequence_order != NULL && left < right) {
        temp_city                  = city_sequence_order[left];
        city_sequence_order[left]  = city_sequence_order[right];
        city_sequence_order[right] = temp_city;
        left++;
        right--;
    }
    return city_sequence_order != NULL;
}

static bool try_segment_reversals(const SearchInputData *input, SearchResult *best, uint16_t left) {
    double   distance;
    uint16_t right;
    bool     improved = false;

    if (input != NULL && best != NULL && best->city_sequence_order != NULL) {
        for (right = left + 1; right < best->city_in_route; right++) {
            reverse_segment(best->city_sequence_order, left, right);
            distance = (double)sum_path_distance(input, best->city_sequence_order);
            if (distance >= 0.0 && distance < best->total_distance) {
                best->total_distance = distance;
                improved             = true;
            } else {
                reverse_segment(best->city_sequence_order, left, right);
            }
        }
    }
    return improved;
}

bool improve_path(const SearchInputData *input, SearchResult *best) {
    uint16_t left;
    bool     improved;

    improved = best != NULL && best->status == SEARCH_OK;
    if (improved && !is_path_valid(input, best->city_sequence_order, best->city_in_route)) {
        best->status = SEARCH_ERR_INVALID_RESULT;
        improved     = false;
    }
    while (improved && best->total_distance > 0.0) {
        improved = false;
        for (left = 0; left + 1 < best->city_in_route; left++) {
            if (try_segment_reversals(input, best, left)) {
                improved = true;
            }
        }
    }
    return best != NULL && best->status == SEARCH_OK;
}

bool free_search_context(SearchContext *context) {
    if (context != NULL) {
        free(context->current_city_sequence_order);
        free(context->best_city_sequence_order);
        *context = (SearchContext){0};
    }
    return context != NULL;
}

/* начальная оценка для ускорения поиска */
SearchStatus prepare_search(SearchContext *context, const SearchInputData *input) {
    SearchResult initial_result;
    uint16_t     city_count;
    SearchStatus status = SEARCH_ERR_ARGUMENT;

    if (context != NULL && input != NULL && input->distance_matrix != NULL) {
        *context = (SearchContext){.input = input, .best_distance = DBL_MAX};

        initial_result = search_greedy(input);
        if (initial_result.status == SEARCH_OK) {
            improve_path(input, &initial_result);
        }
        status = initial_result.status;
        if (status == SEARCH_OK || status == SEARCH_ERR_NO_SOLUTION) {
            city_count = input->count_selected_cities;

            context->current_city_sequence_order =
                calloc(city_count, sizeof(*context->current_city_sequence_order));
            context->best_city_sequence_order = initial_result.city_sequence_order;
            if (initial_result.city_sequence_order != NULL) {
                /* для отсечения ветвей нужна сумма без округления */
                context->best_distance = sum_path_distance(input, initial_result.city_sequence_order);
            } else {
                context->best_city_sequence_order =
                    calloc(city_count, sizeof(*context->best_city_sequence_order));
            }
            status = SEARCH_OK;
            if (context->current_city_sequence_order == NULL
                || context->best_city_sequence_order == NULL) {
                free_search_context(context);
                status = SEARCH_ERR_MEMORY;
            }
        } else {
            free_search_result(&initial_result);
        }
    }
    return status;
}

SearchResult finish_search(SearchContext *context) {
    SearchResult result = {.status = SEARCH_ERR_ARGUMENT};

    if (context != NULL && context->input != NULL && context->best_city_sequence_order != NULL) {
        if (context->best_distance == DBL_MAX) {
            result.status = SEARCH_ERR_NO_PATH;
        } else {
            result.city_sequence_order        = context->best_city_sequence_order;
            context->best_city_sequence_order = NULL;
            result.city_in_route              = context->input->count_selected_cities;
            result.total_distance             = (double)context->best_distance;
            result.status                     = SEARCH_OK;
        }
    }
    free_search_context(context);
    return result;
}
