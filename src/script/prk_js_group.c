/**
 * @file prk_js_group.c
 * @brief prk.addNativeGroup for JavaScript test scripts, the camelCase twin of prk.add_native_group in
 *        prk_lua_group.c: one test per named case of a native group (prk_group.h).
 *
 *   prk.addNativeGroup({library: './build/libmath.so', export: 'math_cases',
 *                       cases: ['adds', 'rounds down'], timeoutMs: 5000});
 *
 * A malformed group throws while the script loads. What happens when a case runs is in prk_script_group.c.
 */
#include <string.h>

#include "prk_js_internal.h"
#include "prk_script_group.h"

/** @brief Name used in every error of this file. */
#define PRK_JS_GROUP_API "prk.addNativeGroup"

/** @brief Options of one call. The strings are borrowed from JavaScript. */
typedef struct PrkJsGroupOptions {
    const char* library;
    const char* export_name;
    const char* case_names[PRK_SCRIPT_GROUP_MAX_CASES];
    size_t case_count;
    uint64_t timeout_ms;
} PrkJsGroupOptions;

/** @brief Throws the kind of error that prk.failTest or prk.skipTest throws, without calling the script's prk. */
static JSValue prk_throw_js_group_outcome(JSContext* context, const char* kind, const char* text) {
    JSValue error = JS_NewError(context);
    if (JS_IsException(error)) {
        return error;
    }
    if (JS_DefinePropertyValueStr(context, error, "message", JS_NewString(context, text), JS_PROP_C_W_E) < 0 ||
        JS_DefinePropertyValueStr(context, error, "__prkKind", JS_NewString(context, kind), JS_PROP_C_W_E) < 0) {
        JS_FreeValue(context, error);
        return JS_EXCEPTION;
    }
    return JS_Throw(context, error);
}

/** @brief Test body of one case: @p magic is the case index, data[0] the group number. Scripts never see it. */
static JSValue prk_js_run_group_case(JSContext* context, JSValueConst this_value, int argc, JSValueConst* argv,
                                     int magic, JSValue* data) {
    (void)this_value;
    (void)argc;
    (void)argv;
    const PrkJsScript* const script = prk_find_js_script(context);
    uint32_t number = 0;
    if (JS_ToUint32(context, &number, data[0]) != 0) {
        return JS_EXCEPTION;
    }
    PrkScriptGroup* const group = prk_find_script_group(script->native_groups, number);
    if (group == NULL) {
        return JS_ThrowInternalError(context, PRK_JS_GROUP_API ": the group is gone");
    }
    char text[PRK_SCRIPT_GROUP_TEXT_CAPACITY];
    uint32_t assertion_count = 0;
    int has_result = 0;
    const PrkScriptCallResult result = prk_run_script_group_case(group, (size_t)magic, &script->host,
                                                                 script->deadline_ms, text, sizeof text, &has_result,
                                                                 &assertion_count);
    if (has_result) {
        prk_set_planned_test_assertion_count(script->plan, assertion_count);
    }
    if (result == PRK_SCRIPT_CALL_OK) {
        return JS_UNDEFINED;
    }
    return prk_throw_js_group_outcome(context, result == PRK_SCRIPT_CALL_SKIPPED ? "skip" : "failure", text);
}

/** @brief Converts and frees @p value. @return The text, or NULL with an exception pending. */
static const char* prk_take_js_group_text(JSContext* context, JSValue value, const char* what) {
    size_t length = 0;
    const char* text = JS_IsString(value) ? JS_ToCStringLen(context, &length, value) : NULL;
    const int is_text = JS_IsString(value);
    const int is_failed = JS_IsException(value) || (is_text && text == NULL);
    JS_FreeValue(context, value);
    if (is_failed) {
        return NULL;
    }
    if (text == NULL || strlen(text) != length) {
        JS_FreeCString(context, text);
        JS_ThrowTypeError(context, PRK_JS_GROUP_API ": %s must be a string without NUL", what);
        return NULL;
    }
    return text;
}

/** @brief Reads options.cases. @return 0, or -1 with an exception pending. */
static int prk_read_js_group_cases(JSContext* context, JSValueConst options, PrkJsGroupOptions* out) {
    JSValue cases = JS_GetPropertyStr(context, options, "cases");
    int64_t length = 0;
    int status = JS_IsException(cases) ? -1 : 0;
    if (status == 0 && !JS_IsArray(cases)) {
        JS_ThrowTypeError(context, PRK_JS_GROUP_API ": cases must be an array of case names");
        status = -1;
    }
    if (status == 0) {
        status = JS_GetLength(context, cases, &length) != 0 ? -1 : 0;
    }
    if (status == 0 && length > PRK_SCRIPT_GROUP_MAX_CASES) {
        JS_ThrowRangeError(context, PRK_JS_GROUP_API ": a group can have at most %d cases", PRK_SCRIPT_GROUP_MAX_CASES);
        status = -1;
    }
    for (int64_t index = 0; status == 0 && index < length; ++index) {
        const char* const name =
            prk_take_js_group_text(context, JS_GetPropertyInt64(context, cases, index), "a case name");
        if (name == NULL) {
            status = -1;
        } else {
            out->case_names[out->case_count++] = name;
        }
    }
    JS_FreeValue(context, cases);
    return status;
}

/**
 * @brief Reads options.timeoutMs (0 when it is not given). @return 0, or -1 with an exception pending.
 *
 * The range is checked first: converting NaN, an infinity, or a number outside the integer range is undefined.
 */
static int prk_read_js_group_timeout(JSContext* context, JSValueConst options, uint64_t* out_timeout_ms) {
    JSValue timeout = JS_GetPropertyStr(context, options, "timeoutMs");
    double requested = 0.0;
    uint64_t timeout_ms = 0;
    int status = JS_IsException(timeout) ? -1 : 0;
    if (status == 0 && !JS_IsUndefined(timeout)) {
        const int is_in_range = JS_IsNumber(timeout) && JS_ToFloat64(context, &requested, timeout) == 0 &&
                                requested >= 1.0 && requested <= (double)PRK_PROCESS_MAX_TIMEOUT_MS;
        timeout_ms = is_in_range ? (uint64_t)requested : 0;
        if (!is_in_range || (double)timeout_ms != requested) {
            JS_ThrowRangeError(context, PRK_JS_GROUP_API ": timeoutMs must be a positive integer up to one day");
            status = -1;
        }
    }
    JS_FreeValue(context, timeout);
    *out_timeout_ms = status == 0 ? timeout_ms : 0;
    return status;
}

/** @brief Reads all options. The caller releases @p out in every case. @return 0, or -1 with an exception pending. */
static int prk_read_js_group_options(JSContext* context, JSValueConst options, PrkJsGroupOptions* out) {
    static const char* const known[] = {"library", "export", "cases", "timeoutMs", NULL};
    if (prk_check_js_option_keys(context, options, known, PRK_JS_GROUP_API) != 0) {
        return -1;
    }
    out->library = prk_take_js_group_text(context, JS_GetPropertyStr(context, options, "library"), "library");
    if (out->library == NULL) {
        return -1;
    }
    out->export_name = prk_take_js_group_text(context, JS_GetPropertyStr(context, options, "export"), "export");
    if (out->export_name == NULL || prk_read_js_group_timeout(context, options, &out->timeout_ms) != 0) {
        return -1;
    }
    return prk_read_js_group_cases(context, options, out);
}

/** @brief Frees the borrowed strings. */
static void prk_release_js_group_options(JSContext* context, PrkJsGroupOptions* options) {
    for (size_t index = 0; index < options->case_count; ++index) {
        JS_FreeCString(context, options->case_names[index]);
    }
    JS_FreeCString(context, options->library);
    JS_FreeCString(context, options->export_name);
}

/** @brief Registers one case as a test of the script. @return 0, or -1 with an exception pending. */
static int prk_register_js_group_case(JSContext* context, PrkScriptGroup* group, size_t index, uint64_t timeout_ms) {
    PrkJsScript* const script = prk_find_js_script(context);
    const char* const name = prk_get_script_group_case_name(group, index);
    JSValue number = JS_NewUint32(context, prk_get_script_group_number(group));
    JSValue function = JS_NewCFunctionData(context, &prk_js_run_group_case, 0, (int)index, 1, &number);
    PrkScriptFunction body = 0;
    if (JS_IsException(function)) {
        return -1;
    }
    const int is_stored = prk_store_js_function(script, function, &body);
    JS_FreeValue(context, function); /* The slot holds its own reference. */
    if (!is_stored) {
        JS_ThrowOutOfMemory(context);
        return -1;
    }
    int is_selected = 0;
    const PrkPlannedTestOptions planned = {name, body, NULL, 0, timeout_ms, NULL};
    const PrkStatus status = prk_add_planned_test(script->plan, script->loading_registry, &planned, &is_selected);
    if (status != PRK_STATUS_OK) {
        script->registration_status = status;
        JS_ThrowTypeError(context, "could not register test '%s': %s", name, prk_get_status_name(status));
        return -1;
    }
    if (is_selected) {
        prk_select_script_group_case(group, index);
    }
    return 0;
}

/** @brief prk.addNativeGroup(options). */
static JSValue prk_js_add_native_group(JSContext* context, JSValueConst this_value, int argc, JSValueConst* argv) {
    (void)this_value;
    PrkJsScript* const script = prk_find_js_script(context);
    if (!prk_require_loading_js_script(context, PRK_JS_GROUP_API)) {
        return JS_EXCEPTION;
    }
    if (argc < 1 || !JS_IsObject(argv[0])) {
        return JS_ThrowTypeError(context, PRK_JS_GROUP_API "(options) needs an options object");
    }
    PrkJsGroupOptions options;
    memset(&options, 0, sizeof options);
    int status = prk_read_js_group_options(context, argv[0], &options);
    PrkScriptGroup* group = NULL;
    if (status == 0) {
        char problem[PRK_SCRIPT_GROUP_PROBLEM_CAPACITY];
        group = prk_add_script_group(&script->native_groups, options.library, options.export_name, options.case_names,
                                     options.case_count, options.timeout_ms, problem, sizeof problem);
        if (group == NULL) {
            JS_ThrowTypeError(context, PRK_JS_GROUP_API ": %s", problem);
            status = -1;
        }
    }
    for (size_t index = 0; status == 0 && index < options.case_count; ++index) {
        status = prk_register_js_group_case(context, group, index, options.timeout_ms);
    }
    prk_release_js_group_options(context, &options);
    return status == 0 ? JS_UNDEFINED : JS_EXCEPTION;
}

int prk_add_js_group_api(JSContext* context, JSValueConst prk) {
    JSValue function = JS_NewCFunction(context, &prk_js_add_native_group, "addNativeGroup", 1);
    if (JS_IsException(function)) {
        return -1;
    }
    return JS_SetPropertyStr(context, prk, "addNativeGroup", function) < 0 ? -1 : 0;
}
