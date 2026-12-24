#ifndef DATA_LOADER_H
#define DATA_LOADER_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint16_t city_count;
    char   **city_names;
    double **distance;
} CityGraph;

/* перед первой загрузкой граф обнуляется, при ошибке сохраняются прежние данные */
bool load_graph(CityGraph *graph, const char *cities_file, const char *matrix_file);
bool free_graph(CityGraph *graph);

#endif
