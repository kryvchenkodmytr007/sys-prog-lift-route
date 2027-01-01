// python3 tools/contention.py prepares this file from the unmodified product.
// 0 cached reply by logbook, 1 mutex, 2 blocking write, 3 sleeping server,
// 4 mutex and synchronous card service in one dispatch.
#if !defined(STRATEGY) || STRATEGY<0 || STRATEGY>4
#error Define STRATEGY in the range 0..4
#endif
#include "../build/comparison.h"
