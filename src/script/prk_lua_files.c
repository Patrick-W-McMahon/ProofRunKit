/**
 * @file prk_lua_files.c
 * @brief prk.list_files and prk.glob for Lua test scripts (#148).
 *
 *   local files = prk.list_files("src", {recursive = true, pattern = "*.c", include_directories = false})
 *   local matches = prk.glob("src/sub/*.c", {include_directories = false})
 *
 * Directory enumeration goes strictly through PrkScriptHost.list_directory, collecting matching
 * entries into a C buffer (owned by a Lua userdata with __gc) before pushing Lua strings so no
 * Lua longjmp can unwind across host C++ frames.
 */
#include <stdlib.h>
#include <string.h>

#include "lauxlib.h"
#include "prk_lua_internal.h"

/** @brief Registry name of the userdata owning the collected path buffer. */
#define PRK_LUA_PATH_LIST_TYPE "prk.PathList"
/** @brief Maximum length of a static directory prefix buffer for prk.glob. */
#define PRK_GLOB_DIRECTORY_CAPACITY 4096

/** @brief Flat NUL-terminated sequence of matched paths collected during host.list_directory. */
typedef struct PrkLuaPathList {
    char* data;
    size_t length;
    size_t capacity;
    size_t entry_count;
    size_t memory_budget;
    int is_over_limit;
    const char* root_directory;
    const char* pattern;
} PrkLuaPathList;

static int prk_free_lua_path_list(lua_State* state) {
    PrkLuaPathList* const list = (PrkLuaPathList*)luaL_checkudata(state, 1, PRK_LUA_PATH_LIST_TYPE);
    free(list->data);
    list->data = NULL;
    return 0;
}

static int prk_raise_lua_dir_error(lua_State* state, const char* function_name, const char* path,
                                   PrkFileAccessStatus status) {
    if (status == PRK_FILE_ACCESS_DENIED) {
        return luaL_error(state, "%s: access denied for '%s' (only relative paths inside the working directory)",
                          function_name, path);
    }
    return luaL_error(state, "%s: '%s': %s", function_name, path, prk_get_file_access_status_name(status));
}

static void prk_check_lua_dir_option_keys(lua_State* state, int options_index, const char* const* known,
                                          const char* api_name) {
    lua_pushnil(state);
    while (lua_next(state, options_index) != 0) {
        const char* const key = lua_type(state, -2) == LUA_TSTRING ? lua_tostring(state, -2) : NULL;
        int is_known = 0;
        for (size_t index = 0; key != NULL && known[index] != NULL; ++index) {
            is_known |= strcmp(key, known[index]) == 0;
        }
        if (!is_known) {
            luaL_error(state, "%s: unknown option '%s'", api_name, key != NULL ? key : "(non-string key)");
        }
        lua_pop(state, 1);
    }
}

static int prk_read_lua_bool_option(lua_State* state, int options_index, const char* key, const char* api_name) {
    const int type = lua_getfield(state, options_index, key);
    int value = 0;
    if (type == LUA_TBOOLEAN) {
        value = lua_toboolean(state, -1);
    } else if (type != LUA_TNIL) {
        luaL_error(state, "%s: %s must be a boolean", api_name, key);
    }
    lua_pop(state, 1);
    return value;
}

static const char* prk_read_lua_pattern_option(lua_State* state, int options_index, const char* api_name) {
    const int type = lua_getfield(state, options_index, "pattern");
    const char* pattern = NULL;
    if (type == LUA_TSTRING) {
        size_t length = 0;
        pattern = lua_tolstring(state, -1, &length);
        if (memchr(pattern, '\0', length) != NULL) {
            luaL_error(state, "%s: pattern contains NUL", api_name);
        }
        if (length == 0) {
            luaL_error(state, "%s: pattern must not be empty", api_name);
        }
    } else if (type != LUA_TNIL) {
        luaL_error(state, "%s: pattern must be a string", api_name);
    }
    lua_pop(state, 1);
    return pattern;
}

/** @brief PrkReceiveDirectoryEntry sink: filters by pattern and copies into a C buffer (no Lua calls). */
static int prk_receive_lua_dir_entry(void* sink, const char* path, size_t length) {
    PrkLuaPathList* const list = (PrkLuaPathList*)sink;
    if (list->is_over_limit || path == NULL || length == 0) {
        return 0;
    }
    if (!prk_match_directory_entry(list->root_directory, list->pattern, path)) {
        return 1;
    }
    const size_t needed = list->length + length + 1;
    if (needed < list->length || needed > list->memory_budget) {
        list->is_over_limit = 1;
        return 0;
    }
    if (needed > list->capacity) {
        size_t next_capacity = list->capacity > 0 ? list->capacity : 256;
        while (next_capacity < needed) {
            next_capacity = next_capacity > list->memory_budget / 2 ? list->memory_budget : next_capacity * 2;
        }
        char* const resized = (char*)realloc(list->data, next_capacity);
        if (resized == NULL) {
            list->is_over_limit = 1;
            return 0;
        }
        list->data = resized;
        list->capacity = next_capacity;
    }
    memcpy(list->data + list->length, path, length);
    list->data[list->length + length] = '\0';
    list->length = needed;
    ++list->entry_count;
    return 1;
}

/** @brief Runs host.list_directory and pushes a Lua sequence table of matching paths. */
static int prk_run_lua_directory_list(lua_State* state, const char* api_name, const char* directory,
                                      const char* pattern, const PrkDirectoryListOptions* options,
                                      int allow_missing_root) {
    const PrkLuaScript* const script = prk_find_lua_script(state);
    if (script->host.list_directory == NULL) {
        return luaL_error(state, "%s: file access is not available in this host", api_name);
    }

    PrkLuaPathList* const list = (PrkLuaPathList*)lua_newuserdatauv(state, sizeof *list, 0);
    memset(list, 0, sizeof *list);
    luaL_setmetatable(state, PRK_LUA_PATH_LIST_TYPE);
    list->memory_budget = script->memory_limit > script->memory_in_use ? script->memory_limit - script->memory_in_use : 0;
    list->root_directory = directory;
    list->pattern = pattern;

    const PrkFileAccessStatus status =
        script->host.list_directory(script->host.host_state, directory, options, &prk_receive_lua_dir_entry, list);
    if (status == PRK_FILE_ACCESS_NOT_FOUND && allow_missing_root) {
        lua_newtable(state);
        return 1;
    }
    if (status != PRK_FILE_ACCESS_OK) {
        return prk_raise_lua_dir_error(state, api_name, directory, status);
    }
    if (list->is_over_limit) {
        return luaL_error(state, "%s: listing '%s' does not fit in the script memory limit", api_name, directory);
    }

    lua_createtable(state, (int)list->entry_count, 0);
    size_t offset = 0;
    lua_Integer out_index = 1;
    while (offset < list->length) {
        const char* const item = list->data + offset;
        const size_t item_len = strlen(item);
        lua_pushlstring(state, item, item_len);
        lua_rawseti(state, -2, out_index++);
        offset += item_len + 1;
    }
    return 1;
}

/** @brief prk.list_files(path [, options]) -> sequence of normalized relative path strings. */
static int prk_lua_list_files(lua_State* state) {
    size_t path_length = 0;
    const char* const path = luaL_checklstring(state, 1, &path_length);
    if (memchr(path, '\0', path_length) != NULL) {
        return luaL_error(state, "prk.list_files: path contains NUL");
    }

    PrkDirectoryListOptions options = {0, 0};
    const char* pattern = NULL;
    if (!lua_isnoneornil(state, 2)) {
        luaL_checktype(state, 2, LUA_TTABLE);
        static const char* const known[] = {"recursive", "pattern", "include_directories", NULL};
        prk_check_lua_dir_option_keys(state, 2, known, "prk.list_files");
        options.is_recursive = prk_read_lua_bool_option(state, 2, "recursive", "prk.list_files");
        options.include_directories = prk_read_lua_bool_option(state, 2, "include_directories", "prk.list_files");
        pattern = prk_read_lua_pattern_option(state, 2, "prk.list_files");
    }
    return prk_run_lua_directory_list(state, "prk.list_files", path, pattern, &options, 0);
}

/** @brief prk.glob(pattern [, options]) -> sequence of matching normalized relative path strings. */
static int prk_lua_glob(lua_State* state) {
    size_t pattern_length = 0;
    const char* const pattern = luaL_checklstring(state, 1, &pattern_length);
    if (memchr(pattern, '\0', pattern_length) != NULL) {
        return luaL_error(state, "prk.glob: pattern contains NUL");
    }

    PrkDirectoryListOptions options = {0, 0};
    if (!lua_isnoneornil(state, 2)) {
        luaL_checktype(state, 2, LUA_TTABLE);
        static const char* const known[] = {"include_directories", NULL};
        prk_check_lua_dir_option_keys(state, 2, known, "prk.glob");
        options.include_directories = prk_read_lua_bool_option(state, 2, "include_directories", "prk.glob");
    }

    char directory[PRK_GLOB_DIRECTORY_CAPACITY];
    const char* relative_pattern = NULL;
    int is_recursive = 0;
    if (!prk_split_glob_pattern(pattern, directory, sizeof directory, &relative_pattern, &is_recursive)) {
        return prk_raise_lua_dir_error(state, "prk.glob", pattern, PRK_FILE_ACCESS_DENIED);
    }
    options.is_recursive = is_recursive;
    return prk_run_lua_directory_list(state, "prk.glob", directory, relative_pattern, &options, 1);
}

int prk_add_lua_files_api(lua_State* state) {
    luaL_newmetatable(state, PRK_LUA_PATH_LIST_TYPE);
    lua_pushcfunction(state, &prk_free_lua_path_list);
    lua_setfield(state, -2, "__gc");
    lua_pop(state, 1);

    lua_pushcfunction(state, &prk_lua_list_files);
    lua_setfield(state, -2, "list_files");
    lua_pushcfunction(state, &prk_lua_glob);
    lua_setfield(state, -2, "glob");
    return 0;
}
