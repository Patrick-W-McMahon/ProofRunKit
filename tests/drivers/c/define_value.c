#include <stdio.h>

#ifndef PRK_TEST_VALUE
#error PRK_TEST_VALUE must be provided by the compiler driver
#endif

#if PRK_TEST_VALUE != 37
#error PRK_TEST_VALUE has the wrong value
#endif

int main(void) {
    (void)printf("define value = %d\n", PRK_TEST_VALUE);
    return 0;
}
