#include <string.h>
#include "search_internal.h"

typedef struct {
    uint8_t order[SEARCH_BACKTRACKING_MAX_CITIES][SEARCH_BACKTRACKING_MAX_CITIES];
    uint8_t degree[SEARCH_BACKTRACKING_MAX_CITIES];
} NeighborTable;

_Static_assert(SEARCH_BACKTRACKING_MAX_CITIES <= 16, "недостаточно битов в маске городов");

/* при равных расстояниях сохраняем порядок номеров городов */
static bool sort_neighbors(const double *row, uint8_t *order, uint8_t degree) {
    uint8_t index;
    uint8_t city;
    uint8_t position;

    if (row != NULL && order != NULL) {
        for (index = 1; index < degree; index++) {
            city     = order[index];
            position = index;
            while (position > 0 && row[order[position - 1]] > row[city]) {
                order[position] = order[position - 1];
                position--;
            }
            order[position] = city;
        }
    }
    return row != NULL && order != NULL;
}

static bool build_neighbors(NeighborTable *table, const SearchInputData *input) {
    const double *row;
    uint8_t      *order;
    uint8_t       city;
    uint8_t       next;
    bool          success = table != NULL && input != NULL && input->distance_matrix != NULL
                            && input->count_selected_cities <= SEARCH_BACKTRACKING_MAX_CITIES;

    for (city = 0; success && city < input->count_selected_cities; city++) {
        row                 = input->distance_matrix[city];
        order               = table->order[city];
        table->degree[city] = 0;
        for (next = 0; row != NULL && next < input->count_selected_cities; next++) {
            if (next != city && row[next] >= 0.0) {
                order[table->degree[city]++] = next;
            }
        }
        success = sort_neighbors(row, order, table->degree[city]);
    }
    return success;
}

static bool backtrack(SearchContext *context, const NeighborTable *table,
                      uint8_t depth, uint8_t city, long double distance, uint16_t remaining_mask) {
    const double  *row            = NULL;
    const uint8_t *order          = NULL;
    uint8_t        neighbor_count = 0;
    bool           promising      = true;
    uint8_t        index;
    uint8_t        next;
    uint16_t       bit;
    long double    candidate_distance;

    if (context != NULL && table != NULL
        && context->input != NULL && context->input->distance_matrix != NULL
        && context->current_city_sequence_order != NULL && context->best_city_sequence_order != NULL) {
        row            = context->input->distance_matrix[city];
        order          = table->order[city];
        neighbor_count = row != NULL ? table->degree[city] : 0;
    }
    /* после первой слишком длинной дороги остальные можно не проверять */
    for (index = 0; index < neighbor_count && promising; index++) {
        next = order[index];
        bit  = (uint16_t)(1u << next);
        if (remaining_mask & bit) {
            candidate_distance                          = distance + row[next];
            context->current_city_sequence_order[depth] = next;
            if (candidate_distance >= context->best_distance) {
                promising = false;
            } else if (remaining_mask == bit) {
                context->best_distance = candidate_distance;
                memcpy(context->best_city_sequence_order, context->current_city_sequence_order,
                       (size_t)context->input->count_selected_cities * sizeof(*context->best_city_sequence_order));
                promising = false;
            } else {
                backtrack(context, table, depth + 1, next, candidate_distance,
                          remaining_mask ^ bit);
            }
        }
    }
    return row != NULL;
}

SearchResult method_backtracking(const SearchInputData *input) {
    SearchContext context;
    NeighborTable table  = {0};
    SearchResult  result = {0};
    uint16_t      all_mask;
    uint8_t       start;

    if (input == NULL || input->distance_matrix == NULL) {
        result.status = SEARCH_ERR_ARGUMENT;
    } else if (input->count_selected_cities > SEARCH_BACKTRACKING_MAX_CITIES) {
        result.status = SEARCH_ERR_SIZE;
    } else {
        result.status = prepare_search(&context, input);
    }
    if (result.status == SEARCH_OK && !build_neighbors(&table, input)) {
        free_search_context(&context);
        result.status = SEARCH_ERR_ARGUMENT;
    }
    if (result.status == SEARCH_OK) {
        all_mask = (uint16_t)((1u << input->count_selected_cities) - 1u);
        for (start = 0; start < input->count_selected_cities; start++) {
            context.current_city_sequence_order[0] = start;
            backtrack(&context, &table, 1, start, 0.0L, (uint16_t)(all_mask ^ (1u << start)));
        }
        result = finish_search(&context);
    }
    return result;
}
