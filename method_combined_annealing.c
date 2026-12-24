#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "search_internal.h"

static double initial_temperature(const SearchInputData *input) {
    double   temperature = 0.0, sum = 0.0;
    uint32_t edge_count  = 0;
    uint16_t city_count  = 0;
    uint16_t row, column;
   
    if (input != NULL && input->distance_matrix != NULL) {
        city_count = input->count_selected_cities;
    }
    for (row = 0; row < city_count && input->distance_matrix[row] != NULL; row++) {
        for (column = 0; column < city_count; column++) {
            if (row != column && input->distance_matrix[row][column] >= 0.0) {
                sum += input->distance_matrix[row][column];
                edge_count++;
            }
        }
    }
    if (edge_count > 0) {
        temperature = 0.5 * (sum / (double)edge_count);
    }
    return temperature;
}

static uint16_t next_random(uint32_t *random_state, uint16_t range) {
    uint32_t value = 0;

    if (random_state != NULL && range > 0) {
        *random_state = *random_state * 1103515245u + 12345u;
        value = range <= 32768u ? (*random_state >> 16) & 0x7fffu : *random_state >> 1;
        value %= range;
    }
    return (uint16_t)value;
}

static bool accept_path(double candidate_distance, double current_distance,
                        double temperature, double random_value) {
    bool accept = candidate_distance >= 0.0 && candidate_distance <= current_distance;

    if (candidate_distance > current_distance && temperature > 0.0) {
        accept = random_value < exp(-(candidate_distance - current_distance) / temperature);
    }
    return accept;
}

/* лучший путь хранится отдельно от временно ухудшенного */
static bool simulated_annealing(const SearchInputData *input, SearchResult *best) {
    uint32_t  random_state = 42u;
    uint16_t *city_sequence_order = NULL, city_count = 0;
    uint16_t  iteration, first, second, left, right;
    double    current_distance = 0.0, temperature = 0.0;
    double    candidate_distance, random_value;
    size_t    city_sequence_bytes = 0;
    bool      success;

    if (input != NULL && input->distance_matrix != NULL && best != NULL
        && best->city_sequence_order != NULL && best->city_in_route == input->count_selected_cities
        && best->city_in_route > 2) {
        city_count          = best->city_in_route;
        city_sequence_order = calloc(city_count, sizeof(*city_sequence_order));
        if (city_sequence_order == NULL) {
            free_search_result(best);
            best->total_distance = 0.0;
            best->status         = SEARCH_ERR_MEMORY;
        }
    }
    if (city_sequence_order != NULL) {
        city_sequence_bytes = (size_t)city_count * sizeof(*city_sequence_order);
        memcpy(city_sequence_order, best->city_sequence_order, city_sequence_bytes);
        current_distance = best->total_distance;
        temperature      = initial_temperature(input);
    }
    for (iteration = 0;
         iteration < 15000 && temperature > 0.0 && best->total_distance > 0.0;
         iteration++) {
        first  = next_random(&random_state, city_count);
        second = next_random(&random_state, city_count);
        left   = first < second ? first : second;
        right  = first < second ? second : first;
        if (left != right) {
            reverse_segment(city_sequence_order, left, right);
            candidate_distance = (double)sum_path_distance(input, city_sequence_order);
            random_value       = next_random(&random_state, 32768u) / 32768.0;
            if (!accept_path(candidate_distance, current_distance, temperature, random_value)) {
                reverse_segment(city_sequence_order, left, right);
            } else {
                current_distance = candidate_distance;
            }
            if (current_distance < best->total_distance) {
                best->total_distance = current_distance;
                memcpy(best->city_sequence_order, city_sequence_order, city_sequence_bytes);
            }
        }
        temperature *= 0.9995;
    }
    free(city_sequence_order);
    success = best != NULL && best->city_sequence_order != NULL && best->status == SEARCH_OK;
    return success;
}

SearchResult method_combined_annealing(const SearchInputData *input) {
    SearchResult best = search_greedy(input);

    improve_path(input, &best);
    if (best.status == SEARCH_OK && best.city_in_route > 2 && best.total_distance > 0.0
        && simulated_annealing(input, &best)) {
        improve_path(input, &best);
    }
    if (best.city_sequence_order != NULL
        && !is_path_valid(input, best.city_sequence_order, best.city_in_route)) {
        free_search_result(&best);
        best.total_distance = 0.0;
        best.status         = SEARCH_ERR_INVALID_RESULT;
    }
    return best;
}
