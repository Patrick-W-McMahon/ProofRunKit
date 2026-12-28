/**
 * @file prk_lua_group.c
 * @brief prk.add_native_group for Lua test scripts: one test per named case of a native group (prk_group.h).
 *
 *   prk.add_native_group{library = "./build/libmath.so", export = "math_cases",
 *                        cases = {"adds", "rounds down"}, timeout_ms = 5000}
 *
 * A malformed group is an error while the script loads. What happens when a case runs is in prk_script_group.c.
 */
#include <string.h>

#include "lauxlib.h"
#include "prk_lua_internal.h"
#include "prk_script_group.h"

/** @brief Test body of one case: upvalue 1 is the group, upvalue 2 the case index. Scripts never see it. */
static int prk_lua_run_group_case(lua_State* state) {
    const PrkLuaScript* const script = prk_find_lua_script(state);
    PrkScriptGroup* const group = (PrkScriptGroup*)lua_touserdata(state, lua_upvalueindex(1));
    const size_t index = (size_t)lua_tointeger(state, lua_upvalueindex(2));
    char text[PRK_SCRIPT_GROUP_TEXT_CAPACITY];
    uint32_t assertion_count = 0;
    int has_result = 0;
    const PrkScriptCallResult result = prk_run_script_group_case(
        group, index, &script->host, script->deadline_ms, text, sizeof text, &has_result, &assertion_count);
    if (has_result) {
        prk_set_planned_test_assertion_count(script->plan, assertion_count);
    }
    if (result == PRK_SCRIPT_CALL_OK) {
        return 0;
    }
    return prk_raise_lua_error_object(
        state, result == PRK_SCRIPT_CALL_SKIPPED ? PRK_LUA_SKIP_TYPE : PRK_LUA_ASSERTION_ERROR_TYPE, text);
}

/** @brief Reads the string at the top of the stack; NUL bytes inside are refused, they would shorten it. */
static const char* prk_read_lua_group_text(lua_State* state, const char* what) {
    if (lua_type(state, -1) != LUA_TSTRING || strlen(lua_tostring(state, -1)) != lua_rawlen(state, -1)) {
        luaL_error(state, "prk.add_native_group: %s must be a string without NUL", what);
    }
    return lua_tostring(state, -1);
}

/** @brief Rejects unknown option keys. */
static void prk_check_lua_group_keys(lua_State* state) {
    static const char* const known[] = {"library", "export", "cases", "timeout_ms"};
    lua_pushnil(state);
    while (lua_next(state, 1) != 0) {
        const char* const key = lua_type(state, -2) == LUA_TSTRING ? lua_tostring(state, -2) : "(non-string key)";
        int is_known = 0;
        for (size_t index = 0; index < sizeof known / sizeof known[0]; ++index) {
            is_known |= strcmp(key, known[index]) == 0;
        }
        if (!is_known) {
            luaL_error(state, "prk.add_native_group: unknown option '%s'", key);
        }
        lua_pop(state, 1);
    }
}

/** @brief Reads options.cases, an array without extra keys. The names stay on the stack. @return Their count. */
static size_t prk_read_lua_group_cases(lua_State* state, const char** out_names) {
    if (lua_getfield(state, 1, "cases") != LUA_TTABLE) {
        luaL_error(state, "prk.add_native_group: cases must be an array of case names");
    }
    const int cases = lua_gettop(state);
    const size_t count = (size_t)lua_rawlen(state, cases);
    size_t key_count = 0;
    lua_pushnil(state);
    while (lua_next(state, cases) != 0) {
        ++key_count;
        lua_pop(state, 1);
    }
    if (key_count != count) {
        luaL_error(state, "prk.add_native_group: cases must be an array of case names without gaps");
    }
    if (count > PRK_SCRIPT_GROUP_MAX_CASES) {
        luaL_error(state, "prk.add_native_group: a group can have at most %d cases", PRK_SCRIPT_GROUP_MAX_CASES);
    }
    luaL_checkstack(state, (int)count + 8, "too many cases");
    for (size_t index = 0; index < count; ++index) {
        lua_rawgeti(state, cases, (lua_Integer)index + 1);
        out_names[index] = prk_read_lua_group_text(state, "a case name");
    }
    return count;
}

/** @brief Reads options.timeout_ms. @return The timeout, or 0 when it is not given. */
static uint64_t prk_read_lua_group_timeout(lua_State* state) {
    int is_integer = 1;
    lua_Integer timeout = 0;
    if (lua_getfield(state, 1, "timeout_ms") != LUA_TNIL) {
        timeout = lua_tointegerx(state, -1, &is_integer);
        is_integer = is_integer && timeout > 0 && timeout <= (lua_Integer)PRK_PROCESS_MAX_TIMEOUT_MS;
    }
    if (!is_integer) {
        luaL_error(state, "prk.add_native_group: timeout_ms must be a positive integer up to one day");
    }
    return (uint64_t)timeout;
}

/** @brief Registers one case as a test of the script. The group outlives it, also when this raises an error. */
static void prk_register_lua_group_case(lua_State* state, PrkLuaScript* script, PrkScriptGroup* group, size_t index,
                                        uint64_t timeout_ms) {
    const char* const name = prk_get_script_group_case_name(group, index);
    int is_selected = 0;
    lua_pushlightuserdata(state, group);
    lua_pushinteger(state, (lua_Integer)index);
    lua_pushcclosure(state, &prk_lua_run_group_case, 2);
    const PrkScriptFunction body = (PrkScriptFunction)luaL_ref(state, LUA_REGISTRYINDEX);
    const PrkPlannedTestOptions planned = {name, body, NULL, 0, timeout_ms, NULL};
    const PrkStatus status = prk_add_planned_test(script->plan, script->loading_registry, &planned, &is_selected);
    if (status != PRK_STATUS_OK) {
        script->registration_status = status;
        luaL_error(state, "could not register test '%s': %s", name, prk_get_status_name(status));
    }
    if (is_selected) {
        prk_select_script_group_case(group, index);
    }
}

/** @brief prk.add_native_group(options). */
static int prk_lua_add_native_group(lua_State* state) {
    PrkLuaScript* const script = prk_require_loading_lua_script(state, "prk.add_native_group");
    luaL_checktype(state, 1, LUA_TTABLE);
    lua_settop(state, 1);
    prk_check_lua_group_keys(state);
    lua_getfield(state, 1, "library");
    const char* const library = prk_read_lua_group_text(state, "library");
    lua_getfield(state, 1, "export");
    const char* const export_name = prk_read_lua_group_text(state, "export");
    const uint64_t timeout_ms = prk_read_lua_group_timeout(state);
    const char* names[PRK_SCRIPT_GROUP_MAX_CASES];
    const size_t count = prk_read_lua_group_cases(state, names);
    char problem[PRK_SCRIPT_GROUP_PROBLEM_CAPACITY];
    PrkScriptGroup* const group = prk_add_script_group(&script->native_groups, library, export_name, names, count,
                                                       timeout_ms, problem, sizeof problem);
    if (group == NULL) {
        return luaL_error(state, "prk.add_native_group: %s", problem);
    }
    for (size_t index = 0; index < count; ++index) {
        prk_register_lua_group_case(state, script, group, index, timeout_ms);
    }
    return 0;
}

int prk_add_lua_group_api(lua_State* state) {
    lua_pushcfunction(state, &prk_lua_add_native_group);
    lua_setfield(state, -2, "add_native_group");
    return 0;
}
