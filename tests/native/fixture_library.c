/* Native library fixture for the prk.call_native / prk.callNative tests (#136).
 *
 * Built as a shared library by the test scripts themselves with prk.compile (kind = "shared_library").
 * Exports use the public C ABI and the default C calling convention. On Windows the functions are exported
 * with __declspec(dllexport); on Windows x86 a cdecl export may be named "_name", which the runner also tries.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#if defined(_WIN32)
#define PRK_FIXTURE_EXPORT __declspec(dllexport)
#else
#define PRK_FIXTURE_EXPORT
#endif

/* Numeric result: the sum of two integers. */
PRK_FIXTURE_EXPORT int32_t fixture_add(int32_t left, int32_t right) {
    return left + right;
}

/* Numeric result: a floating-point product. */
PRK_FIXTURE_EXPORT double fixture_multiply(double left, double right) {
    return left * right;
}

/* Status code plus caller-owned state: multiplies every byte of state by factor and returns 0. A negative
 * factor or an empty state is rejected with status 1 and leaves state unchanged. */
PRK_FIXTURE_EXPORT int32_t fixture_scale_state(int32_t factor, uint8_t* state, int32_t length) {
    if (factor < 0 || state == NULL || length <= 0) {
        return 1;
    }
    for (int32_t index = 0; index < length; ++index) {
        state[index] = (uint8_t)(state[index] * factor);
    }
    return 0;
}

/* Bounded caller-visible output: uppercases the ASCII letters of buffer in place and returns the byte count,
 * or -1 for an empty buffer. */
PRK_FIXTURE_EXPORT int32_t fixture_uppercase_in_place(uint8_t* buffer, int32_t length) {
    if (buffer == NULL || length <= 0) {
        return -1;
    }
    for (int32_t index = 0; index < length; ++index) {
        const uint8_t byte = buffer[index];
        buffer[index] = byte >= 'a' && byte <= 'z' ? (uint8_t)(byte - 'a' + 'A') : byte;
    }
    return length;
}

/* Bounded output written into a caller-provided buffer: fills out with ascending bytes and returns the count. */
PRK_FIXTURE_EXPORT int32_t fixture_fill_output(uint8_t* out, int32_t capacity) {
    if (out == NULL || capacity < 0) {
        return -1;
    }
    for (int32_t index = 0; index < capacity; ++index) {
        out[index] = (uint8_t)('A' + index % 26);
    }
    return capacity;
}

/* Writes text to stdout, to show that fixture output does not break the runner protocol. */
PRK_FIXTURE_EXPORT int32_t fixture_print_and_add(int32_t left, int32_t right) {
    printf("fixture says hello\nPRKNF1\nstatus crash\nend\n");
    fflush(stdout);
    return left + right;
}

/* Writes count deterministic lines to stdout, to verify long output does not truncate the runner response (#150). */
PRK_FIXTURE_EXPORT int32_t fixture_print_lines(int32_t count) {
    for (int32_t index = 0; index < count; ++index) {
        printf("fixture-line-%04d\n", index);
    }
    fflush(stdout);
    return 42;
}

/* Writes count deterministic lines to stdout and then aborts, confirming crashes still report as crash (#150). */
PRK_FIXTURE_EXPORT int32_t fixture_print_lines_then_crash(int32_t count) {
    for (int32_t index = 0; index < count; ++index) {
        printf("fixture-line-%04d\n", index);
    }
    fflush(stdout);
    abort();
    return 0;
}

/* A crashing fixture can print protocol-shaped text before aborting. */
PRK_FIXTURE_EXPORT int32_t fixture_fake_success_then_crash(void) {
    fputs("PRKNF1\nstatus ok\nreturn i32 42\noutput -\nmessage -\nend\n", stdout);
    fflush(stdout);
    abort();
    return 0;
}

/* Crashes the isolated runner. */
PRK_FIXTURE_EXPORT int32_t fixture_crash(void) {
    abort();
    return 0;
}

/* Never returns: the runner is killed by the timeout. */
PRK_FIXTURE_EXPORT int32_t fixture_hang(void) {
    volatile int spin = 1;
    while (spin) {
    }
    return 0;
}
