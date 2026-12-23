/* Sample library for the C/C++ workflow tests (#55). Both macros must come from the command line. */
#include "tally.h"

#ifndef TALLY_SCALE
#error "TALLY_SCALE must come from the defines option"
#endif
#ifndef TALLY_OFFSET
#error "TALLY_OFFSET must come from the flags option"
#endif

int tally_total(const int* values, int count) {
    int sum = 0;
    for (int index = 0; index < count; ++index) {
        sum += values[index];
    }
    return sum * TALLY_SCALE + TALLY_OFFSET;
}
