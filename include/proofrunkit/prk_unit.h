/**
 * @file prk_unit.h
 * @brief Dependency-free native test runner for one C99 or C++ translation unit (#102).
 *
 * Define tests with PRK_UNIT_TEST(name), list them with PRK_UNIT_CASE(name), and call
 * prk_unit_main from main. This header is test-only and does not link ProofRunKit.
 */
#ifndef PROOFRUNKIT_PRK_UNIT_H
#define PROOFRUNKIT_PRK_UNIT_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/** @brief Per-test outcome; managed by the assertion and skip macros. */
typedef struct PrkUnitContext {
    int outcome; /* 0 passed, 1 failed, 2 skipped */
    char message[512];
} PrkUnitContext;

/** @brief One named test function, constructed with PRK_UNIT_CASE. */
typedef struct PrkUnitCase {
    const char* name;
    void (*run)(PrkUnitContext*);
} PrkUnitCase;

#define PRK_UNIT_TEST(name) static void name(PrkUnitContext* prk_unit_context)
#define PRK_UNIT_CASE(name) {#name, name}
#define PRK_UNIT_EXPECT(condition)                                                                            \
    do {                                                                                                      \
        if (!(condition) && prk_unit_context->outcome != 1) {                                                 \
            prk_unit_context->outcome = 1;                                                                    \
            (void)snprintf(prk_unit_context->message, sizeof prk_unit_context->message, "%s:%d: expected %s", \
                           __FILE__, __LINE__, #condition);                                                   \
        }                                                                                                     \
    } while (0)
#define PRK_UNIT_SKIP(reason)                                                                            \
    do {                                                                                                 \
        if (prk_unit_context->outcome != 1) {                                                            \
            prk_unit_context->outcome = 2;                                                               \
            (void)snprintf(prk_unit_context->message, sizeof prk_unit_context->message, "%s", (reason)); \
        }                                                                                                \
        return;                                                                                          \
    } while (0)

/** @brief Write a JSON string, escaping control bytes and quotes. */
static void prk_unit_json_string(FILE* output, const char* text) {
    const unsigned char* cursor = (const unsigned char*)text;
    fputc('"', output);
    for (; *cursor; ++cursor) {
        if (*cursor == '"' || *cursor == '\\') {
            fputc('\\', output);
            fputc(*cursor, output);
        } else if (*cursor < 0x20) {
            fprintf(output, "\\u%04x", (unsigned)*cursor);
        } else {
            fputc(*cursor, output);
        }
    }
    fputc('"', output);
}

/**
 * @brief Run or list the explicitly registered cases.
 * @param argc Argument count from main.
 * @param argv Argument vector from main.
 * @param cases Array of test cases; may be NULL when count is zero.
 * @param count Number of cases in the array.
 * @return 0 on pass, 1 on test or allocation failure, 2 for invalid options, 5 for report errors.
 * Side effects: invokes selected tests, writes to stdout/stderr, and optionally writes a JSON file.
 */
static int prk_unit_main(int argc, char** argv, const PrkUnitCase* cases, size_t count) {
    const char* filter = "";
    const char* report_path = NULL;
    int list = 0;
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--list") == 0)
            list = 1;
        else if ((strcmp(argv[i], "--filter") == 0 || strcmp(argv[i], "--json-file") == 0) && i + 1 < argc) {
            const int is_filter = strcmp(argv[i], "--filter") == 0;
            const char* value = argv[++i];
            if (is_filter)
                filter = value;
            else
                report_path = value;
        } else {
            fprintf(stderr, "unknown option or missing value: %s\n", argv[i]);
            return 2;
        }
    }
    if (list && report_path) {
        fputs("--list cannot write a report\n", stderr);
        return 2;
    }
    if (list) {
        for (size_t i = 0; i < count; ++i)
            if (strstr(cases[i].name, filter))
                puts(cases[i].name);
        return 0;
    }
    PrkUnitContext* results = (PrkUnitContext*)calloc(count ? count : 1, sizeof *results);
    if (!results) {
        fputs("out of memory\n", stderr);
        return 1;
    }
    size_t total = 0, passed = 0, failed = 0, skipped = 0;
    for (size_t i = 0; i < count; ++i) {
        if (!strstr(cases[i].name, filter))
            continue;
        cases[i].run(&results[i]);
        ++total;
        if (results[i].outcome == 1)
            ++failed;
        else if (results[i].outcome == 2)
            ++skipped;
        else
            ++passed;
        printf("[ %s ] %s%s%s\n",
               results[i].outcome == 1   ? "FAIL"
               : results[i].outcome == 2 ? "SKIP"
                                         : "PASS",
               cases[i].name, results[i].message[0] ? ": " : "", results[i].message);
    }
    printf("%zu tests: %zu passed, %zu failed, %zu skipped\n", total, passed, failed, skipped);
    int report_error = 0;
    if (report_path) {
        FILE* output = NULL;
#if defined(_MSC_VER)
        (void)fopen_s(&output, report_path, "wb");
#else
        output = fopen(report_path, "wb");
#endif
        if (!output)
            report_error = 1;
        else {
            fprintf(output,
                    "{\"schema_version\":1,\"tool\":\"proofrunkit\",\"version\":\"0.1.0\","
                    "\"summary\":{\"total\":%zu,\"passed\":%zu,\"failed\":%zu,\"skipped\":%zu},\"tests\":[",
                    total, passed, failed, skipped);
            int first = 1;
            for (size_t i = 0; i < count; ++i) {
                if (!strstr(cases[i].name, filter))
                    continue;
                if (!first)
                    fputc(',', output);
                first = 0;
                fputs("{\"name\":", output);
                prk_unit_json_string(output, cases[i].name);
                fputs(",\"outcome\":", output);
                prk_unit_json_string(output, results[i].outcome == 1   ? "failed"
                                             : results[i].outcome == 2 ? "skipped"
                                                                       : "passed");
                fputs(",\"elapsed_ticks\":0,\"message\":", output);
                prk_unit_json_string(output, results[i].message);
                fputc('}', output);
            }
            fputs("]}\n", output);
            if (ferror(output))
                report_error = 1;
            if (fclose(output) != 0)
                report_error = 1;
        }
        if (report_error)
            fprintf(stderr, "cannot write report: %s\n", report_path);
    }
    free(results);
    return report_error ? 5 : failed ? 1 : 0;
}
#endif
