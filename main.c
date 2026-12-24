#include <stdio.h>
#include "console.h"

#define CITIES_PER_LINE 8

static SearchStatus show_path(SearchMethod       method,
                              const SearchInputData *input,
                              const char *const *city_names) {
    SearchResult result   = {.status = SEARCH_ERR_ARGUMENT};
    SearchStatus status;
    uint16_t     index;
    bool         is_valid = method != NULL && input != NULL && city_names != NULL;

    for (index = 0; is_valid && index < input->count_selected_cities; index++) {
        is_valid = city_names[index] != NULL;
    }
    if (is_valid) {
        result = method(input);
    }
    status = validate_result(input, &result);
    if (status != SEARCH_OK) {
        printf(" | %s\n", search_status_name(status));
    } else {
        printf(" | успешно | ");
        if (!print_distance(result.total_distance)) {
            status = SEARCH_ERR_ARGUMENT;
        }
    }
    if (status == SEARCH_OK) {
        printf("\n  маршрут: ");
        for (index = 0; index < result.city_in_route; index++) {
            if (index > 0) {
                printf("%s", index % CITIES_PER_LINE == 0 ? "\n        -> " : " -> ");
            }
            printf("%s", city_names[result.city_sequence_order[index]]);
        }
        printf("\n  проверка: корректный путь, стоимость совпадает\n");
    }
    free_search_result(&result);
    return status;
}

int main(int argc, char *argv[]) {
    return run_console(argc, argv, show_path);
}
