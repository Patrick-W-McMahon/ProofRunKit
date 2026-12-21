/**
 * @file prk_lua_native.c
 * @brief prk.call_native for Lua test scripts (#136): calls a declared export of a test-owned shared library in
 *        the isolated fixture runner.
 *
 *   local result = prk.call_native{library = "./build/libfixture.so", export = "fixture_add",
 *                                  signature = "i32(i32, i32)", args = {2, 3}, timeout_ms = 5000}
 *   result.ok, result.status, result.value, result.output, result.message, result.elapsed_ms
 *
 * Every outcome is returned, never raised (except malformed options), so a test asserts result.status itself;
 * every status other than "ok" means the call failed.
 */
#include <stdlib.h>
#include <string.h>

#include "lauxlib.h"
#include "prk_lua_internal.h"
#include "proofrunkit/prk_native_fixture.h"

/** @brief A raw Lua argument before it is matched to the declared parameter type. */
typedef struct PrkLuaNativeRawArgument {
    int is_string;
    int is_number;
    int is_integer;
    lua_Integer integer;
    lua_Number number;
    const char* bytes;
    size_t byte_count;
} PrkLuaNativeRawArgument;

/** @brief Rejects unknown option keys. */
static void prk_check_lua_native_option_keys(lua_State* state, int options) {
    static const char* const known[] = {"library", "export", "signature", "args", "timeout_ms", NULL};
    lua_pushnil(state);
    while (lua_next(state, options) != 0) {
        const char* const key = lua_type(state, -2) == LUA_TSTRING ? lua_tostring(state, -2) : NULL;
        int is_known = 0;
        for (size_t index = 0; key != NULL && known[index] != NULL; ++index) {
            is_known |= strcmp(key, known[index]) == 0;
        }
        if (!is_known) {
            luaL_error(state, "prk.call_native: unknown option '%s'", key != NULL ? key : "(non-string key)");
        }
        lua_pop(state, 1);
    }
}

/** @brief Reads a required string option. */
static const char* prk_read_lua_native_string(lua_State* state, int options, const char* key) {
    if (lua_getfield(state, options, key) != LUA_TSTRING) {
        luaL_error(state, "prk.call_native: %s must be a string", key);
    }
    const char* const text = lua_tostring(state, -1);
    lua_pop(state, 1);
    return text;
}

/** @brief Reads the args sequence into @p raw. @return The count. */
static size_t prk_read_lua_native_raw_arguments(lua_State* state, int options, PrkLuaNativeRawArgument* raw,
                                                size_t capacity) {
    const int type = lua_getfield(state, options, "args");
    if (type == LUA_TNIL) {
        lua_pop(state, 1);
        return 0;
    }
    if (type != LUA_TTABLE) {
        luaL_error(state, "prk.call_native: args must be a sequence");
    }
    const size_t count = (size_t)luaL_len(state, -1);
    if (count > capacity) {
        luaL_error(state, "prk.call_native: at most %d args are supported", (int)capacity);
    }
    for (size_t index = 0; index < count; ++index) {
        lua_geti(state, -1, (lua_Integer)index + 1);
        PrkLuaNativeRawArgument* const item = &raw[index];
        memset(item, 0, sizeof *item);
        if (lua_type(state, -1) == LUA_TSTRING) {
            item->is_string = 1;
            item->bytes = lua_tolstring(state, -1, &item->byte_count);
        } else if (lua_type(state, -1) == LUA_TNUMBER) {
            item->is_number = 1;
            item->number = lua_tonumber(state, -1);
            item->integer = lua_tointegerx(state, -1, &item->is_integer);
        } else {
            luaL_error(state, "prk.call_native: args[%d] must be a number or a string", (int)index + 1);
        }
        lua_pop(state, 1);
    }
    lua_pop(state, 1);
    return count;
}

/**
 * @brief Matches raw arguments to the declared parameter types.
 * @return NULL on success, else an error text (raised by the caller). When the signature does not parse, the
 *         arguments are left untyped so the call itself reports unsupported_signature.
 */
static const char* prk_match_lua_native_arguments(const char* signature, const PrkLuaNativeRawArgument* raw,
                                                  size_t count, PrkNativeArgument* out_arguments) {
    PrkNativeSignature parsed;
    const int is_parsed = prk_parse_native_signature(signature, &parsed, NULL);
    for (size_t index = 0; index < count; ++index) {
        PrkNativeArgument* const argument = &out_arguments[index];
        memset(argument, 0, sizeof *argument);
        const PrkNativeType declared =
            is_parsed && index < parsed.parameter_count ? parsed.parameter_types[index] : PRK_NATIVE_VOID;
        argument->type = declared;
        if (declared == PRK_NATIVE_BYTES || declared == PRK_NATIVE_INOUT_BYTES) {
            if (!raw[index].is_string) {
                return "bytes and inout_bytes arguments must be strings";
            }
            argument->bytes = (const unsigned char*)raw[index].bytes;
            argument->byte_count = raw[index].byte_count;
        } else if (declared == PRK_NATIVE_F64) {
            if (!raw[index].is_number) {
                return "f64 arguments must be numbers";
            }
            argument->real = (double)raw[index].number;
        } else if (declared == PRK_NATIVE_VOID && raw[index].is_string) {
            argument->type = PRK_NATIVE_BYTES;
            argument->bytes = (const unsigned char*)raw[index].bytes;
            argument->byte_count = raw[index].byte_count;
        } else {
            if (!raw[index].is_integer) {
                return "i32, u32, and out_bytes arguments must be integers";
            }
            argument->integer = (int64_t)raw[index].integer;
        }
    }
    return NULL;
}

/** @brief Pushes the result table. */
static void prk_push_lua_native_result(lua_State* state, const PrkNativeCallResult* result) {
    lua_createtable(state, 0, 6);
    lua_pushboolean(state, result->status == PRK_NATIVE_OK);
    lua_setfield(state, -2, "ok");
    lua_pushstring(state, prk_get_native_call_status_name(result->status));
    lua_setfield(state, -2, "status");
    if (result->status == PRK_NATIVE_OK && result->return_type == PRK_NATIVE_F64) {
        lua_pushnumber(state, (lua_Number)result->real_return);
        lua_setfield(state, -2, "value");
    } else if (result->status == PRK_NATIVE_OK && result->return_type != PRK_NATIVE_VOID) {
        lua_pushinteger(state, (lua_Integer)result->integer_return);
        lua_setfield(state, -2, "value");
    }
    if (result->status == PRK_NATIVE_OK && result->output != NULL) {
        lua_pushlstring(state, (const char*)result->output, result->output_length);
        lua_setfield(state, -2, "output");
    }
    lua_pushstring(state, result->message);
    lua_setfield(state, -2, "message");
    lua_pushinteger(state, (lua_Integer)result->elapsed_ms);
    lua_setfield(state, -2, "elapsed_ms");
}

/** @brief prk.call_native(options) -> result table. */
static int prk_lua_call_native(lua_State* state) {
    const PrkLuaScript* const script = prk_find_lua_script(state);
    luaL_checktype(state, 1, LUA_TTABLE);
    if (script->host.process_runner.spawn_process == NULL) {
        return luaL_error(state, "prk.call_native: process spawn is not available in this host");
    }
    prk_check_lua_native_option_keys(state, 1);
    const char* const library = prk_read_lua_native_string(state, 1, "library");
    const char* const export_name = prk_read_lua_native_string(state, 1, "export");
    const char* const signature = prk_read_lua_native_string(state, 1, "signature");
    PrkLuaNativeRawArgument raw[PRK_NATIVE_MAX_PARAMETERS + 1];
    PrkNativeArgument arguments[PRK_NATIVE_MAX_PARAMETERS + 1];
    const size_t count = prk_read_lua_native_raw_arguments(state, 1, raw, PRK_NATIVE_MAX_PARAMETERS + 1);
    const char* const problem = prk_match_lua_native_arguments(signature, raw, count, arguments);
    if (problem != NULL) {
        return luaL_error(state, "prk.call_native: %s", problem);
    }
    uint64_t timeout_ms = 0;
    lua_getfield(state, 1, "timeout_ms");
    if (!lua_isnil(state, -1)) {
        int is_integer = 0;
        const lua_Integer value = lua_tointegerx(state, -1, &is_integer);
        if (!is_integer || value <= 0) {
            return luaL_error(state, "prk.call_native: timeout_ms must be a positive integer");
        }
        timeout_ms = (uint64_t)value;
    }
    lua_pop(state, 1);
    const uint64_t now = script->host.read_monotonic_milliseconds != NULL
                             ? script->host.read_monotonic_milliseconds(script->host.host_state)
                             : 0;
    timeout_ms = prk_cap_script_process_timeout_ms(timeout_ms != 0 ? timeout_ms : PRK_NATIVE_DEFAULT_TIMEOUT_MS,
                                                   script->deadline_ms, now);
    char runner_path[4096];
    if (!prk_find_running_executable_path(runner_path, sizeof runner_path)) {
        return luaL_error(state, "prk.call_native: cannot find the running executable for the isolated runner");
    }
    PrkNativeCallResult result;
    memset(&result, 0, sizeof result);
    const PrkStatus status = prk_call_native_fixture(script->host.process_runner, runner_path, library, export_name,
                                                     signature, arguments, count, timeout_ms, &result);
    if (status != PRK_STATUS_OK) {
        prk_release_native_call_result(&result);
        return luaL_error(state, "prk.call_native: %s", prk_get_status_name(status));
    }
    prk_push_lua_native_result(state, &result);
    prk_release_native_call_result(&result);
    return 1;
}

int prk_add_lua_native_api(lua_State* state) {
    lua_pushcfunction(state, &prk_lua_call_native);
    lua_setfield(state, -2, "call_native");
    return 0;
}
