/* C++ shared-library fixture for the Lua and JavaScript native_fixture tests (#136).
 *
 * The documented C++ path is a narrow extern "C" wrapper around the same public C ABI used by
 * tests/native/fixture_library.c. These exports keep plain C names, the default C calling convention,
 * and __declspec(dllexport) on Windows, so prk.call_native / prk.callNative can call them by the
 * declared identifier. A C++ export without extern "C" is mangled and must stay missing.
 */
#include <stdint.h>

#if defined(_WIN32)
#define PRK_FIXTURE_EXPORT extern "C" __declspec(dllexport)
#else
#define PRK_FIXTURE_EXPORT extern "C"
#endif

/* Define overflow behavior for every accepted int32 input: saturate, never overflow. */
static int32_t bounded_add(int32_t left, int32_t right) {
    const int64_t sum = (int64_t)left + (int64_t)right;
    if (sum > INT32_MAX) return INT32_MAX;
    if (sum < INT32_MIN) return INT32_MIN;
    return (int32_t)sum;
}

/* Numeric result through an unmangled C++ export. */
PRK_FIXTURE_EXPORT int32_t fixture_cpp_add(int32_t left, int32_t right) {
    return bounded_add(left, right);
}

/* Status code plus caller-owned state, matching the C fixture's rejection rule. */
PRK_FIXTURE_EXPORT int32_t fixture_cpp_scale_state(int32_t factor, uint8_t* state, int32_t length) {
    if (factor < 0 || state == nullptr || length <= 0) {
        return 1;
    }
    for (int32_t index = 0; index < length; ++index) {
        /* Maximum uint8 times nonnegative int32 fits uint64; narrowing is defined modulo 256. */
        state[index] = (uint8_t)((uint64_t)state[index] * (uint64_t)factor);
    }
    return 0;
}

/* Intentionally not extern "C": the exported name is mangled, so the plain identifier is missing. */
#if defined(_WIN32)
__declspec(dllexport)
#endif
int32_t fixture_cpp_mangled_add(int32_t left, int32_t right) {
    return bounded_add(left, right);
}
