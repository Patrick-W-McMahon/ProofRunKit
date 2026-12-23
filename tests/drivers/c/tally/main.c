/* Sample C program for the workflow tests (#55): exits 0 with the total, or 4 when it is over the limit. */
#include <stdio.h>
#include <stdlib.h>

#include "tally.h"
#include "tally_config.h"

int main(int argc, char** argv) {
    int values[8];
    int count = 0;
    for (int index = 1; index < argc && count < 8; ++index) {
        values[count++] = atoi(argv[index]);
    }
    const int total = tally_total(values, count);
    if (total > TALLY_LIMIT) {
        fprintf(stderr, "total %d is over %d\n", total, TALLY_LIMIT);
        return 4;
    }
    printf("total %d\n", total);
    return 0;
}
