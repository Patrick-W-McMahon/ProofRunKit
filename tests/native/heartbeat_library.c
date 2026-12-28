/* Native fixture for tests/js/self/native_owner_test.js.in. Write a heartbeat about ten times per second,
 * with a 20-second monotonic elapsed deadline and a finite iteration cap as a fallback. Clock, sleep, or
 * file errors end the fixture instead of spinning. Normal scheduling and file I/O may delay completion. */
#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS /* fopen is fine in a test fixture. */
#endif
#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <time.h>
#endif

#include "proofrunkit/prk_group.h"

static int monotonic_seconds(double* seconds) {
#if defined(_WIN32)
    LARGE_INTEGER frequency;
    LARGE_INTEGER count;
    if (!QueryPerformanceFrequency(&frequency) || frequency.QuadPart <= 0 ||
        !QueryPerformanceCounter(&count) || count.QuadPart < 0) {
        return 0;
    }
    *seconds = (double)count.QuadPart / (double)frequency.QuadPart;
#else
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0 || now.tv_sec < 0 ||
        now.tv_nsec < 0 || now.tv_nsec >= 1000000000L) {
        return 0;
    }
    *seconds = (double)now.tv_sec + (double)now.tv_nsec / 1000000000.0;
#endif
    return 1;
}

static int sleep_ms(unsigned int milliseconds) {
#if defined(_WIN32)
    Sleep((DWORD)milliseconds);
    return 1;
#else
    const struct timespec delay = {0, (long)milliseconds * 1000000L};
    return nanosleep(&delay, NULL) == 0;
#endif
}

static int beat_for_20_seconds(void) {
    double start;
    double previous;
    if (!monotonic_seconds(&start)) {
        return -1;
    }
    previous = start;
    for (int beat = 0; beat < 200; ++beat) {
        double now;
        double remaining;
        unsigned int delay_ms;
        FILE* file;
        int wrote;
        int closed;
        if (!monotonic_seconds(&now) || now < previous) {
            return -1;
        }
        if (now - start >= 20.0) {
            return 0;
        }
        previous = now;
        file = fopen("beat.txt", "a");
        if (file == NULL) {
            return -1;
        }
        wrote = fputs(".", file);
        closed = fclose(file);
        if (wrote == EOF || closed != 0) {
            return -1;
        }
        if (!monotonic_seconds(&now) || now < previous) {
            return -1;
        }
        previous = now;
        remaining = 20.0 - (now - start);
        if (remaining <= 0.0) {
            return 0;
        }
        delay_ms = remaining >= 0.1 ? 100U : (unsigned int)(remaining * 1000.0);
        if (delay_ms == 0U) {
            return 0;
        }
        if (!sleep_ms(delay_ms)) {
            return -1;
        }
    }
    return 0;
}

PRK_GROUP_C_LINKAGE PRK_GROUP_VISIBLE int32_t heartbeat(void);
PRK_GROUP_C_LINKAGE PRK_GROUP_VISIBLE int32_t heartbeat(void) {
    return beat_for_20_seconds();
}

PRK_GROUP_TEST(beats) {
    const int status = beat_for_20_seconds();
    PRK_GROUP_EXPECT(prk_group_context != NULL);
    PRK_GROUP_EXPECT(status == 0);
}

static const PrkGroupCase heartbeat_cases[] = {PRK_GROUP_CASE("beats", beats)};
PRK_GROUP_EXPORT(heartbeat_group, heartbeat_cases)
