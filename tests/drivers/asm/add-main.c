/* SPDX-License-Identifier: Apache-2.0 */
#include <stdio.h>

int prk_add_numbers(int first, int second);

int main(void) {
    const int sum = prk_add_numbers(2, 3);
    printf("assembly sum: %d\n", sum);
    return sum == 5 ? 0 : 1;
}
