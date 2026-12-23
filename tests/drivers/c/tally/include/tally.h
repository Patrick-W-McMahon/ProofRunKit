/* Sample library header for the C/C++ workflow tests (#55), usable from C and C++. */
#ifndef PRK_SAMPLE_TALLY_H
#define PRK_SAMPLE_TALLY_H

#ifdef __cplusplus
extern "C" {
#endif

/* Returns the sum of the values times TALLY_SCALE plus TALLY_OFFSET. */
int tally_total(const int* values, int count);

#ifdef __cplusplus
}
#endif

#endif
