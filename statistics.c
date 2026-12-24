#include <stdio.h>
#include <time.h>
#include "console.h"

#define RUNS 5

_Static_assert(RUNS > 0 && RUNS <= UINT8_MAX, "число запусков должно помещаться в один байт");

static double current_time(void) {
    struct timespec now;
    double          seconds = -1.0;
    bool            success;

#ifdef CLOCK_MONOTONIC
    success = clock_gettime(CLOCK_MONOTONIC, &now) == 0;
#else
    success = timespec_get(&now, TIME_UTC) == TIME_UTC;
#endif
    if (success) {
        seconds = (double)now.tv_sec + (double)now.tv_nsec / 1e9;
    }
    return seconds;
}

static SearchStatus measure_time(SearchMethod       method,
                                 const SearchInputData *input,
                                 const char *const *city_names) {
    SearchResult result;
    double       times[RUNS];
    double       start;
    double       elapsed;
    double       distance = 0.0;
    SearchStatus status;
    uint8_t      run;
    uint8_t      position;

    (void)city_names;
    status = method != NULL && input != NULL ? SEARCH_OK : SEARCH_ERR_ARGUMENT;
    for (run = 0; run < RUNS && status == SEARCH_OK; run++) {
        start   = current_time();
        result  = method(input);
        elapsed = current_time() - start;
        status  = validate_result(input, &result);
        if (status != SEARCH_OK) {
            printf(" | %s\n", search_status_name(status));
        } else if (start < 0.0 || elapsed < 0.0) {
            printf(" | время недоступно\n");
            status = SEARCH_ERR_ARGUMENT;
        } else if (run > 0 && distance != result.total_distance) {
            printf(" | длины маршрутов при повторных запусках различаются\n");
            status = SEARCH_ERR_ARGUMENT;
        }
        if (status == SEARCH_OK) {
            distance = result.total_distance;
            /* вставляем очередное время в упорядоченный ряд */
            position = run;
            while (position > 0 && times[position - 1] > elapsed) {
                times[position] = times[position - 1];
                position--;
            }
            times[position] = elapsed;
        }
        free_search_result(&result);
    }
    if (status == SEARCH_OK) {
        printf(" | ");
        if (print_distance(distance)) {
            printf(" | %.4f мс\n", times[RUNS / 2] * 1000.0);
        } else {
            status = SEARCH_ERR_ARGUMENT;
        }
    }
    return status;
}

int main(int argc, char *argv[]) {
    printf("статистика поиска: длина пути и медиана времени за %d запусков\n", RUNS);
    return run_console(argc, argv, measure_time);
}
