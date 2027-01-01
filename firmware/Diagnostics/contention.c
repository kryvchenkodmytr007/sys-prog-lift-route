// python3 tools/contention.py prepares this file from the unmodified product.
// 0 cached reply by logbook, 1 mutex, 2 blocking write, 3 sleeping server.
#if !defined(STRATEGY) || STRATEGY<0 || STRATEGY>3
#error Define STRATEGY in the range 0..3
#endif
#include "../build/comparison.h"
