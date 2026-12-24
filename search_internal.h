#ifndef SEARCH_INTERNAL_H
#define SEARCH_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include "search_api.h"

/* допустимые индексы всегда меньше числа городов */
#define NO_CITY UINT16_MAX

/* состояние одного запуска поиска с возвратом или метода ветвей и границ */
typedef struct {
    const SearchInputData *input;
    uint16_t              *current_city_sequence_order;
    uint16_t              *best_city_sequence_order;
    long double            best_distance;
} SearchContext;

SearchStatus search_input_status(const SearchInputData *input);
SearchResult search_greedy      (const SearchInputData *input);

bool         is_path_valid      (const SearchInputData *input, const uint16_t *city_sequence_order,
                                                                 uint16_t  city_in_route);
long double  sum_path_distance  (const SearchInputData *input, const uint16_t *city_sequence_order);
bool         reverse_segment    (uint16_t *city_sequence_order, uint16_t left, uint16_t right);
bool         improve_path       (const SearchInputData *input, SearchResult *best);

SearchStatus prepare_search     (SearchContext *context, const SearchInputData *input);
bool         free_search_context(SearchContext *context);
SearchResult finish_search      (SearchContext *context);

#endif
