/**
 * @file prk_group.h
 * @brief Dependency-free C99 / C++ header for a test-owned shared library that runs several named cases in one call.
 *
 * Define cases with PRK_GROUP_TEST(function), list them with PRK_GROUP_CASE("name", function), and export the list with
 * PRK_GROUP_EXPORT(export_name, cases). A script then names the cases it wants with prk.add_native_group (Lua) or
 * prk.addNativeGroup (JavaScript); ProofRunKit runs them in one isolated process and reports each one by name.
 *
 * The export is an ordinary native fixture with the signature "i32(inout_bytes)". The buffer holds the request and
 * then the receipt, both text. Nothing runs unless the whole request is valid, and the receipt is written only after
 * the last case, so a crash in any case leaves no receipt.
 *
 *   PRKGQ1 <count>              PRKGR1 <count> <cases in the list>
 *   <name>      (per case)      case <index> <P|F|S> <assertions> <failures>
 *   end                         <name>
 *                               <message>                                     (three lines per case)
 *                               end <count>
 *
 * ProofRunKit includes this file with PRK_GROUP_PROTOCOL_ONLY to share the limits below.
 */
#ifndef PROOFRUNKIT_PRK_GROUP_H
#define PROOFRUNKIT_PRK_GROUP_H

#include <stddef.h>
#include <stdint.h>

/** @brief Size of the buffer; both sides use all of it. Full requests and receipts always fit. */
#define PRK_GROUP_BUFFER_BYTES 65536
/** @brief Most cases in one request. */
#define PRK_GROUP_MAX_CASES 128
/** @brief Most cases in one exported list. */
#define PRK_GROUP_MAX_LISTED_CASES 1024
/** @brief Longest case name in bytes. */
#define PRK_GROUP_MAX_NAME_BYTES 200
/** @brief Longest case message in bytes; longer ones are cut. */
#define PRK_GROUP_MAX_MESSAGE_BYTES 240
/** @brief First words of a request and a receipt. */
#define PRK_GROUP_REQUEST_HEADER "PRKGQ1"
#define PRK_GROUP_RECEIPT_HEADER "PRKGR1"

/* Return values of an exported group. Everything except OK means that no case ran. */
#define PRK_GROUP_OK 0
#define PRK_GROUP_BAD_REQUEST 1
#define PRK_GROUP_BAD_CASE_LIST 2
#define PRK_GROUP_OUT_OF_MEMORY 3
/** @brief Plus the index of the requested name that is not in the list. */
#define PRK_GROUP_UNKNOWN_CASE 1000
/** @brief Plus the index of the requested name that was requested before. */
#define PRK_GROUP_DUPLICATE_CASE 2000

#if !defined(PRK_GROUP_PROTOCOL_ONLY)

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/** @brief State of one running case. Every case starts with a new one; the macros below manage it. */
typedef struct PrkGroupContext {
    uint32_t assertion_count;
    uint32_t failure_count;
    int is_skipped;
    char message[PRK_GROUP_MAX_MESSAGE_BYTES + 1];
} PrkGroupContext;

/** @brief One named case, constructed with PRK_GROUP_CASE. */
typedef struct PrkGroupCase {
    const char* name;
    void (*run)(PrkGroupContext* prk_group_context);
} PrkGroupCase;

/* A case without assertions does not use its context; that is a failed case, not a compiler warning. */
#if defined(__GNUC__)
#define PRK_GROUP_MAYBE_UNUSED __attribute__((unused))
#else
#define PRK_GROUP_MAYBE_UNUSED
#endif

#define PRK_GROUP_TEST(function) static void function(PrkGroupContext* prk_group_context PRK_GROUP_MAYBE_UNUSED)
#define PRK_GROUP_CASE(name, function) \
    { name, function }

/** @brief Counts an assertion. The first failure's place and text are kept; the case goes on. Values are not shown. */
#define PRK_GROUP_EXPECT(condition) \
    ((void)prk_group_check(prk_group_context, (condition) ? 1 : 0, __FILE__, __LINE__, #condition))
/** @brief As PRK_GROUP_EXPECT, but returns from the function when the condition is false. */
#define PRK_GROUP_REQUIRE(condition)                                                                       \
    do {                                                                                                   \
        if (!prk_group_check(prk_group_context, (condition) ? 1 : 0, __FILE__, __LINE__, #condition)) {     \
            return;                                                                                        \
        }                                                                                                  \
    } while (0)
/** @brief Returns from the function and marks the case as skipped. A failure before or after this still counts. */
#define PRK_GROUP_SKIP(reason)                           \
    do {                                                 \
        prk_group_skip(prk_group_context, (reason));     \
        return;                                          \
    } while (0)

/** @brief Copies text for one receipt line: control characters become spaces, and no UTF-8 character is cut. */
static inline void prk_group_copy_message(char* out, const char* text) {
    size_t length = 0;
    while (text[length] != '\0' && length < PRK_GROUP_MAX_MESSAGE_BYTES) {
        const unsigned char byte = (unsigned char)text[length];
        out[length++] = byte < 0x20 || byte == 0x7f ? ' ' : (char)byte;
    }
    if (text[length] != '\0') {
        while (length > 0 && ((unsigned char)text[length] & 0xc0u) == 0x80u) {
            --length;
        }
    }
    out[length] = '\0';
}

/** @brief Counts a failure; the first one sets the message, also over the reason of an earlier skip. */
static inline void prk_group_fail(PrkGroupContext* context, const char* message) {
    if (context->failure_count == 0) {
        prk_group_copy_message(context->message, message);
    }
    if (context->failure_count != UINT32_MAX) {
        ++context->failure_count;
    }
}

/** @brief Counts one assertion. @return @p is_met. */
static inline int prk_group_check(PrkGroupContext* context, int is_met, const char* file, int line, const char* text) {
    if (context->assertion_count != UINT32_MAX) {
        ++context->assertion_count;
    }
    if (!is_met) {
        char message[2 * PRK_GROUP_MAX_MESSAGE_BYTES];
        const char* name = file; /* The file name is enough and does not differ between machines. */
        for (const char* cursor = file; *cursor != '\0'; ++cursor) {
            if (*cursor == '/' || *cursor == '\\') {
                name = cursor + 1;
            }
        }
        (void)snprintf(message, sizeof message, "%s:%d: expected %s", name, line, text);
        prk_group_fail(context, message);
    }
    return is_met;
}

static inline void prk_group_skip(PrkGroupContext* context, const char* reason) {
    context->is_skipped = 1;
    if (context->failure_count == 0) {
        prk_group_copy_message(context->message, reason);
    }
}

/** @brief Runs one case. A C++ exception that leaves it is a failure of that case only. */
static inline void prk_group_run_case(const PrkGroupCase* test_case, PrkGroupContext* context) {
#if defined(__cplusplus) && (defined(__cpp_exceptions) || defined(__EXCEPTIONS) || defined(_CPPUNWIND))
    try {
        test_case->run(context);
    } catch (...) {
        prk_group_fail(context, "an exception left the case");
    }
#else
    test_case->run(context);
#endif
    if (context->failure_count == 0 && !context->is_skipped && context->assertion_count == 0) {
        prk_group_copy_message(context->message, "the case made no assertion");
    }
}

/** @brief Letter of the outcome: a failure wins over a skip, and a pass needs an assertion. */
static inline char prk_group_get_outcome(const PrkGroupContext* context) {
    return context->failure_count != 0 ? 'F' : context->is_skipped ? 'S' : context->assertion_count != 0 ? 'P' : 'F';
}

/** @brief Checks a name: 1 to PRK_GROUP_MAX_NAME_BYTES bytes without control characters. */
static inline int prk_group_is_name_valid(const char* name) {
    size_t length = 0;
    if (name == NULL) {
        return 0;
    }
    for (; name[length] != '\0'; ++length) {
        if (length == PRK_GROUP_MAX_NAME_BYTES || (unsigned char)name[length] < 0x20 || name[length] == 0x7f) {
            return 0;
        }
    }
    return length > 0;
}

/** @brief Checks the exported list: complete entries with valid and different names. */
static inline int prk_group_is_case_list_valid(const PrkGroupCase* cases, size_t count) {
    if (cases == NULL || count == 0 || count > PRK_GROUP_MAX_LISTED_CASES) {
        return 0;
    }
    for (size_t index = 0; index < count; ++index) {
        if (cases[index].run == NULL || !prk_group_is_name_valid(cases[index].name)) {
            return 0;
        }
        for (size_t earlier = 0; earlier < index; ++earlier) {
            if (strcmp(cases[earlier].name, cases[index].name) == 0) {
                return 0;
            }
        }
    }
    return 1;
}

/** @brief Cuts the next line off @p cursor. @return The line, or NULL when there is no complete one. */
static inline char* prk_group_take_line(char** cursor) {
    char* const line = *cursor;
    char* const end = strchr(line, '\n');
    if (end == NULL) {
        return NULL;
    }
    *end = '\0';
    *cursor = end + 1;
    return line;
}

/**
 * @brief Reads the request and finds every case before anything runs.
 * @param text The request, changed in place. @param selected Receives one list index per requested case.
 * @return PRK_GROUP_OK or the reason for refusing.
 */
static inline int32_t prk_group_read_request(char* text, const PrkGroupCase* cases, size_t case_count,
                                             size_t* selected, size_t* out_count) {
    char expected[32];
    char* cursor = text;
    const char* const header = prk_group_take_line(&cursor);
    size_t count = 0;
    if (header == NULL || strncmp(header, PRK_GROUP_REQUEST_HEADER " ", sizeof PRK_GROUP_REQUEST_HEADER) != 0) {
        return PRK_GROUP_BAD_REQUEST;
    }
    for (const char* digit = header + sizeof PRK_GROUP_REQUEST_HEADER; *digit >= '0' && *digit <= '9'; ++digit) {
        count = count * 10 + (size_t)(*digit - '0');
        if (count > PRK_GROUP_MAX_CASES) {
            return PRK_GROUP_BAD_REQUEST;
        }
    }
    (void)snprintf(expected, sizeof expected, PRK_GROUP_REQUEST_HEADER " %u", (unsigned)count);
    if (count == 0 || strcmp(header, expected) != 0) {
        return PRK_GROUP_BAD_REQUEST;
    }
    int32_t problem = PRK_GROUP_OK; /* The first name problem; a malformed request matters more. */
    for (size_t index = 0; index < count; ++index) {
        const char* const name = prk_group_take_line(&cursor);
        if (!prk_group_is_name_valid(name)) {
            return PRK_GROUP_BAD_REQUEST;
        }
        size_t found = 0;
        while (found < case_count && strcmp(cases[found].name, name) != 0) {
            ++found;
        }
        selected[index] = found;
        if (found == case_count && problem == PRK_GROUP_OK) {
            problem = PRK_GROUP_UNKNOWN_CASE + (int32_t)index;
        }
        for (size_t earlier = 0; earlier < index && problem == PRK_GROUP_OK; ++earlier) {
            if (selected[earlier] == found) {
                problem = PRK_GROUP_DUPLICATE_CASE + (int32_t)index;
            }
        }
    }
    const char* const end = prk_group_take_line(&cursor);
    if (end == NULL || strcmp(end, "end") != 0 || *cursor != '\0') {
        return PRK_GROUP_BAD_REQUEST;
    }
    *out_count = count;
    return problem;
}

/** @brief Writes the receipt. It always fits: the limits above bound every line. */
static inline void prk_group_write_receipt(char* out, const PrkGroupCase* cases, size_t case_count,
                                           const size_t* selected, const PrkGroupContext* results, size_t count) {
    size_t used = (size_t)snprintf(out, PRK_GROUP_BUFFER_BYTES, PRK_GROUP_RECEIPT_HEADER " %u %u\n", (unsigned)count,
                                   (unsigned)case_count);
    for (size_t index = 0; index < count; ++index) {
        used += (size_t)snprintf(out + used, PRK_GROUP_BUFFER_BYTES - used, "case %u %c %lu %lu\n%s\n%s\n",
                                 (unsigned)index, prk_group_get_outcome(&results[index]),
                                 (unsigned long)results[index].assertion_count,
                                 (unsigned long)results[index].failure_count, cases[selected[index]].name,
                                 results[index].message);
    }
    (void)snprintf(out + used, PRK_GROUP_BUFFER_BYTES - used, "end %u\n", (unsigned)count);
}

/**
 * @brief Body of an exported group: checks the request, runs the requested cases in order, and writes the receipt.
 * @param cases The list. @param case_count Entries in it. @param buffer Request in, receipt out.
 * @param length Size of @p buffer; must be PRK_GROUP_BUFFER_BYTES.
 * @return PRK_GROUP_OK, or the reason why nothing ran. Side effects: runs the cases.
 */
static inline int32_t prk_group_run(const PrkGroupCase* cases, size_t case_count, uint8_t* buffer, int32_t length) {
    size_t selected[PRK_GROUP_MAX_CASES];
    size_t count = 0;
    if (buffer == NULL || length != PRK_GROUP_BUFFER_BYTES || buffer[PRK_GROUP_BUFFER_BYTES - 1] != 0) {
        return PRK_GROUP_BAD_REQUEST;
    }
    if (!prk_group_is_case_list_valid(cases, case_count)) {
        return PRK_GROUP_BAD_CASE_LIST;
    }
    const int32_t problem = prk_group_read_request((char*)buffer, cases, case_count, selected, &count);
    memset(buffer, 0, PRK_GROUP_BUFFER_BYTES);
    if (problem != PRK_GROUP_OK) {
        return problem;
    }
    PrkGroupContext* const results = (PrkGroupContext*)calloc(count, sizeof *results);
    if (results == NULL) {
        return PRK_GROUP_OUT_OF_MEMORY;
    }
    for (size_t index = 0; index < count; ++index) {
        PrkGroupContext context; /* Its own for each case, so that no case can reach another one's result. */
        memset(&context, 0, sizeof context);
        prk_group_run_case(&cases[selected[index]], &context);
        results[index] = context;
    }
    prk_group_write_receipt((char*)buffer, cases, case_count, selected, results, count);
    free(results);
    return PRK_GROUP_OK;
}

#if defined(__cplusplus)
#define PRK_GROUP_C_LINKAGE extern "C"
#else
#define PRK_GROUP_C_LINKAGE
#endif
#if defined(_WIN32)
#define PRK_GROUP_VISIBLE __declspec(dllexport)
#elif defined(__GNUC__)
#define PRK_GROUP_VISIBLE __attribute__((visibility("default")))
#else
#define PRK_GROUP_VISIBLE
#endif

/** @brief Exports the array @p case_array as a group named @p export_name. Use it once per name, at file level. */
#define PRK_GROUP_EXPORT(export_name, case_array)                                                         \
    PRK_GROUP_C_LINKAGE PRK_GROUP_VISIBLE int32_t export_name(uint8_t* buffer, int32_t length);           \
    PRK_GROUP_C_LINKAGE PRK_GROUP_VISIBLE int32_t export_name(uint8_t* buffer, int32_t length) {          \
        return prk_group_run((case_array), sizeof(case_array) / sizeof((case_array)[0]), buffer, length); \
    }

#endif /* !PRK_GROUP_PROTOCOL_ONLY */

#endif /* PROOFRUNKIT_PRK_GROUP_H */
