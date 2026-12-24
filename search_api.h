#ifndef SEARCH_API_H
#define SEARCH_API_H

#include <float.h>
#include <stdbool.h>
#include <stdint.h>

/* запас при сложении весов всех дуг и вычислении оценок */
#define SEARCH_MAX_DISTANCE(city_count) (DBL_MAX / (2.0 * (city_count) * (city_count)))

/* ограничение числа перестановок при поиске с возвратом */
#define SEARCH_BACKTRACKING_MAX_CITIES 12

/* коды завершения работы */
typedef int8_t SearchStatus;

#define SEARCH_OK                  0
#define SEARCH_ERR_ARGUMENT       -1
#define SEARCH_ERR_MEMORY         -2
#define SEARCH_ERR_SIZE           -3
#define SEARCH_ERR_NO_PATH        -4
#define SEARCH_ERR_NO_SOLUTION    -5
#define SEARCH_ERR_INVALID_RESULT -6

/* ориентированный граф выбранных городов
    count_selected_cities; число выбранных городов [2;65535]
    distance_matrix;       матрица расстояний в километрах 
        {0}       = путь из города i в город i
        {-1}      = нет пути 
        {|число|} = путь есть 
*/
typedef struct {
    uint16_t             count_selected_cities; 
    const double *const *distance_matrix;       
} SearchInputData;

typedef struct {
    uint16_t    *city_sequence_order; // индексы городов в порядке посещения
    double       total_distance;      // длина маршрута в километрах
    uint16_t     city_in_route;       // число городов в маршруте
    SearchStatus status;              // код завершения
} SearchResult;

SearchResult method_backtracking      (const SearchInputData *input);
SearchResult method_branch_and_bound  (const SearchInputData *input);
SearchResult method_combined_annealing(const SearchInputData *input);

SearchStatus validate_result(const SearchInputData *input, const SearchResult *result);
bool validate_path          (const SearchInputData *input, const uint16_t *city_sequence_order,
                                                             uint16_t  city_in_route);
bool get_path_distance      (const SearchInputData *input, const uint16_t *city_sequence_order,
                             uint16_t city_in_route, double *distance);

/* освобождение памяти */
bool        free_search_result(SearchResult *result);
const char *search_status_name(SearchStatus status);

#endif
