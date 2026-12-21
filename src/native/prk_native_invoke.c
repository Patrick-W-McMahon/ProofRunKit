/**
 * @file prk_native_invoke.c
 * @brief Calls a native export with its declared signature (#136). One small function per supported signature form,
 *        because C needs the exact function pointer type for each call. Supported forms: 0 to 3 scalar parameters
 *        (i32, u32, f64), or 1 to 3 parameters of which exactly one is a buffer (bytes, out_bytes, inout_bytes);
 *        each with return type void, i32, u32, or f64. Other well-formed signatures are reported as
 *        unsupported_signature. The case list is generated; see docs/native-fixtures.md. The symbol address is copied
 * into the function pointer with memcpy, which avoids a non-portable object-to-function pointer cast.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "prk_native_internal.h"

/** @brief A library symbol address as returned by dlsym / GetProcAddress. */
typedef void* NativeSymbol;

/** @brief A prepared buffer argument: writable copy plus its length (capacity for out_bytes). */
typedef struct NativeBuffer {
    uint8_t* data;
    int32_t length;
} NativeBuffer;

/** @brief Calls a void() export. */
static void prk_call_fn_void_none(NativeSymbol symbol, const PrkNativeArgument* arguments, const NativeBuffer* buffers,
                                  PrkNativeCallResult* out_result) {
    void (*native_function)(void);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function();
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(i32) export. */
static void prk_call_fn_void_i32(NativeSymbol symbol, const PrkNativeArgument* arguments, const NativeBuffer* buffers,
                                 PrkNativeCallResult* out_result) {
    void (*native_function)(int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function((int32_t)arguments[0].integer);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(u32) export. */
static void prk_call_fn_void_u32(NativeSymbol symbol, const PrkNativeArgument* arguments, const NativeBuffer* buffers,
                                 PrkNativeCallResult* out_result) {
    void (*native_function)(uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function((uint32_t)arguments[0].integer);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(f64) export. */
static void prk_call_fn_void_f64(NativeSymbol symbol, const PrkNativeArgument* arguments, const NativeBuffer* buffers,
                                 PrkNativeCallResult* out_result) {
    void (*native_function)(double);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function(arguments[0].real);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(bytes) export. */
static void prk_call_fn_void_bytes(NativeSymbol symbol, const PrkNativeArgument* arguments, const NativeBuffer* buffers,
                                   PrkNativeCallResult* out_result) {
    void (*native_function)(const uint8_t*, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function(buffers[0].data, buffers[0].length);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(out_bytes) export. */
static void prk_call_fn_void_out_bytes(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                       const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(uint8_t*, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function(buffers[0].data, buffers[0].length);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(inout_bytes) export. */
static void prk_call_fn_void_inout_bytes(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                         const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(uint8_t*, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function(buffers[0].data, buffers[0].length);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(i32, i32) export. */
static void prk_call_fn_void_i32_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                     const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(int32_t, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function((int32_t)arguments[0].integer, (int32_t)arguments[1].integer);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(i32, u32) export. */
static void prk_call_fn_void_i32_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                     const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(int32_t, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function((int32_t)arguments[0].integer, (uint32_t)arguments[1].integer);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(i32, f64) export. */
static void prk_call_fn_void_i32_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                     const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(int32_t, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function((int32_t)arguments[0].integer, arguments[1].real);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(i32, bytes) export. */
static void prk_call_fn_void_i32_bytes(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                       const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(int32_t, const uint8_t*, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function((int32_t)arguments[0].integer, buffers[1].data, buffers[1].length);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(i32, out_bytes) export. */
static void prk_call_fn_void_i32_out_bytes(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                           const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(int32_t, uint8_t*, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function((int32_t)arguments[0].integer, buffers[1].data, buffers[1].length);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(i32, inout_bytes) export. */
static void prk_call_fn_void_i32_inout_bytes(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                             const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(int32_t, uint8_t*, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function((int32_t)arguments[0].integer, buffers[1].data, buffers[1].length);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(u32, i32) export. */
static void prk_call_fn_void_u32_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                     const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(uint32_t, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function((uint32_t)arguments[0].integer, (int32_t)arguments[1].integer);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(u32, u32) export. */
static void prk_call_fn_void_u32_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                     const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(uint32_t, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function((uint32_t)arguments[0].integer, (uint32_t)arguments[1].integer);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(u32, f64) export. */
static void prk_call_fn_void_u32_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                     const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(uint32_t, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function((uint32_t)arguments[0].integer, arguments[1].real);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(u32, bytes) export. */
static void prk_call_fn_void_u32_bytes(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                       const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(uint32_t, const uint8_t*, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function((uint32_t)arguments[0].integer, buffers[1].data, buffers[1].length);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(u32, out_bytes) export. */
static void prk_call_fn_void_u32_out_bytes(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                           const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(uint32_t, uint8_t*, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function((uint32_t)arguments[0].integer, buffers[1].data, buffers[1].length);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(u32, inout_bytes) export. */
static void prk_call_fn_void_u32_inout_bytes(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                             const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(uint32_t, uint8_t*, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function((uint32_t)arguments[0].integer, buffers[1].data, buffers[1].length);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(f64, i32) export. */
static void prk_call_fn_void_f64_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                     const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(double, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function(arguments[0].real, (int32_t)arguments[1].integer);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(f64, u32) export. */
static void prk_call_fn_void_f64_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                     const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(double, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function(arguments[0].real, (uint32_t)arguments[1].integer);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(f64, f64) export. */
static void prk_call_fn_void_f64_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                     const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(double, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function(arguments[0].real, arguments[1].real);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(f64, bytes) export. */
static void prk_call_fn_void_f64_bytes(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                       const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(double, const uint8_t*, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function(arguments[0].real, buffers[1].data, buffers[1].length);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(f64, out_bytes) export. */
static void prk_call_fn_void_f64_out_bytes(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                           const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(double, uint8_t*, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function(arguments[0].real, buffers[1].data, buffers[1].length);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(f64, inout_bytes) export. */
static void prk_call_fn_void_f64_inout_bytes(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                             const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(double, uint8_t*, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function(arguments[0].real, buffers[1].data, buffers[1].length);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(bytes, i32) export. */
static void prk_call_fn_void_bytes_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                       const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(const uint8_t*, int32_t, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function(buffers[0].data, buffers[0].length, (int32_t)arguments[1].integer);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(bytes, u32) export. */
static void prk_call_fn_void_bytes_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                       const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(const uint8_t*, int32_t, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function(buffers[0].data, buffers[0].length, (uint32_t)arguments[1].integer);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(bytes, f64) export. */
static void prk_call_fn_void_bytes_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                       const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(const uint8_t*, int32_t, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function(buffers[0].data, buffers[0].length, arguments[1].real);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(out_bytes, i32) export. */
static void prk_call_fn_void_out_bytes_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                           const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(uint8_t*, int32_t, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function(buffers[0].data, buffers[0].length, (int32_t)arguments[1].integer);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(out_bytes, u32) export. */
static void prk_call_fn_void_out_bytes_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                           const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(uint8_t*, int32_t, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function(buffers[0].data, buffers[0].length, (uint32_t)arguments[1].integer);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(out_bytes, f64) export. */
static void prk_call_fn_void_out_bytes_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                           const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(uint8_t*, int32_t, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function(buffers[0].data, buffers[0].length, arguments[1].real);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(inout_bytes, i32) export. */
static void prk_call_fn_void_inout_bytes_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                             const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(uint8_t*, int32_t, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function(buffers[0].data, buffers[0].length, (int32_t)arguments[1].integer);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(inout_bytes, u32) export. */
static void prk_call_fn_void_inout_bytes_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                             const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(uint8_t*, int32_t, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function(buffers[0].data, buffers[0].length, (uint32_t)arguments[1].integer);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(inout_bytes, f64) export. */
static void prk_call_fn_void_inout_bytes_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                             const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(uint8_t*, int32_t, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function(buffers[0].data, buffers[0].length, arguments[1].real);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(i32, i32, i32) export. */
static void prk_call_fn_void_i32_i32_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                         const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(int32_t, int32_t, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function((int32_t)arguments[0].integer, (int32_t)arguments[1].integer, (int32_t)arguments[2].integer);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(i32, i32, u32) export. */
static void prk_call_fn_void_i32_i32_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                         const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(int32_t, int32_t, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function((int32_t)arguments[0].integer, (int32_t)arguments[1].integer, (uint32_t)arguments[2].integer);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(i32, i32, f64) export. */
static void prk_call_fn_void_i32_i32_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                         const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(int32_t, int32_t, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function((int32_t)arguments[0].integer, (int32_t)arguments[1].integer, arguments[2].real);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(i32, u32, i32) export. */
static void prk_call_fn_void_i32_u32_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                         const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(int32_t, uint32_t, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function((int32_t)arguments[0].integer, (uint32_t)arguments[1].integer, (int32_t)arguments[2].integer);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(i32, u32, u32) export. */
static void prk_call_fn_void_i32_u32_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                         const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(int32_t, uint32_t, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function((int32_t)arguments[0].integer, (uint32_t)arguments[1].integer, (uint32_t)arguments[2].integer);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(i32, u32, f64) export. */
static void prk_call_fn_void_i32_u32_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                         const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(int32_t, uint32_t, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function((int32_t)arguments[0].integer, (uint32_t)arguments[1].integer, arguments[2].real);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(i32, f64, i32) export. */
static void prk_call_fn_void_i32_f64_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                         const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(int32_t, double, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function((int32_t)arguments[0].integer, arguments[1].real, (int32_t)arguments[2].integer);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(i32, f64, u32) export. */
static void prk_call_fn_void_i32_f64_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                         const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(int32_t, double, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function((int32_t)arguments[0].integer, arguments[1].real, (uint32_t)arguments[2].integer);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(i32, f64, f64) export. */
static void prk_call_fn_void_i32_f64_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                         const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(int32_t, double, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function((int32_t)arguments[0].integer, arguments[1].real, arguments[2].real);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(u32, i32, i32) export. */
static void prk_call_fn_void_u32_i32_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                         const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(uint32_t, int32_t, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function((uint32_t)arguments[0].integer, (int32_t)arguments[1].integer, (int32_t)arguments[2].integer);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(u32, i32, u32) export. */
static void prk_call_fn_void_u32_i32_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                         const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(uint32_t, int32_t, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function((uint32_t)arguments[0].integer, (int32_t)arguments[1].integer, (uint32_t)arguments[2].integer);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(u32, i32, f64) export. */
static void prk_call_fn_void_u32_i32_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                         const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(uint32_t, int32_t, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function((uint32_t)arguments[0].integer, (int32_t)arguments[1].integer, arguments[2].real);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(u32, u32, i32) export. */
static void prk_call_fn_void_u32_u32_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                         const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(uint32_t, uint32_t, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function((uint32_t)arguments[0].integer, (uint32_t)arguments[1].integer, (int32_t)arguments[2].integer);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(u32, u32, u32) export. */
static void prk_call_fn_void_u32_u32_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                         const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(uint32_t, uint32_t, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function((uint32_t)arguments[0].integer, (uint32_t)arguments[1].integer, (uint32_t)arguments[2].integer);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(u32, u32, f64) export. */
static void prk_call_fn_void_u32_u32_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                         const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(uint32_t, uint32_t, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function((uint32_t)arguments[0].integer, (uint32_t)arguments[1].integer, arguments[2].real);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(u32, f64, i32) export. */
static void prk_call_fn_void_u32_f64_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                         const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(uint32_t, double, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function((uint32_t)arguments[0].integer, arguments[1].real, (int32_t)arguments[2].integer);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(u32, f64, u32) export. */
static void prk_call_fn_void_u32_f64_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                         const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(uint32_t, double, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function((uint32_t)arguments[0].integer, arguments[1].real, (uint32_t)arguments[2].integer);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(u32, f64, f64) export. */
static void prk_call_fn_void_u32_f64_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                         const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(uint32_t, double, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function((uint32_t)arguments[0].integer, arguments[1].real, arguments[2].real);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(f64, i32, i32) export. */
static void prk_call_fn_void_f64_i32_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                         const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(double, int32_t, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function(arguments[0].real, (int32_t)arguments[1].integer, (int32_t)arguments[2].integer);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(f64, i32, u32) export. */
static void prk_call_fn_void_f64_i32_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                         const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(double, int32_t, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function(arguments[0].real, (int32_t)arguments[1].integer, (uint32_t)arguments[2].integer);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(f64, i32, f64) export. */
static void prk_call_fn_void_f64_i32_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                         const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(double, int32_t, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function(arguments[0].real, (int32_t)arguments[1].integer, arguments[2].real);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(f64, u32, i32) export. */
static void prk_call_fn_void_f64_u32_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                         const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(double, uint32_t, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function(arguments[0].real, (uint32_t)arguments[1].integer, (int32_t)arguments[2].integer);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(f64, u32, u32) export. */
static void prk_call_fn_void_f64_u32_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                         const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(double, uint32_t, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function(arguments[0].real, (uint32_t)arguments[1].integer, (uint32_t)arguments[2].integer);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(f64, u32, f64) export. */
static void prk_call_fn_void_f64_u32_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                         const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(double, uint32_t, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function(arguments[0].real, (uint32_t)arguments[1].integer, arguments[2].real);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(f64, f64, i32) export. */
static void prk_call_fn_void_f64_f64_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                         const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(double, double, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function(arguments[0].real, arguments[1].real, (int32_t)arguments[2].integer);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(f64, f64, u32) export. */
static void prk_call_fn_void_f64_f64_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                         const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(double, double, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function(arguments[0].real, arguments[1].real, (uint32_t)arguments[2].integer);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a void(f64, f64, f64) export. */
static void prk_call_fn_void_f64_f64_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                         const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    void (*native_function)(double, double, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    native_function(arguments[0].real, arguments[1].real, arguments[2].real);
    (void)out_result;
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32() export. */
static void prk_call_fn_i32_none(NativeSymbol symbol, const PrkNativeArgument* arguments, const NativeBuffer* buffers,
                                 PrkNativeCallResult* out_result) {
    int32_t (*native_function)(void);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function();
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(i32) export. */
static void prk_call_fn_i32_i32(NativeSymbol symbol, const PrkNativeArgument* arguments, const NativeBuffer* buffers,
                                PrkNativeCallResult* out_result) {
    int32_t (*native_function)(int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function((int32_t)arguments[0].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(u32) export. */
static void prk_call_fn_i32_u32(NativeSymbol symbol, const PrkNativeArgument* arguments, const NativeBuffer* buffers,
                                PrkNativeCallResult* out_result) {
    int32_t (*native_function)(uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function((uint32_t)arguments[0].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(f64) export. */
static void prk_call_fn_i32_f64(NativeSymbol symbol, const PrkNativeArgument* arguments, const NativeBuffer* buffers,
                                PrkNativeCallResult* out_result) {
    int32_t (*native_function)(double);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function(arguments[0].real);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(bytes) export. */
static void prk_call_fn_i32_bytes(NativeSymbol symbol, const PrkNativeArgument* arguments, const NativeBuffer* buffers,
                                  PrkNativeCallResult* out_result) {
    int32_t (*native_function)(const uint8_t*, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function(buffers[0].data, buffers[0].length);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(out_bytes) export. */
static void prk_call_fn_i32_out_bytes(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                      const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(uint8_t*, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function(buffers[0].data, buffers[0].length);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(inout_bytes) export. */
static void prk_call_fn_i32_inout_bytes(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(uint8_t*, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function(buffers[0].data, buffers[0].length);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(i32, i32) export. */
static void prk_call_fn_i32_i32_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                    const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(int32_t, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function((int32_t)arguments[0].integer, (int32_t)arguments[1].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(i32, u32) export. */
static void prk_call_fn_i32_i32_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                    const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(int32_t, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function((int32_t)arguments[0].integer, (uint32_t)arguments[1].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(i32, f64) export. */
static void prk_call_fn_i32_i32_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                    const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(int32_t, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function((int32_t)arguments[0].integer, arguments[1].real);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(i32, bytes) export. */
static void prk_call_fn_i32_i32_bytes(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                      const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(int32_t, const uint8_t*, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function((int32_t)arguments[0].integer, buffers[1].data, buffers[1].length);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(i32, out_bytes) export. */
static void prk_call_fn_i32_i32_out_bytes(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                          const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(int32_t, uint8_t*, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function((int32_t)arguments[0].integer, buffers[1].data, buffers[1].length);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(i32, inout_bytes) export. */
static void prk_call_fn_i32_i32_inout_bytes(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                            const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(int32_t, uint8_t*, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function((int32_t)arguments[0].integer, buffers[1].data, buffers[1].length);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(u32, i32) export. */
static void prk_call_fn_i32_u32_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                    const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(uint32_t, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function((uint32_t)arguments[0].integer, (int32_t)arguments[1].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(u32, u32) export. */
static void prk_call_fn_i32_u32_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                    const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(uint32_t, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function((uint32_t)arguments[0].integer, (uint32_t)arguments[1].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(u32, f64) export. */
static void prk_call_fn_i32_u32_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                    const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(uint32_t, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function((uint32_t)arguments[0].integer, arguments[1].real);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(u32, bytes) export. */
static void prk_call_fn_i32_u32_bytes(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                      const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(uint32_t, const uint8_t*, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function((uint32_t)arguments[0].integer, buffers[1].data, buffers[1].length);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(u32, out_bytes) export. */
static void prk_call_fn_i32_u32_out_bytes(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                          const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(uint32_t, uint8_t*, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function((uint32_t)arguments[0].integer, buffers[1].data, buffers[1].length);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(u32, inout_bytes) export. */
static void prk_call_fn_i32_u32_inout_bytes(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                            const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(uint32_t, uint8_t*, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function((uint32_t)arguments[0].integer, buffers[1].data, buffers[1].length);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(f64, i32) export. */
static void prk_call_fn_i32_f64_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                    const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(double, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function(arguments[0].real, (int32_t)arguments[1].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(f64, u32) export. */
static void prk_call_fn_i32_f64_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                    const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(double, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function(arguments[0].real, (uint32_t)arguments[1].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(f64, f64) export. */
static void prk_call_fn_i32_f64_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                    const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(double, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function(arguments[0].real, arguments[1].real);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(f64, bytes) export. */
static void prk_call_fn_i32_f64_bytes(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                      const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(double, const uint8_t*, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function(arguments[0].real, buffers[1].data, buffers[1].length);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(f64, out_bytes) export. */
static void prk_call_fn_i32_f64_out_bytes(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                          const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(double, uint8_t*, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function(arguments[0].real, buffers[1].data, buffers[1].length);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(f64, inout_bytes) export. */
static void prk_call_fn_i32_f64_inout_bytes(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                            const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(double, uint8_t*, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function(arguments[0].real, buffers[1].data, buffers[1].length);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(bytes, i32) export. */
static void prk_call_fn_i32_bytes_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                      const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(const uint8_t*, int32_t, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function(buffers[0].data, buffers[0].length, (int32_t)arguments[1].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(bytes, u32) export. */
static void prk_call_fn_i32_bytes_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                      const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(const uint8_t*, int32_t, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function(buffers[0].data, buffers[0].length, (uint32_t)arguments[1].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(bytes, f64) export. */
static void prk_call_fn_i32_bytes_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                      const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(const uint8_t*, int32_t, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function(buffers[0].data, buffers[0].length, arguments[1].real);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(out_bytes, i32) export. */
static void prk_call_fn_i32_out_bytes_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                          const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(uint8_t*, int32_t, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function(buffers[0].data, buffers[0].length, (int32_t)arguments[1].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(out_bytes, u32) export. */
static void prk_call_fn_i32_out_bytes_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                          const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(uint8_t*, int32_t, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function(buffers[0].data, buffers[0].length, (uint32_t)arguments[1].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(out_bytes, f64) export. */
static void prk_call_fn_i32_out_bytes_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                          const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(uint8_t*, int32_t, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function(buffers[0].data, buffers[0].length, arguments[1].real);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(inout_bytes, i32) export. */
static void prk_call_fn_i32_inout_bytes_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                            const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(uint8_t*, int32_t, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function(buffers[0].data, buffers[0].length, (int32_t)arguments[1].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(inout_bytes, u32) export. */
static void prk_call_fn_i32_inout_bytes_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                            const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(uint8_t*, int32_t, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function(buffers[0].data, buffers[0].length, (uint32_t)arguments[1].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(inout_bytes, f64) export. */
static void prk_call_fn_i32_inout_bytes_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                            const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(uint8_t*, int32_t, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function(buffers[0].data, buffers[0].length, arguments[1].real);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(i32, i32, i32) export. */
static void prk_call_fn_i32_i32_i32_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(int32_t, int32_t, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function((int32_t)arguments[0].integer, (int32_t)arguments[1].integer,
                                                          (int32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(i32, i32, u32) export. */
static void prk_call_fn_i32_i32_i32_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(int32_t, int32_t, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function((int32_t)arguments[0].integer, (int32_t)arguments[1].integer,
                                                          (uint32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(i32, i32, f64) export. */
static void prk_call_fn_i32_i32_i32_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(int32_t, int32_t, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function((int32_t)arguments[0].integer, (int32_t)arguments[1].integer, arguments[2].real);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(i32, u32, i32) export. */
static void prk_call_fn_i32_i32_u32_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(int32_t, uint32_t, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function((int32_t)arguments[0].integer, (uint32_t)arguments[1].integer,
                                                          (int32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(i32, u32, u32) export. */
static void prk_call_fn_i32_i32_u32_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(int32_t, uint32_t, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function((int32_t)arguments[0].integer, (uint32_t)arguments[1].integer,
                                                          (uint32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(i32, u32, f64) export. */
static void prk_call_fn_i32_i32_u32_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(int32_t, uint32_t, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function((int32_t)arguments[0].integer, (uint32_t)arguments[1].integer, arguments[2].real);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(i32, f64, i32) export. */
static void prk_call_fn_i32_i32_f64_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(int32_t, double, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function((int32_t)arguments[0].integer, arguments[1].real, (int32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(i32, f64, u32) export. */
static void prk_call_fn_i32_i32_f64_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(int32_t, double, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function((int32_t)arguments[0].integer, arguments[1].real, (uint32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(i32, f64, f64) export. */
static void prk_call_fn_i32_i32_f64_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(int32_t, double, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function((int32_t)arguments[0].integer, arguments[1].real, arguments[2].real);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(u32, i32, i32) export. */
static void prk_call_fn_i32_u32_i32_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(uint32_t, int32_t, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function((uint32_t)arguments[0].integer, (int32_t)arguments[1].integer,
                                                          (int32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(u32, i32, u32) export. */
static void prk_call_fn_i32_u32_i32_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(uint32_t, int32_t, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function((uint32_t)arguments[0].integer, (int32_t)arguments[1].integer,
                                                          (uint32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(u32, i32, f64) export. */
static void prk_call_fn_i32_u32_i32_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(uint32_t, int32_t, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function((uint32_t)arguments[0].integer, (int32_t)arguments[1].integer, arguments[2].real);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(u32, u32, i32) export. */
static void prk_call_fn_i32_u32_u32_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(uint32_t, uint32_t, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function(
        (uint32_t)arguments[0].integer, (uint32_t)arguments[1].integer, (int32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(u32, u32, u32) export. */
static void prk_call_fn_i32_u32_u32_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(uint32_t, uint32_t, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function(
        (uint32_t)arguments[0].integer, (uint32_t)arguments[1].integer, (uint32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(u32, u32, f64) export. */
static void prk_call_fn_i32_u32_u32_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(uint32_t, uint32_t, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function((uint32_t)arguments[0].integer, (uint32_t)arguments[1].integer, arguments[2].real);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(u32, f64, i32) export. */
static void prk_call_fn_i32_u32_f64_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(uint32_t, double, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function((uint32_t)arguments[0].integer, arguments[1].real, (int32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(u32, f64, u32) export. */
static void prk_call_fn_i32_u32_f64_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(uint32_t, double, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function((uint32_t)arguments[0].integer, arguments[1].real, (uint32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(u32, f64, f64) export. */
static void prk_call_fn_i32_u32_f64_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(uint32_t, double, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function((uint32_t)arguments[0].integer, arguments[1].real, arguments[2].real);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(f64, i32, i32) export. */
static void prk_call_fn_i32_f64_i32_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(double, int32_t, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function(arguments[0].real, (int32_t)arguments[1].integer, (int32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(f64, i32, u32) export. */
static void prk_call_fn_i32_f64_i32_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(double, int32_t, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function(arguments[0].real, (int32_t)arguments[1].integer, (uint32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(f64, i32, f64) export. */
static void prk_call_fn_i32_f64_i32_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(double, int32_t, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function(arguments[0].real, (int32_t)arguments[1].integer, arguments[2].real);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(f64, u32, i32) export. */
static void prk_call_fn_i32_f64_u32_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(double, uint32_t, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function(arguments[0].real, (uint32_t)arguments[1].integer, (int32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(f64, u32, u32) export. */
static void prk_call_fn_i32_f64_u32_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(double, uint32_t, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function(arguments[0].real, (uint32_t)arguments[1].integer, (uint32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(f64, u32, f64) export. */
static void prk_call_fn_i32_f64_u32_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(double, uint32_t, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function(arguments[0].real, (uint32_t)arguments[1].integer, arguments[2].real);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(f64, f64, i32) export. */
static void prk_call_fn_i32_f64_f64_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(double, double, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function(arguments[0].real, arguments[1].real, (int32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(f64, f64, u32) export. */
static void prk_call_fn_i32_f64_f64_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(double, double, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function(arguments[0].real, arguments[1].real, (uint32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a i32(f64, f64, f64) export. */
static void prk_call_fn_i32_f64_f64_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    int32_t (*native_function)(double, double, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function(arguments[0].real, arguments[1].real, arguments[2].real);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32() export. */
static void prk_call_fn_u32_none(NativeSymbol symbol, const PrkNativeArgument* arguments, const NativeBuffer* buffers,
                                 PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(void);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function();
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(i32) export. */
static void prk_call_fn_u32_i32(NativeSymbol symbol, const PrkNativeArgument* arguments, const NativeBuffer* buffers,
                                PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function((int32_t)arguments[0].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(u32) export. */
static void prk_call_fn_u32_u32(NativeSymbol symbol, const PrkNativeArgument* arguments, const NativeBuffer* buffers,
                                PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function((uint32_t)arguments[0].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(f64) export. */
static void prk_call_fn_u32_f64(NativeSymbol symbol, const PrkNativeArgument* arguments, const NativeBuffer* buffers,
                                PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(double);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function(arguments[0].real);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(bytes) export. */
static void prk_call_fn_u32_bytes(NativeSymbol symbol, const PrkNativeArgument* arguments, const NativeBuffer* buffers,
                                  PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(const uint8_t*, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function(buffers[0].data, buffers[0].length);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(out_bytes) export. */
static void prk_call_fn_u32_out_bytes(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                      const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(uint8_t*, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function(buffers[0].data, buffers[0].length);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(inout_bytes) export. */
static void prk_call_fn_u32_inout_bytes(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(uint8_t*, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function(buffers[0].data, buffers[0].length);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(i32, i32) export. */
static void prk_call_fn_u32_i32_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                    const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(int32_t, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function((int32_t)arguments[0].integer, (int32_t)arguments[1].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(i32, u32) export. */
static void prk_call_fn_u32_i32_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                    const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(int32_t, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function((int32_t)arguments[0].integer, (uint32_t)arguments[1].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(i32, f64) export. */
static void prk_call_fn_u32_i32_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                    const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(int32_t, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function((int32_t)arguments[0].integer, arguments[1].real);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(i32, bytes) export. */
static void prk_call_fn_u32_i32_bytes(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                      const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(int32_t, const uint8_t*, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function((int32_t)arguments[0].integer, buffers[1].data, buffers[1].length);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(i32, out_bytes) export. */
static void prk_call_fn_u32_i32_out_bytes(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                          const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(int32_t, uint8_t*, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function((int32_t)arguments[0].integer, buffers[1].data, buffers[1].length);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(i32, inout_bytes) export. */
static void prk_call_fn_u32_i32_inout_bytes(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                            const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(int32_t, uint8_t*, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function((int32_t)arguments[0].integer, buffers[1].data, buffers[1].length);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(u32, i32) export. */
static void prk_call_fn_u32_u32_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                    const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(uint32_t, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function((uint32_t)arguments[0].integer, (int32_t)arguments[1].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(u32, u32) export. */
static void prk_call_fn_u32_u32_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                    const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(uint32_t, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function((uint32_t)arguments[0].integer, (uint32_t)arguments[1].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(u32, f64) export. */
static void prk_call_fn_u32_u32_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                    const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(uint32_t, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function((uint32_t)arguments[0].integer, arguments[1].real);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(u32, bytes) export. */
static void prk_call_fn_u32_u32_bytes(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                      const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(uint32_t, const uint8_t*, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function((uint32_t)arguments[0].integer, buffers[1].data, buffers[1].length);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(u32, out_bytes) export. */
static void prk_call_fn_u32_u32_out_bytes(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                          const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(uint32_t, uint8_t*, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function((uint32_t)arguments[0].integer, buffers[1].data, buffers[1].length);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(u32, inout_bytes) export. */
static void prk_call_fn_u32_u32_inout_bytes(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                            const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(uint32_t, uint8_t*, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function((uint32_t)arguments[0].integer, buffers[1].data, buffers[1].length);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(f64, i32) export. */
static void prk_call_fn_u32_f64_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                    const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(double, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function(arguments[0].real, (int32_t)arguments[1].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(f64, u32) export. */
static void prk_call_fn_u32_f64_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                    const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(double, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function(arguments[0].real, (uint32_t)arguments[1].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(f64, f64) export. */
static void prk_call_fn_u32_f64_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                    const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(double, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function(arguments[0].real, arguments[1].real);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(f64, bytes) export. */
static void prk_call_fn_u32_f64_bytes(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                      const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(double, const uint8_t*, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function(arguments[0].real, buffers[1].data, buffers[1].length);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(f64, out_bytes) export. */
static void prk_call_fn_u32_f64_out_bytes(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                          const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(double, uint8_t*, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function(arguments[0].real, buffers[1].data, buffers[1].length);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(f64, inout_bytes) export. */
static void prk_call_fn_u32_f64_inout_bytes(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                            const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(double, uint8_t*, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function(arguments[0].real, buffers[1].data, buffers[1].length);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(bytes, i32) export. */
static void prk_call_fn_u32_bytes_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                      const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(const uint8_t*, int32_t, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function(buffers[0].data, buffers[0].length, (int32_t)arguments[1].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(bytes, u32) export. */
static void prk_call_fn_u32_bytes_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                      const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(const uint8_t*, int32_t, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function(buffers[0].data, buffers[0].length, (uint32_t)arguments[1].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(bytes, f64) export. */
static void prk_call_fn_u32_bytes_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                      const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(const uint8_t*, int32_t, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function(buffers[0].data, buffers[0].length, arguments[1].real);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(out_bytes, i32) export. */
static void prk_call_fn_u32_out_bytes_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                          const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(uint8_t*, int32_t, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function(buffers[0].data, buffers[0].length, (int32_t)arguments[1].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(out_bytes, u32) export. */
static void prk_call_fn_u32_out_bytes_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                          const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(uint8_t*, int32_t, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function(buffers[0].data, buffers[0].length, (uint32_t)arguments[1].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(out_bytes, f64) export. */
static void prk_call_fn_u32_out_bytes_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                          const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(uint8_t*, int32_t, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function(buffers[0].data, buffers[0].length, arguments[1].real);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(inout_bytes, i32) export. */
static void prk_call_fn_u32_inout_bytes_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                            const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(uint8_t*, int32_t, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function(buffers[0].data, buffers[0].length, (int32_t)arguments[1].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(inout_bytes, u32) export. */
static void prk_call_fn_u32_inout_bytes_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                            const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(uint8_t*, int32_t, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function(buffers[0].data, buffers[0].length, (uint32_t)arguments[1].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(inout_bytes, f64) export. */
static void prk_call_fn_u32_inout_bytes_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                            const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(uint8_t*, int32_t, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function(buffers[0].data, buffers[0].length, arguments[1].real);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(i32, i32, i32) export. */
static void prk_call_fn_u32_i32_i32_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(int32_t, int32_t, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function((int32_t)arguments[0].integer, (int32_t)arguments[1].integer,
                                                          (int32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(i32, i32, u32) export. */
static void prk_call_fn_u32_i32_i32_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(int32_t, int32_t, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function((int32_t)arguments[0].integer, (int32_t)arguments[1].integer,
                                                          (uint32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(i32, i32, f64) export. */
static void prk_call_fn_u32_i32_i32_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(int32_t, int32_t, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function((int32_t)arguments[0].integer, (int32_t)arguments[1].integer, arguments[2].real);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(i32, u32, i32) export. */
static void prk_call_fn_u32_i32_u32_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(int32_t, uint32_t, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function((int32_t)arguments[0].integer, (uint32_t)arguments[1].integer,
                                                          (int32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(i32, u32, u32) export. */
static void prk_call_fn_u32_i32_u32_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(int32_t, uint32_t, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function((int32_t)arguments[0].integer, (uint32_t)arguments[1].integer,
                                                          (uint32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(i32, u32, f64) export. */
static void prk_call_fn_u32_i32_u32_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(int32_t, uint32_t, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function((int32_t)arguments[0].integer, (uint32_t)arguments[1].integer, arguments[2].real);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(i32, f64, i32) export. */
static void prk_call_fn_u32_i32_f64_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(int32_t, double, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function((int32_t)arguments[0].integer, arguments[1].real, (int32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(i32, f64, u32) export. */
static void prk_call_fn_u32_i32_f64_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(int32_t, double, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function((int32_t)arguments[0].integer, arguments[1].real, (uint32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(i32, f64, f64) export. */
static void prk_call_fn_u32_i32_f64_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(int32_t, double, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function((int32_t)arguments[0].integer, arguments[1].real, arguments[2].real);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(u32, i32, i32) export. */
static void prk_call_fn_u32_u32_i32_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(uint32_t, int32_t, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function((uint32_t)arguments[0].integer, (int32_t)arguments[1].integer,
                                                          (int32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(u32, i32, u32) export. */
static void prk_call_fn_u32_u32_i32_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(uint32_t, int32_t, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function((uint32_t)arguments[0].integer, (int32_t)arguments[1].integer,
                                                          (uint32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(u32, i32, f64) export. */
static void prk_call_fn_u32_u32_i32_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(uint32_t, int32_t, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function((uint32_t)arguments[0].integer, (int32_t)arguments[1].integer, arguments[2].real);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(u32, u32, i32) export. */
static void prk_call_fn_u32_u32_u32_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(uint32_t, uint32_t, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function(
        (uint32_t)arguments[0].integer, (uint32_t)arguments[1].integer, (int32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(u32, u32, u32) export. */
static void prk_call_fn_u32_u32_u32_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(uint32_t, uint32_t, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function(
        (uint32_t)arguments[0].integer, (uint32_t)arguments[1].integer, (uint32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(u32, u32, f64) export. */
static void prk_call_fn_u32_u32_u32_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(uint32_t, uint32_t, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function((uint32_t)arguments[0].integer, (uint32_t)arguments[1].integer, arguments[2].real);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(u32, f64, i32) export. */
static void prk_call_fn_u32_u32_f64_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(uint32_t, double, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function((uint32_t)arguments[0].integer, arguments[1].real, (int32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(u32, f64, u32) export. */
static void prk_call_fn_u32_u32_f64_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(uint32_t, double, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function((uint32_t)arguments[0].integer, arguments[1].real, (uint32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(u32, f64, f64) export. */
static void prk_call_fn_u32_u32_f64_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(uint32_t, double, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function((uint32_t)arguments[0].integer, arguments[1].real, arguments[2].real);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(f64, i32, i32) export. */
static void prk_call_fn_u32_f64_i32_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(double, int32_t, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function(arguments[0].real, (int32_t)arguments[1].integer, (int32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(f64, i32, u32) export. */
static void prk_call_fn_u32_f64_i32_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(double, int32_t, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function(arguments[0].real, (int32_t)arguments[1].integer, (uint32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(f64, i32, f64) export. */
static void prk_call_fn_u32_f64_i32_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(double, int32_t, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function(arguments[0].real, (int32_t)arguments[1].integer, arguments[2].real);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(f64, u32, i32) export. */
static void prk_call_fn_u32_f64_u32_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(double, uint32_t, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function(arguments[0].real, (uint32_t)arguments[1].integer, (int32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(f64, u32, u32) export. */
static void prk_call_fn_u32_f64_u32_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(double, uint32_t, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function(arguments[0].real, (uint32_t)arguments[1].integer, (uint32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(f64, u32, f64) export. */
static void prk_call_fn_u32_f64_u32_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(double, uint32_t, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function(arguments[0].real, (uint32_t)arguments[1].integer, arguments[2].real);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(f64, f64, i32) export. */
static void prk_call_fn_u32_f64_f64_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(double, double, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function(arguments[0].real, arguments[1].real, (int32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(f64, f64, u32) export. */
static void prk_call_fn_u32_f64_f64_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(double, double, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return =
        (int64_t)native_function(arguments[0].real, arguments[1].real, (uint32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a u32(f64, f64, f64) export. */
static void prk_call_fn_u32_f64_f64_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    uint32_t (*native_function)(double, double, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->integer_return = (int64_t)native_function(arguments[0].real, arguments[1].real, arguments[2].real);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64() export. */
static void prk_call_fn_f64_none(NativeSymbol symbol, const PrkNativeArgument* arguments, const NativeBuffer* buffers,
                                 PrkNativeCallResult* out_result) {
    double (*native_function)(void);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return = native_function();
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(i32) export. */
static void prk_call_fn_f64_i32(NativeSymbol symbol, const PrkNativeArgument* arguments, const NativeBuffer* buffers,
                                PrkNativeCallResult* out_result) {
    double (*native_function)(int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return = native_function((int32_t)arguments[0].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(u32) export. */
static void prk_call_fn_f64_u32(NativeSymbol symbol, const PrkNativeArgument* arguments, const NativeBuffer* buffers,
                                PrkNativeCallResult* out_result) {
    double (*native_function)(uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return = native_function((uint32_t)arguments[0].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(f64) export. */
static void prk_call_fn_f64_f64(NativeSymbol symbol, const PrkNativeArgument* arguments, const NativeBuffer* buffers,
                                PrkNativeCallResult* out_result) {
    double (*native_function)(double);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return = native_function(arguments[0].real);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(bytes) export. */
static void prk_call_fn_f64_bytes(NativeSymbol symbol, const PrkNativeArgument* arguments, const NativeBuffer* buffers,
                                  PrkNativeCallResult* out_result) {
    double (*native_function)(const uint8_t*, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return = native_function(buffers[0].data, buffers[0].length);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(out_bytes) export. */
static void prk_call_fn_f64_out_bytes(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                      const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(uint8_t*, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return = native_function(buffers[0].data, buffers[0].length);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(inout_bytes) export. */
static void prk_call_fn_f64_inout_bytes(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(uint8_t*, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return = native_function(buffers[0].data, buffers[0].length);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(i32, i32) export. */
static void prk_call_fn_f64_i32_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                    const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(int32_t, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return = native_function((int32_t)arguments[0].integer, (int32_t)arguments[1].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(i32, u32) export. */
static void prk_call_fn_f64_i32_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                    const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(int32_t, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return = native_function((int32_t)arguments[0].integer, (uint32_t)arguments[1].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(i32, f64) export. */
static void prk_call_fn_f64_i32_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                    const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(int32_t, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return = native_function((int32_t)arguments[0].integer, arguments[1].real);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(i32, bytes) export. */
static void prk_call_fn_f64_i32_bytes(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                      const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(int32_t, const uint8_t*, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return = native_function((int32_t)arguments[0].integer, buffers[1].data, buffers[1].length);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(i32, out_bytes) export. */
static void prk_call_fn_f64_i32_out_bytes(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                          const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(int32_t, uint8_t*, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return = native_function((int32_t)arguments[0].integer, buffers[1].data, buffers[1].length);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(i32, inout_bytes) export. */
static void prk_call_fn_f64_i32_inout_bytes(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                            const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(int32_t, uint8_t*, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return = native_function((int32_t)arguments[0].integer, buffers[1].data, buffers[1].length);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(u32, i32) export. */
static void prk_call_fn_f64_u32_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                    const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(uint32_t, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return = native_function((uint32_t)arguments[0].integer, (int32_t)arguments[1].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(u32, u32) export. */
static void prk_call_fn_f64_u32_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                    const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(uint32_t, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return = native_function((uint32_t)arguments[0].integer, (uint32_t)arguments[1].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(u32, f64) export. */
static void prk_call_fn_f64_u32_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                    const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(uint32_t, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return = native_function((uint32_t)arguments[0].integer, arguments[1].real);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(u32, bytes) export. */
static void prk_call_fn_f64_u32_bytes(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                      const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(uint32_t, const uint8_t*, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return = native_function((uint32_t)arguments[0].integer, buffers[1].data, buffers[1].length);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(u32, out_bytes) export. */
static void prk_call_fn_f64_u32_out_bytes(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                          const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(uint32_t, uint8_t*, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return = native_function((uint32_t)arguments[0].integer, buffers[1].data, buffers[1].length);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(u32, inout_bytes) export. */
static void prk_call_fn_f64_u32_inout_bytes(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                            const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(uint32_t, uint8_t*, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return = native_function((uint32_t)arguments[0].integer, buffers[1].data, buffers[1].length);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(f64, i32) export. */
static void prk_call_fn_f64_f64_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                    const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(double, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return = native_function(arguments[0].real, (int32_t)arguments[1].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(f64, u32) export. */
static void prk_call_fn_f64_f64_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                    const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(double, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return = native_function(arguments[0].real, (uint32_t)arguments[1].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(f64, f64) export. */
static void prk_call_fn_f64_f64_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                    const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(double, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return = native_function(arguments[0].real, arguments[1].real);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(f64, bytes) export. */
static void prk_call_fn_f64_f64_bytes(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                      const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(double, const uint8_t*, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return = native_function(arguments[0].real, buffers[1].data, buffers[1].length);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(f64, out_bytes) export. */
static void prk_call_fn_f64_f64_out_bytes(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                          const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(double, uint8_t*, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return = native_function(arguments[0].real, buffers[1].data, buffers[1].length);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(f64, inout_bytes) export. */
static void prk_call_fn_f64_f64_inout_bytes(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                            const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(double, uint8_t*, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return = native_function(arguments[0].real, buffers[1].data, buffers[1].length);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(bytes, i32) export. */
static void prk_call_fn_f64_bytes_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                      const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(const uint8_t*, int32_t, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return = native_function(buffers[0].data, buffers[0].length, (int32_t)arguments[1].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(bytes, u32) export. */
static void prk_call_fn_f64_bytes_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                      const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(const uint8_t*, int32_t, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return = native_function(buffers[0].data, buffers[0].length, (uint32_t)arguments[1].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(bytes, f64) export. */
static void prk_call_fn_f64_bytes_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                      const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(const uint8_t*, int32_t, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return = native_function(buffers[0].data, buffers[0].length, arguments[1].real);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(out_bytes, i32) export. */
static void prk_call_fn_f64_out_bytes_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                          const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(uint8_t*, int32_t, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return = native_function(buffers[0].data, buffers[0].length, (int32_t)arguments[1].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(out_bytes, u32) export. */
static void prk_call_fn_f64_out_bytes_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                          const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(uint8_t*, int32_t, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return = native_function(buffers[0].data, buffers[0].length, (uint32_t)arguments[1].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(out_bytes, f64) export. */
static void prk_call_fn_f64_out_bytes_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                          const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(uint8_t*, int32_t, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return = native_function(buffers[0].data, buffers[0].length, arguments[1].real);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(inout_bytes, i32) export. */
static void prk_call_fn_f64_inout_bytes_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                            const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(uint8_t*, int32_t, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return = native_function(buffers[0].data, buffers[0].length, (int32_t)arguments[1].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(inout_bytes, u32) export. */
static void prk_call_fn_f64_inout_bytes_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                            const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(uint8_t*, int32_t, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return = native_function(buffers[0].data, buffers[0].length, (uint32_t)arguments[1].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(inout_bytes, f64) export. */
static void prk_call_fn_f64_inout_bytes_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                            const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(uint8_t*, int32_t, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return = native_function(buffers[0].data, buffers[0].length, arguments[1].real);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(i32, i32, i32) export. */
static void prk_call_fn_f64_i32_i32_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(int32_t, int32_t, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return =
        native_function((int32_t)arguments[0].integer, (int32_t)arguments[1].integer, (int32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(i32, i32, u32) export. */
static void prk_call_fn_f64_i32_i32_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(int32_t, int32_t, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return =
        native_function((int32_t)arguments[0].integer, (int32_t)arguments[1].integer, (uint32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(i32, i32, f64) export. */
static void prk_call_fn_f64_i32_i32_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(int32_t, int32_t, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return =
        native_function((int32_t)arguments[0].integer, (int32_t)arguments[1].integer, arguments[2].real);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(i32, u32, i32) export. */
static void prk_call_fn_f64_i32_u32_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(int32_t, uint32_t, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return =
        native_function((int32_t)arguments[0].integer, (uint32_t)arguments[1].integer, (int32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(i32, u32, u32) export. */
static void prk_call_fn_f64_i32_u32_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(int32_t, uint32_t, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return =
        native_function((int32_t)arguments[0].integer, (uint32_t)arguments[1].integer, (uint32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(i32, u32, f64) export. */
static void prk_call_fn_f64_i32_u32_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(int32_t, uint32_t, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return =
        native_function((int32_t)arguments[0].integer, (uint32_t)arguments[1].integer, arguments[2].real);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(i32, f64, i32) export. */
static void prk_call_fn_f64_i32_f64_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(int32_t, double, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return =
        native_function((int32_t)arguments[0].integer, arguments[1].real, (int32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(i32, f64, u32) export. */
static void prk_call_fn_f64_i32_f64_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(int32_t, double, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return =
        native_function((int32_t)arguments[0].integer, arguments[1].real, (uint32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(i32, f64, f64) export. */
static void prk_call_fn_f64_i32_f64_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(int32_t, double, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return = native_function((int32_t)arguments[0].integer, arguments[1].real, arguments[2].real);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(u32, i32, i32) export. */
static void prk_call_fn_f64_u32_i32_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(uint32_t, int32_t, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return =
        native_function((uint32_t)arguments[0].integer, (int32_t)arguments[1].integer, (int32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(u32, i32, u32) export. */
static void prk_call_fn_f64_u32_i32_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(uint32_t, int32_t, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return =
        native_function((uint32_t)arguments[0].integer, (int32_t)arguments[1].integer, (uint32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(u32, i32, f64) export. */
static void prk_call_fn_f64_u32_i32_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(uint32_t, int32_t, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return =
        native_function((uint32_t)arguments[0].integer, (int32_t)arguments[1].integer, arguments[2].real);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(u32, u32, i32) export. */
static void prk_call_fn_f64_u32_u32_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(uint32_t, uint32_t, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return =
        native_function((uint32_t)arguments[0].integer, (uint32_t)arguments[1].integer, (int32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(u32, u32, u32) export. */
static void prk_call_fn_f64_u32_u32_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(uint32_t, uint32_t, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return =
        native_function((uint32_t)arguments[0].integer, (uint32_t)arguments[1].integer, (uint32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(u32, u32, f64) export. */
static void prk_call_fn_f64_u32_u32_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(uint32_t, uint32_t, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return =
        native_function((uint32_t)arguments[0].integer, (uint32_t)arguments[1].integer, arguments[2].real);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(u32, f64, i32) export. */
static void prk_call_fn_f64_u32_f64_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(uint32_t, double, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return =
        native_function((uint32_t)arguments[0].integer, arguments[1].real, (int32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(u32, f64, u32) export. */
static void prk_call_fn_f64_u32_f64_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(uint32_t, double, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return =
        native_function((uint32_t)arguments[0].integer, arguments[1].real, (uint32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(u32, f64, f64) export. */
static void prk_call_fn_f64_u32_f64_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(uint32_t, double, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return = native_function((uint32_t)arguments[0].integer, arguments[1].real, arguments[2].real);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(f64, i32, i32) export. */
static void prk_call_fn_f64_f64_i32_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(double, int32_t, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return =
        native_function(arguments[0].real, (int32_t)arguments[1].integer, (int32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(f64, i32, u32) export. */
static void prk_call_fn_f64_f64_i32_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(double, int32_t, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return =
        native_function(arguments[0].real, (int32_t)arguments[1].integer, (uint32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(f64, i32, f64) export. */
static void prk_call_fn_f64_f64_i32_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(double, int32_t, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return = native_function(arguments[0].real, (int32_t)arguments[1].integer, arguments[2].real);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(f64, u32, i32) export. */
static void prk_call_fn_f64_f64_u32_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(double, uint32_t, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return =
        native_function(arguments[0].real, (uint32_t)arguments[1].integer, (int32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(f64, u32, u32) export. */
static void prk_call_fn_f64_f64_u32_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(double, uint32_t, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return =
        native_function(arguments[0].real, (uint32_t)arguments[1].integer, (uint32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(f64, u32, f64) export. */
static void prk_call_fn_f64_f64_u32_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(double, uint32_t, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return = native_function(arguments[0].real, (uint32_t)arguments[1].integer, arguments[2].real);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(f64, f64, i32) export. */
static void prk_call_fn_f64_f64_f64_i32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(double, double, int32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return = native_function(arguments[0].real, arguments[1].real, (int32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(f64, f64, u32) export. */
static void prk_call_fn_f64_f64_f64_u32(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(double, double, uint32_t);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return = native_function(arguments[0].real, arguments[1].real, (uint32_t)arguments[2].integer);
    (void)arguments;
    (void)buffers;
}

/** @brief Calls a f64(f64, f64, f64) export. */
static void prk_call_fn_f64_f64_f64_f64(NativeSymbol symbol, const PrkNativeArgument* arguments,
                                        const NativeBuffer* buffers, PrkNativeCallResult* out_result) {
    double (*native_function)(double, double, double);
    memcpy(&native_function, &symbol, sizeof native_function);
    out_result->real_return = native_function(arguments[0].real, arguments[1].real, arguments[2].real);
    (void)arguments;
    (void)buffers;
}

/** @brief Reports whether @p type is a buffer parameter. */
static int prk_is_native_buffer_type(PrkNativeType type) {
    return type == PRK_NATIVE_BYTES || type == PRK_NATIVE_OUT_BYTES || type == PRK_NATIVE_INOUT_BYTES;
}

/** @brief Reports whether @p type is a buffer the fixture may write (returned to the script). */
static int prk_is_native_output_buffer_type(PrkNativeType type) {
    return type == PRK_NATIVE_OUT_BYTES || type == PRK_NATIVE_INOUT_BYTES;
}

int prk_invoke_native_function(void* symbol, const PrkNativeSignature* signature, const PrkNativeArgument* arguments,
                               PrkNativeCallResult* out_result) {
    NativeBuffer buffers[PRK_NATIVE_MAX_PARAMETERS];
    unsigned char* owned[PRK_NATIVE_MAX_PARAMETERS] = {NULL, NULL, NULL};
    int failed = 0;
    int dispatched = 0;
    memset(buffers, 0, sizeof buffers);
    for (size_t index = 0; index < signature->parameter_count; ++index) {
        const PrkNativeType type = signature->parameter_types[index];
        if (!prk_is_native_buffer_type(type)) {
            continue;
        }
        const size_t length =
            type == PRK_NATIVE_OUT_BYTES ? (size_t)arguments[index].integer : arguments[index].byte_count;
        owned[index] = (unsigned char*)calloc(length + 1, 1);
        if (owned[index] == NULL) {
            failed = 1;
            break;
        }
        if (type != PRK_NATIVE_OUT_BYTES && length > 0) {
            memcpy(owned[index], arguments[index].bytes, length);
        }
        buffers[index].data = owned[index];
        buffers[index].length = (int32_t)length;
    }
    if (!failed) {
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 0) {
            prk_call_fn_void_none(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 1 &&
            signature->parameter_types[0] == PRK_NATIVE_I32) {
            prk_call_fn_void_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 1 &&
            signature->parameter_types[0] == PRK_NATIVE_U32) {
            prk_call_fn_void_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 1 &&
            signature->parameter_types[0] == PRK_NATIVE_F64) {
            prk_call_fn_void_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 1 &&
            signature->parameter_types[0] == PRK_NATIVE_BYTES) {
            prk_call_fn_void_bytes(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 1 &&
            signature->parameter_types[0] == PRK_NATIVE_OUT_BYTES) {
            prk_call_fn_void_out_bytes(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 1 &&
            signature->parameter_types[0] == PRK_NATIVE_INOUT_BYTES) {
            prk_call_fn_void_inout_bytes(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_I32) {
            prk_call_fn_void_i32_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_U32) {
            prk_call_fn_void_i32_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_F64) {
            prk_call_fn_void_i32_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_BYTES) {
            prk_call_fn_void_i32_bytes(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_OUT_BYTES) {
            prk_call_fn_void_i32_out_bytes(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 &&
            signature->parameter_types[1] == PRK_NATIVE_INOUT_BYTES) {
            prk_call_fn_void_i32_inout_bytes(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_I32) {
            prk_call_fn_void_u32_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_U32) {
            prk_call_fn_void_u32_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_F64) {
            prk_call_fn_void_u32_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_BYTES) {
            prk_call_fn_void_u32_bytes(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_OUT_BYTES) {
            prk_call_fn_void_u32_out_bytes(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 &&
            signature->parameter_types[1] == PRK_NATIVE_INOUT_BYTES) {
            prk_call_fn_void_u32_inout_bytes(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_I32) {
            prk_call_fn_void_f64_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_U32) {
            prk_call_fn_void_f64_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_F64) {
            prk_call_fn_void_f64_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_BYTES) {
            prk_call_fn_void_f64_bytes(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_OUT_BYTES) {
            prk_call_fn_void_f64_out_bytes(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 &&
            signature->parameter_types[1] == PRK_NATIVE_INOUT_BYTES) {
            prk_call_fn_void_f64_inout_bytes(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_BYTES && signature->parameter_types[1] == PRK_NATIVE_I32) {
            prk_call_fn_void_bytes_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_BYTES && signature->parameter_types[1] == PRK_NATIVE_U32) {
            prk_call_fn_void_bytes_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_BYTES && signature->parameter_types[1] == PRK_NATIVE_F64) {
            prk_call_fn_void_bytes_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_OUT_BYTES && signature->parameter_types[1] == PRK_NATIVE_I32) {
            prk_call_fn_void_out_bytes_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_OUT_BYTES && signature->parameter_types[1] == PRK_NATIVE_U32) {
            prk_call_fn_void_out_bytes_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_OUT_BYTES && signature->parameter_types[1] == PRK_NATIVE_F64) {
            prk_call_fn_void_out_bytes_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_INOUT_BYTES &&
            signature->parameter_types[1] == PRK_NATIVE_I32) {
            prk_call_fn_void_inout_bytes_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_INOUT_BYTES &&
            signature->parameter_types[1] == PRK_NATIVE_U32) {
            prk_call_fn_void_inout_bytes_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_INOUT_BYTES &&
            signature->parameter_types[1] == PRK_NATIVE_F64) {
            prk_call_fn_void_inout_bytes_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_I32 &&
            signature->parameter_types[2] == PRK_NATIVE_I32) {
            prk_call_fn_void_i32_i32_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_I32 &&
            signature->parameter_types[2] == PRK_NATIVE_U32) {
            prk_call_fn_void_i32_i32_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_I32 &&
            signature->parameter_types[2] == PRK_NATIVE_F64) {
            prk_call_fn_void_i32_i32_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_U32 &&
            signature->parameter_types[2] == PRK_NATIVE_I32) {
            prk_call_fn_void_i32_u32_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_U32 &&
            signature->parameter_types[2] == PRK_NATIVE_U32) {
            prk_call_fn_void_i32_u32_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_U32 &&
            signature->parameter_types[2] == PRK_NATIVE_F64) {
            prk_call_fn_void_i32_u32_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_F64 &&
            signature->parameter_types[2] == PRK_NATIVE_I32) {
            prk_call_fn_void_i32_f64_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_F64 &&
            signature->parameter_types[2] == PRK_NATIVE_U32) {
            prk_call_fn_void_i32_f64_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_F64 &&
            signature->parameter_types[2] == PRK_NATIVE_F64) {
            prk_call_fn_void_i32_f64_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_I32 &&
            signature->parameter_types[2] == PRK_NATIVE_I32) {
            prk_call_fn_void_u32_i32_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_I32 &&
            signature->parameter_types[2] == PRK_NATIVE_U32) {
            prk_call_fn_void_u32_i32_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_I32 &&
            signature->parameter_types[2] == PRK_NATIVE_F64) {
            prk_call_fn_void_u32_i32_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_U32 &&
            signature->parameter_types[2] == PRK_NATIVE_I32) {
            prk_call_fn_void_u32_u32_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_U32 &&
            signature->parameter_types[2] == PRK_NATIVE_U32) {
            prk_call_fn_void_u32_u32_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_U32 &&
            signature->parameter_types[2] == PRK_NATIVE_F64) {
            prk_call_fn_void_u32_u32_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_F64 &&
            signature->parameter_types[2] == PRK_NATIVE_I32) {
            prk_call_fn_void_u32_f64_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_F64 &&
            signature->parameter_types[2] == PRK_NATIVE_U32) {
            prk_call_fn_void_u32_f64_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_F64 &&
            signature->parameter_types[2] == PRK_NATIVE_F64) {
            prk_call_fn_void_u32_f64_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_I32 &&
            signature->parameter_types[2] == PRK_NATIVE_I32) {
            prk_call_fn_void_f64_i32_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_I32 &&
            signature->parameter_types[2] == PRK_NATIVE_U32) {
            prk_call_fn_void_f64_i32_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_I32 &&
            signature->parameter_types[2] == PRK_NATIVE_F64) {
            prk_call_fn_void_f64_i32_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_U32 &&
            signature->parameter_types[2] == PRK_NATIVE_I32) {
            prk_call_fn_void_f64_u32_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_U32 &&
            signature->parameter_types[2] == PRK_NATIVE_U32) {
            prk_call_fn_void_f64_u32_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_U32 &&
            signature->parameter_types[2] == PRK_NATIVE_F64) {
            prk_call_fn_void_f64_u32_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_F64 &&
            signature->parameter_types[2] == PRK_NATIVE_I32) {
            prk_call_fn_void_f64_f64_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_F64 &&
            signature->parameter_types[2] == PRK_NATIVE_U32) {
            prk_call_fn_void_f64_f64_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_VOID && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_F64 &&
            signature->parameter_types[2] == PRK_NATIVE_F64) {
            prk_call_fn_void_f64_f64_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 0) {
            prk_call_fn_i32_none(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 1 &&
            signature->parameter_types[0] == PRK_NATIVE_I32) {
            prk_call_fn_i32_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 1 &&
            signature->parameter_types[0] == PRK_NATIVE_U32) {
            prk_call_fn_i32_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 1 &&
            signature->parameter_types[0] == PRK_NATIVE_F64) {
            prk_call_fn_i32_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 1 &&
            signature->parameter_types[0] == PRK_NATIVE_BYTES) {
            prk_call_fn_i32_bytes(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 1 &&
            signature->parameter_types[0] == PRK_NATIVE_OUT_BYTES) {
            prk_call_fn_i32_out_bytes(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 1 &&
            signature->parameter_types[0] == PRK_NATIVE_INOUT_BYTES) {
            prk_call_fn_i32_inout_bytes(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_I32) {
            prk_call_fn_i32_i32_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_U32) {
            prk_call_fn_i32_i32_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_F64) {
            prk_call_fn_i32_i32_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_BYTES) {
            prk_call_fn_i32_i32_bytes(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_OUT_BYTES) {
            prk_call_fn_i32_i32_out_bytes(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 &&
            signature->parameter_types[1] == PRK_NATIVE_INOUT_BYTES) {
            prk_call_fn_i32_i32_inout_bytes(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_I32) {
            prk_call_fn_i32_u32_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_U32) {
            prk_call_fn_i32_u32_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_F64) {
            prk_call_fn_i32_u32_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_BYTES) {
            prk_call_fn_i32_u32_bytes(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_OUT_BYTES) {
            prk_call_fn_i32_u32_out_bytes(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 &&
            signature->parameter_types[1] == PRK_NATIVE_INOUT_BYTES) {
            prk_call_fn_i32_u32_inout_bytes(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_I32) {
            prk_call_fn_i32_f64_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_U32) {
            prk_call_fn_i32_f64_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_F64) {
            prk_call_fn_i32_f64_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_BYTES) {
            prk_call_fn_i32_f64_bytes(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_OUT_BYTES) {
            prk_call_fn_i32_f64_out_bytes(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 &&
            signature->parameter_types[1] == PRK_NATIVE_INOUT_BYTES) {
            prk_call_fn_i32_f64_inout_bytes(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_BYTES && signature->parameter_types[1] == PRK_NATIVE_I32) {
            prk_call_fn_i32_bytes_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_BYTES && signature->parameter_types[1] == PRK_NATIVE_U32) {
            prk_call_fn_i32_bytes_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_BYTES && signature->parameter_types[1] == PRK_NATIVE_F64) {
            prk_call_fn_i32_bytes_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_OUT_BYTES && signature->parameter_types[1] == PRK_NATIVE_I32) {
            prk_call_fn_i32_out_bytes_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_OUT_BYTES && signature->parameter_types[1] == PRK_NATIVE_U32) {
            prk_call_fn_i32_out_bytes_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_OUT_BYTES && signature->parameter_types[1] == PRK_NATIVE_F64) {
            prk_call_fn_i32_out_bytes_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_INOUT_BYTES &&
            signature->parameter_types[1] == PRK_NATIVE_I32) {
            prk_call_fn_i32_inout_bytes_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_INOUT_BYTES &&
            signature->parameter_types[1] == PRK_NATIVE_U32) {
            prk_call_fn_i32_inout_bytes_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_INOUT_BYTES &&
            signature->parameter_types[1] == PRK_NATIVE_F64) {
            prk_call_fn_i32_inout_bytes_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_I32 &&
            signature->parameter_types[2] == PRK_NATIVE_I32) {
            prk_call_fn_i32_i32_i32_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_I32 &&
            signature->parameter_types[2] == PRK_NATIVE_U32) {
            prk_call_fn_i32_i32_i32_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_I32 &&
            signature->parameter_types[2] == PRK_NATIVE_F64) {
            prk_call_fn_i32_i32_i32_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_U32 &&
            signature->parameter_types[2] == PRK_NATIVE_I32) {
            prk_call_fn_i32_i32_u32_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_U32 &&
            signature->parameter_types[2] == PRK_NATIVE_U32) {
            prk_call_fn_i32_i32_u32_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_U32 &&
            signature->parameter_types[2] == PRK_NATIVE_F64) {
            prk_call_fn_i32_i32_u32_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_F64 &&
            signature->parameter_types[2] == PRK_NATIVE_I32) {
            prk_call_fn_i32_i32_f64_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_F64 &&
            signature->parameter_types[2] == PRK_NATIVE_U32) {
            prk_call_fn_i32_i32_f64_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_F64 &&
            signature->parameter_types[2] == PRK_NATIVE_F64) {
            prk_call_fn_i32_i32_f64_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_I32 &&
            signature->parameter_types[2] == PRK_NATIVE_I32) {
            prk_call_fn_i32_u32_i32_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_I32 &&
            signature->parameter_types[2] == PRK_NATIVE_U32) {
            prk_call_fn_i32_u32_i32_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_I32 &&
            signature->parameter_types[2] == PRK_NATIVE_F64) {
            prk_call_fn_i32_u32_i32_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_U32 &&
            signature->parameter_types[2] == PRK_NATIVE_I32) {
            prk_call_fn_i32_u32_u32_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_U32 &&
            signature->parameter_types[2] == PRK_NATIVE_U32) {
            prk_call_fn_i32_u32_u32_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_U32 &&
            signature->parameter_types[2] == PRK_NATIVE_F64) {
            prk_call_fn_i32_u32_u32_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_F64 &&
            signature->parameter_types[2] == PRK_NATIVE_I32) {
            prk_call_fn_i32_u32_f64_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_F64 &&
            signature->parameter_types[2] == PRK_NATIVE_U32) {
            prk_call_fn_i32_u32_f64_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_F64 &&
            signature->parameter_types[2] == PRK_NATIVE_F64) {
            prk_call_fn_i32_u32_f64_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_I32 &&
            signature->parameter_types[2] == PRK_NATIVE_I32) {
            prk_call_fn_i32_f64_i32_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_I32 &&
            signature->parameter_types[2] == PRK_NATIVE_U32) {
            prk_call_fn_i32_f64_i32_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_I32 &&
            signature->parameter_types[2] == PRK_NATIVE_F64) {
            prk_call_fn_i32_f64_i32_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_U32 &&
            signature->parameter_types[2] == PRK_NATIVE_I32) {
            prk_call_fn_i32_f64_u32_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_U32 &&
            signature->parameter_types[2] == PRK_NATIVE_U32) {
            prk_call_fn_i32_f64_u32_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_U32 &&
            signature->parameter_types[2] == PRK_NATIVE_F64) {
            prk_call_fn_i32_f64_u32_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_F64 &&
            signature->parameter_types[2] == PRK_NATIVE_I32) {
            prk_call_fn_i32_f64_f64_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_F64 &&
            signature->parameter_types[2] == PRK_NATIVE_U32) {
            prk_call_fn_i32_f64_f64_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_I32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_F64 &&
            signature->parameter_types[2] == PRK_NATIVE_F64) {
            prk_call_fn_i32_f64_f64_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 0) {
            prk_call_fn_u32_none(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 1 &&
            signature->parameter_types[0] == PRK_NATIVE_I32) {
            prk_call_fn_u32_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 1 &&
            signature->parameter_types[0] == PRK_NATIVE_U32) {
            prk_call_fn_u32_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 1 &&
            signature->parameter_types[0] == PRK_NATIVE_F64) {
            prk_call_fn_u32_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 1 &&
            signature->parameter_types[0] == PRK_NATIVE_BYTES) {
            prk_call_fn_u32_bytes(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 1 &&
            signature->parameter_types[0] == PRK_NATIVE_OUT_BYTES) {
            prk_call_fn_u32_out_bytes(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 1 &&
            signature->parameter_types[0] == PRK_NATIVE_INOUT_BYTES) {
            prk_call_fn_u32_inout_bytes(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_I32) {
            prk_call_fn_u32_i32_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_U32) {
            prk_call_fn_u32_i32_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_F64) {
            prk_call_fn_u32_i32_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_BYTES) {
            prk_call_fn_u32_i32_bytes(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_OUT_BYTES) {
            prk_call_fn_u32_i32_out_bytes(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 &&
            signature->parameter_types[1] == PRK_NATIVE_INOUT_BYTES) {
            prk_call_fn_u32_i32_inout_bytes(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_I32) {
            prk_call_fn_u32_u32_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_U32) {
            prk_call_fn_u32_u32_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_F64) {
            prk_call_fn_u32_u32_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_BYTES) {
            prk_call_fn_u32_u32_bytes(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_OUT_BYTES) {
            prk_call_fn_u32_u32_out_bytes(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 &&
            signature->parameter_types[1] == PRK_NATIVE_INOUT_BYTES) {
            prk_call_fn_u32_u32_inout_bytes(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_I32) {
            prk_call_fn_u32_f64_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_U32) {
            prk_call_fn_u32_f64_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_F64) {
            prk_call_fn_u32_f64_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_BYTES) {
            prk_call_fn_u32_f64_bytes(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_OUT_BYTES) {
            prk_call_fn_u32_f64_out_bytes(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 &&
            signature->parameter_types[1] == PRK_NATIVE_INOUT_BYTES) {
            prk_call_fn_u32_f64_inout_bytes(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_BYTES && signature->parameter_types[1] == PRK_NATIVE_I32) {
            prk_call_fn_u32_bytes_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_BYTES && signature->parameter_types[1] == PRK_NATIVE_U32) {
            prk_call_fn_u32_bytes_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_BYTES && signature->parameter_types[1] == PRK_NATIVE_F64) {
            prk_call_fn_u32_bytes_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_OUT_BYTES && signature->parameter_types[1] == PRK_NATIVE_I32) {
            prk_call_fn_u32_out_bytes_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_OUT_BYTES && signature->parameter_types[1] == PRK_NATIVE_U32) {
            prk_call_fn_u32_out_bytes_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_OUT_BYTES && signature->parameter_types[1] == PRK_NATIVE_F64) {
            prk_call_fn_u32_out_bytes_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_INOUT_BYTES &&
            signature->parameter_types[1] == PRK_NATIVE_I32) {
            prk_call_fn_u32_inout_bytes_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_INOUT_BYTES &&
            signature->parameter_types[1] == PRK_NATIVE_U32) {
            prk_call_fn_u32_inout_bytes_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_INOUT_BYTES &&
            signature->parameter_types[1] == PRK_NATIVE_F64) {
            prk_call_fn_u32_inout_bytes_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_I32 &&
            signature->parameter_types[2] == PRK_NATIVE_I32) {
            prk_call_fn_u32_i32_i32_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_I32 &&
            signature->parameter_types[2] == PRK_NATIVE_U32) {
            prk_call_fn_u32_i32_i32_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_I32 &&
            signature->parameter_types[2] == PRK_NATIVE_F64) {
            prk_call_fn_u32_i32_i32_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_U32 &&
            signature->parameter_types[2] == PRK_NATIVE_I32) {
            prk_call_fn_u32_i32_u32_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_U32 &&
            signature->parameter_types[2] == PRK_NATIVE_U32) {
            prk_call_fn_u32_i32_u32_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_U32 &&
            signature->parameter_types[2] == PRK_NATIVE_F64) {
            prk_call_fn_u32_i32_u32_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_F64 &&
            signature->parameter_types[2] == PRK_NATIVE_I32) {
            prk_call_fn_u32_i32_f64_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_F64 &&
            signature->parameter_types[2] == PRK_NATIVE_U32) {
            prk_call_fn_u32_i32_f64_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_F64 &&
            signature->parameter_types[2] == PRK_NATIVE_F64) {
            prk_call_fn_u32_i32_f64_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_I32 &&
            signature->parameter_types[2] == PRK_NATIVE_I32) {
            prk_call_fn_u32_u32_i32_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_I32 &&
            signature->parameter_types[2] == PRK_NATIVE_U32) {
            prk_call_fn_u32_u32_i32_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_I32 &&
            signature->parameter_types[2] == PRK_NATIVE_F64) {
            prk_call_fn_u32_u32_i32_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_U32 &&
            signature->parameter_types[2] == PRK_NATIVE_I32) {
            prk_call_fn_u32_u32_u32_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_U32 &&
            signature->parameter_types[2] == PRK_NATIVE_U32) {
            prk_call_fn_u32_u32_u32_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_U32 &&
            signature->parameter_types[2] == PRK_NATIVE_F64) {
            prk_call_fn_u32_u32_u32_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_F64 &&
            signature->parameter_types[2] == PRK_NATIVE_I32) {
            prk_call_fn_u32_u32_f64_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_F64 &&
            signature->parameter_types[2] == PRK_NATIVE_U32) {
            prk_call_fn_u32_u32_f64_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_F64 &&
            signature->parameter_types[2] == PRK_NATIVE_F64) {
            prk_call_fn_u32_u32_f64_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_I32 &&
            signature->parameter_types[2] == PRK_NATIVE_I32) {
            prk_call_fn_u32_f64_i32_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_I32 &&
            signature->parameter_types[2] == PRK_NATIVE_U32) {
            prk_call_fn_u32_f64_i32_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_I32 &&
            signature->parameter_types[2] == PRK_NATIVE_F64) {
            prk_call_fn_u32_f64_i32_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_U32 &&
            signature->parameter_types[2] == PRK_NATIVE_I32) {
            prk_call_fn_u32_f64_u32_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_U32 &&
            signature->parameter_types[2] == PRK_NATIVE_U32) {
            prk_call_fn_u32_f64_u32_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_U32 &&
            signature->parameter_types[2] == PRK_NATIVE_F64) {
            prk_call_fn_u32_f64_u32_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_F64 &&
            signature->parameter_types[2] == PRK_NATIVE_I32) {
            prk_call_fn_u32_f64_f64_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_F64 &&
            signature->parameter_types[2] == PRK_NATIVE_U32) {
            prk_call_fn_u32_f64_f64_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_U32 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_F64 &&
            signature->parameter_types[2] == PRK_NATIVE_F64) {
            prk_call_fn_u32_f64_f64_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 0) {
            prk_call_fn_f64_none(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 1 &&
            signature->parameter_types[0] == PRK_NATIVE_I32) {
            prk_call_fn_f64_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 1 &&
            signature->parameter_types[0] == PRK_NATIVE_U32) {
            prk_call_fn_f64_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 1 &&
            signature->parameter_types[0] == PRK_NATIVE_F64) {
            prk_call_fn_f64_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 1 &&
            signature->parameter_types[0] == PRK_NATIVE_BYTES) {
            prk_call_fn_f64_bytes(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 1 &&
            signature->parameter_types[0] == PRK_NATIVE_OUT_BYTES) {
            prk_call_fn_f64_out_bytes(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 1 &&
            signature->parameter_types[0] == PRK_NATIVE_INOUT_BYTES) {
            prk_call_fn_f64_inout_bytes(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_I32) {
            prk_call_fn_f64_i32_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_U32) {
            prk_call_fn_f64_i32_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_F64) {
            prk_call_fn_f64_i32_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_BYTES) {
            prk_call_fn_f64_i32_bytes(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_OUT_BYTES) {
            prk_call_fn_f64_i32_out_bytes(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 &&
            signature->parameter_types[1] == PRK_NATIVE_INOUT_BYTES) {
            prk_call_fn_f64_i32_inout_bytes(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_I32) {
            prk_call_fn_f64_u32_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_U32) {
            prk_call_fn_f64_u32_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_F64) {
            prk_call_fn_f64_u32_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_BYTES) {
            prk_call_fn_f64_u32_bytes(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_OUT_BYTES) {
            prk_call_fn_f64_u32_out_bytes(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 &&
            signature->parameter_types[1] == PRK_NATIVE_INOUT_BYTES) {
            prk_call_fn_f64_u32_inout_bytes(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_I32) {
            prk_call_fn_f64_f64_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_U32) {
            prk_call_fn_f64_f64_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_F64) {
            prk_call_fn_f64_f64_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_BYTES) {
            prk_call_fn_f64_f64_bytes(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_OUT_BYTES) {
            prk_call_fn_f64_f64_out_bytes(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 &&
            signature->parameter_types[1] == PRK_NATIVE_INOUT_BYTES) {
            prk_call_fn_f64_f64_inout_bytes(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_BYTES && signature->parameter_types[1] == PRK_NATIVE_I32) {
            prk_call_fn_f64_bytes_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_BYTES && signature->parameter_types[1] == PRK_NATIVE_U32) {
            prk_call_fn_f64_bytes_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_BYTES && signature->parameter_types[1] == PRK_NATIVE_F64) {
            prk_call_fn_f64_bytes_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_OUT_BYTES && signature->parameter_types[1] == PRK_NATIVE_I32) {
            prk_call_fn_f64_out_bytes_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_OUT_BYTES && signature->parameter_types[1] == PRK_NATIVE_U32) {
            prk_call_fn_f64_out_bytes_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_OUT_BYTES && signature->parameter_types[1] == PRK_NATIVE_F64) {
            prk_call_fn_f64_out_bytes_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_INOUT_BYTES &&
            signature->parameter_types[1] == PRK_NATIVE_I32) {
            prk_call_fn_f64_inout_bytes_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_INOUT_BYTES &&
            signature->parameter_types[1] == PRK_NATIVE_U32) {
            prk_call_fn_f64_inout_bytes_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 2 &&
            signature->parameter_types[0] == PRK_NATIVE_INOUT_BYTES &&
            signature->parameter_types[1] == PRK_NATIVE_F64) {
            prk_call_fn_f64_inout_bytes_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_I32 &&
            signature->parameter_types[2] == PRK_NATIVE_I32) {
            prk_call_fn_f64_i32_i32_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_I32 &&
            signature->parameter_types[2] == PRK_NATIVE_U32) {
            prk_call_fn_f64_i32_i32_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_I32 &&
            signature->parameter_types[2] == PRK_NATIVE_F64) {
            prk_call_fn_f64_i32_i32_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_U32 &&
            signature->parameter_types[2] == PRK_NATIVE_I32) {
            prk_call_fn_f64_i32_u32_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_U32 &&
            signature->parameter_types[2] == PRK_NATIVE_U32) {
            prk_call_fn_f64_i32_u32_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_U32 &&
            signature->parameter_types[2] == PRK_NATIVE_F64) {
            prk_call_fn_f64_i32_u32_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_F64 &&
            signature->parameter_types[2] == PRK_NATIVE_I32) {
            prk_call_fn_f64_i32_f64_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_F64 &&
            signature->parameter_types[2] == PRK_NATIVE_U32) {
            prk_call_fn_f64_i32_f64_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_I32 && signature->parameter_types[1] == PRK_NATIVE_F64 &&
            signature->parameter_types[2] == PRK_NATIVE_F64) {
            prk_call_fn_f64_i32_f64_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_I32 &&
            signature->parameter_types[2] == PRK_NATIVE_I32) {
            prk_call_fn_f64_u32_i32_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_I32 &&
            signature->parameter_types[2] == PRK_NATIVE_U32) {
            prk_call_fn_f64_u32_i32_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_I32 &&
            signature->parameter_types[2] == PRK_NATIVE_F64) {
            prk_call_fn_f64_u32_i32_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_U32 &&
            signature->parameter_types[2] == PRK_NATIVE_I32) {
            prk_call_fn_f64_u32_u32_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_U32 &&
            signature->parameter_types[2] == PRK_NATIVE_U32) {
            prk_call_fn_f64_u32_u32_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_U32 &&
            signature->parameter_types[2] == PRK_NATIVE_F64) {
            prk_call_fn_f64_u32_u32_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_F64 &&
            signature->parameter_types[2] == PRK_NATIVE_I32) {
            prk_call_fn_f64_u32_f64_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_F64 &&
            signature->parameter_types[2] == PRK_NATIVE_U32) {
            prk_call_fn_f64_u32_f64_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_U32 && signature->parameter_types[1] == PRK_NATIVE_F64 &&
            signature->parameter_types[2] == PRK_NATIVE_F64) {
            prk_call_fn_f64_u32_f64_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_I32 &&
            signature->parameter_types[2] == PRK_NATIVE_I32) {
            prk_call_fn_f64_f64_i32_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_I32 &&
            signature->parameter_types[2] == PRK_NATIVE_U32) {
            prk_call_fn_f64_f64_i32_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_I32 &&
            signature->parameter_types[2] == PRK_NATIVE_F64) {
            prk_call_fn_f64_f64_i32_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_U32 &&
            signature->parameter_types[2] == PRK_NATIVE_I32) {
            prk_call_fn_f64_f64_u32_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_U32 &&
            signature->parameter_types[2] == PRK_NATIVE_U32) {
            prk_call_fn_f64_f64_u32_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_U32 &&
            signature->parameter_types[2] == PRK_NATIVE_F64) {
            prk_call_fn_f64_f64_u32_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_F64 &&
            signature->parameter_types[2] == PRK_NATIVE_I32) {
            prk_call_fn_f64_f64_f64_i32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_F64 &&
            signature->parameter_types[2] == PRK_NATIVE_U32) {
            prk_call_fn_f64_f64_f64_u32(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
        if (signature->return_type == PRK_NATIVE_F64 && signature->parameter_count == 3 &&
            signature->parameter_types[0] == PRK_NATIVE_F64 && signature->parameter_types[1] == PRK_NATIVE_F64 &&
            signature->parameter_types[2] == PRK_NATIVE_F64) {
            prk_call_fn_f64_f64_f64_f64(symbol, arguments, buffers, out_result);
            dispatched = 1;
        }
    }
    if (!failed && dispatched) {
        size_t total = 0;
        int has_output = 0;
        for (size_t index = 0; index < signature->parameter_count; ++index) {
            if (prk_is_native_output_buffer_type(signature->parameter_types[index])) {
                total += (size_t)buffers[index].length;
                has_output = 1;
            }
        }
        if (has_output) {
            out_result->output = (unsigned char*)malloc(total + 1);
            if (out_result->output == NULL) {
                failed = 1;
            } else {
                size_t written = 0;
                for (size_t index = 0; index < signature->parameter_count; ++index) {
                    if (prk_is_native_output_buffer_type(signature->parameter_types[index])) {
                        memcpy(out_result->output + written, buffers[index].data, (size_t)buffers[index].length);
                        written += (size_t)buffers[index].length;
                    }
                }
                out_result->output[written] = '\0';
                out_result->output_length = written;
            }
        }
        out_result->return_type = signature->return_type;
    }
    for (size_t index = 0; index < PRK_NATIVE_MAX_PARAMETERS; ++index) {
        free(owned[index]);
    }
    if (failed) {
        snprintf(out_result->message, sizeof out_result->message, "out of memory");
        return -1;
    }
    return dispatched ? 0 : -1;
}
