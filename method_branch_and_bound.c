#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include "search_internal.h"

typedef struct {
    SearchContext search;
    bool         *visited;
    double       *tree_distance;
} BranchContext;

/* при равных расстояниях сохраняем порядок номеров городов */
static bool sort_neighbors(const double *row, uint16_t *order, uint16_t city_count, uint16_t city) {
    uint16_t next;
    uint16_t position;
    uint16_t degree = 0;

    for (next = 0; row != NULL && order != NULL && next < city_count; next++) {
        if (next != city && row[next] >= 0.0) {
            position = degree;
            while (position > 0 && row[order[position - 1]] > row[next]) {
                order[position] = order[position - 1];
                position--;
            }
            order[position] = next;
            degree++;
        }
    }
    if (order != NULL && degree < city_count) {
        /* сам город исключён, поэтому для признака конца всегда есть место */
        order[degree] = NO_CITY;
    }
    return row != NULL && order != NULL;
}

static uint16_t *build_neighbors(const SearchInputData *input) {
    uint16_t *order      = NULL;
    size_t    city_count = 0;
    uint16_t  city;

    if (input != NULL && input->distance_matrix != NULL && input->count_selected_cities > 1) {
        city_count = (size_t)input->count_selected_cities;
        if (city_count <= SIZE_MAX / sizeof(*order) / city_count) {
            order = malloc(city_count * city_count * sizeof(*order));
        }
    }
    for (city = 0; order != NULL && city < input->count_selected_cities; city++) {
        sort_neighbors(input->distance_matrix[city], order + (size_t)city * city_count,
                       input->count_selected_cities, city);
    }
    return order;
}

/* для оценки берём более дешёвое из доступных направлений */
static double min_edge_distance(const SearchInputData *input, uint16_t from, uint16_t to) {
    double distance = DBL_MAX;
    double reverse_distance;

    if (input != NULL && input->distance_matrix != NULL
        && input->distance_matrix[from] != NULL && input->distance_matrix[to] != NULL) {
        distance         = input->distance_matrix[from][to];
        reverse_distance = input->distance_matrix[to][from];
        if (reverse_distance >= 0.0 && (distance < 0.0 || reverse_distance < distance)) {
            distance = reverse_distance;
        }
    }
    if (distance < 0.0) {
        distance = DBL_MAX;
    }
    return distance;
}

/* обновляем расстояния до дерева и выбираем ближайший к нему город */
static uint16_t nearest_to_tree(BranchContext *context, uint16_t city) {
    uint16_t next       = NO_CITY;
    uint16_t city_count = 0;
    uint16_t index;
    double   minimum    = DBL_MAX;
    double   distance;

    if (context != NULL && context->search.input != NULL && context->tree_distance != NULL) {
        context->tree_distance[city] = -1.0;
        city_count                   = context->search.input->count_selected_cities;
    }
    for (index = 0; index < city_count; index++) {
        if (context->tree_distance[index] >= 0.0) {
            distance = min_edge_distance(context->search.input, city, index);
            if (distance < context->tree_distance[index]) {
                context->tree_distance[index] = distance;
            }
            if (context->tree_distance[index] < minimum) {
                minimum = context->tree_distance[index];
                next    = index;
            }
        }
    }
    return next;
}

/* любой путь через оставшиеся города не короче их минимального остовного дерева */
static long double tree_lower_bound(BranchContext *context, uint16_t depth,
                                    uint16_t city, long double distance) {
    uint16_t index;
    uint16_t remaining_count = 0;

    if (context != NULL && context->search.input != NULL
        && depth < context->search.input->count_selected_cities
        && context->visited != NULL && context->tree_distance != NULL) {
        remaining_count = (uint16_t)(context->search.input->count_selected_cities - depth - 1);
        for (index = 0; index < context->search.input->count_selected_cities; index++) {
            context->tree_distance[index] = context->visited[index] ? -1.0 : DBL_MAX;
        }
    } else {
        city = NO_CITY;
    }
    while (remaining_count > 0 && city != NO_CITY && distance < context->search.best_distance) {
        city = nearest_to_tree(context, city);
        if (city != NO_CITY) {
            distance += context->tree_distance[city];
        }
        remaining_count--;
    }
    if (city == NO_CITY) {
        distance = DBL_MAX;
    }
    return distance;
}

/* полный путь сохраняем, только если он короче предыдущего */
static bool can_expand(SearchContext *search, uint16_t depth, long double distance) {
    bool expand = search != NULL && search->input != NULL && search->input->distance_matrix != NULL
                  && search->current_city_sequence_order != NULL
                  && search->best_city_sequence_order != NULL
                  && distance < search->best_distance;

    if (expand && depth == search->input->count_selected_cities) {
        search->best_distance = distance;
        memcpy(search->best_city_sequence_order, search->current_city_sequence_order,
               (size_t)depth * sizeof(*search->best_city_sequence_order));
        expand = false;
    }
    return expand;
}

static bool explore_branch(BranchContext *context, const uint16_t *neighbors, uint16_t depth,
                           uint16_t       city,    long double     distance) {
    const double   *row      = NULL;
    const uint16_t *order    = NULL;
    long double     bound    = DBL_MAX;
    uint16_t        index    = 0;
    uint16_t        next;
    bool            is_valid = context                != NULL &&
                               neighbors              != NULL &&
                               context->visited       != NULL &&
                               context->tree_distance != NULL;

    if (is_valid && can_expand(&context->search, depth, distance)) {
        row   = context->search.input->distance_matrix[city];
        order = neighbors + (size_t)city * (size_t)context->search.input->count_selected_cities;
        while (order[index] != NO_CITY && context->visited[order[index]]) {
            index++;
        }
    }
    if (row != NULL && order != NULL && order[index] != NO_CITY) {
        next  = order[index];
        bound = tree_lower_bound(context, depth, next, distance);
    }
    /* если эта дуга слишком длинная, более дорогие тоже не улучшат рекорд */
    while (row != NULL && order != NULL && order[index] != NO_CITY
           && bound + row[order[index]] < context->search.best_distance) {
        next = order[index++];
        if (!context->visited[next]) {
            context->visited[next]                             = true;
            context->search.current_city_sequence_order[depth] = next;
            explore_branch(context, neighbors, depth + 1, next, distance + row[next]);
            context->visited[next] = false;
        }
    }
    return is_valid;
}

SearchResult method_branch_and_bound(const SearchInputData *input) {
    BranchContext context   = {0};
    SearchResult  result    = {0};
    uint16_t     *neighbors = NULL;
    uint16_t      city;

    result.status = prepare_search(&context.search, input);
    if (input != NULL && result.status == SEARCH_OK) {
        neighbors             = build_neighbors(input);
        context.visited       = calloc(input->count_selected_cities, sizeof(*context.visited));
        context.tree_distance = calloc(input->count_selected_cities, sizeof(*context.tree_distance));
        if (neighbors == NULL || context.visited == NULL || context.tree_distance == NULL) {
            free_search_context(&context.search);
            result.status = SEARCH_ERR_MEMORY;
        }
    }
    if (result.status == SEARCH_OK) {
        for (city = 0; city < input->count_selected_cities; city++) {
            context.visited[city]                         = true;
            context.search.current_city_sequence_order[0] = city;
            explore_branch(&context, neighbors, 1, city, 0.0);
            context.visited[city] = false;
        }
        result = finish_search(&context.search);
    }
    free(context.tree_distance);
    free(context.visited);
    free(neighbors);
    return result;
}
