#ifndef CONSOLE_H
#define CONSOLE_H

#include "search_api.h"

typedef SearchResult (*SearchMethod)(const SearchInputData *input);

/* для каждой программы задаётся один обработчик */
typedef SearchStatus (*RunMethod)(SearchMethod method, const SearchInputData *input,
                                  const char *const *city_names);

bool print_distance(double distance);
int  run_console   (int argc, char *argv[], RunMethod run_method);

#endif
