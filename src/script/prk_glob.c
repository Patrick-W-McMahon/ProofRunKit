/**
 * @file prk_glob.c
 * @brief Pure, non-allocating glob matching and pattern splitting for script directory APIs (#148).
 */
#include <stddef.h>
#include <string.h>

#include "proofrunkit/prk_script.h"

static int prk_is_path_separator(char ch) {
    return ch == '/' || ch == '\\';
}

static int prk_is_glob_wildcard(char ch) {
    return ch == '*' || ch == '?';
}

/** @brief Reads the next path segment starting at @p cursor; returns pointer to the segment after it. */
static const char* prk_next_segment(const char* cursor, const char** out_start, size_t* out_length) {
    while (*cursor != '\0' && prk_is_path_separator(*cursor)) {
        ++cursor;
    }
    *out_start = cursor;
    while (*cursor != '\0' && !prk_is_path_separator(*cursor)) {
        ++cursor;
    }
    *out_length = (size_t)(cursor - *out_start);
    while (*cursor != '\0' && prk_is_path_separator(*cursor)) {
        ++cursor;
    }
    return cursor;
}

/** @brief Matches one path segment against a wildcard segment (* and ?, no separators). */
static int prk_match_glob_segment(const char* pattern, size_t pattern_length, const char* text, size_t text_length) {
    size_t pat = 0;
    size_t pos = 0;
    size_t star_pat = (size_t)-1;
    size_t star_pos = 0;

    while (pos < text_length) {
        if (pat < pattern_length && (pattern[pat] == '?' || pattern[pat] == text[pos])) {
            ++pat;
            ++pos;
        } else if (pat < pattern_length && pattern[pat] == '*') {
            star_pat = pat++;
            star_pos = pos;
        } else if (star_pat != (size_t)-1) {
            pat = star_pat + 1;
            pos = ++star_pos;
        } else {
            return 0;
        }
    }
    while (pat < pattern_length && pattern[pat] == '*') {
        ++pat;
    }
    return pat == pattern_length;
}

static int prk_is_double_star_segment(const char* segment, size_t length) {
    return length == 2 && segment[0] == '*' && segment[1] == '*';
}

int prk_match_glob(const char* pattern, const char* path) {
    if (pattern == NULL || path == NULL || pattern[0] == '\0' || path[0] == '\0') {
        return 0;
    }

    const char* pat_cursor = pattern;
    const char* path_cursor = path;
    const char* star_pat_cursor = NULL;
    const char* star_path_cursor = NULL;

    while (*path_cursor != '\0') {
        const char* pat_seg = NULL;
        size_t pat_len = 0;
        const char* const pat_next = prk_next_segment(pat_cursor, &pat_seg, &pat_len);

        if (pat_len > 0 && prk_is_double_star_segment(pat_seg, pat_len)) {
            star_pat_cursor = pat_next;
            star_path_cursor = path_cursor;
            pat_cursor = pat_next;
            continue;
        }

        const char* path_seg = NULL;
        size_t path_len = 0;
        const char* const path_next = prk_next_segment(path_cursor, &path_seg, &path_len);

        if (pat_len > 0 && prk_match_glob_segment(pat_seg, pat_len, path_seg, path_len)) {
            pat_cursor = pat_next;
            path_cursor = path_next;
        } else if (star_pat_cursor != NULL) {
            const char* skipped_seg = NULL;
            size_t skipped_len = 0;
            star_path_cursor = prk_next_segment(star_path_cursor, &skipped_seg, &skipped_len);
            pat_cursor = star_pat_cursor;
            path_cursor = star_path_cursor;
        } else {
            return 0;
        }
    }

    while (*pat_cursor != '\0') {
        const char* pat_seg = NULL;
        size_t pat_len = 0;
        const char* const pat_next = prk_next_segment(pat_cursor, &pat_seg, &pat_len);
        if (pat_len == 0) {
            break;
        }
        if (!prk_is_double_star_segment(pat_seg, pat_len)) {
            return 0;
        }
        pat_cursor = pat_next;
    }
    return 1;
}

/** @brief Validates relative path policy for a glob pattern (matches is_script_data_path_allowed). */
static int prk_is_glob_pattern_path_allowed(const char* pattern) {
    if (pattern == NULL || pattern[0] == '\0' || prk_is_path_separator(pattern[0])) {
        return 0;
    }
    if (strchr(pattern, ':') != NULL) {
        return 0;
    }
    const char* cursor = pattern;
    while (*cursor != '\0') {
        const char* const start = cursor;
        while (*cursor != '\0' && !prk_is_path_separator(*cursor)) {
            ++cursor;
        }
        if ((size_t)(cursor - start) == 2 && start[0] == '.' && start[1] == '.') {
            return 0;
        }
        if (*cursor != '\0') {
            ++cursor;
        }
    }
    return 1;
}

int prk_split_glob_pattern(const char* pattern, char* out_directory, size_t directory_capacity,
                           const char** out_relative_pattern, int* out_is_recursive) {
    if (out_directory == NULL || directory_capacity < 2 || out_relative_pattern == NULL || out_is_recursive == NULL) {
        return 0;
    }
    if (!prk_is_glob_pattern_path_allowed(pattern)) {
        return 0;
    }

    const char* cursor = pattern;
    const char* last_static_end = NULL;
    const char* rel_start = pattern;

    while (*cursor != '\0') {
        int has_wildcard = 0;
        while (*cursor != '\0' && !prk_is_path_separator(*cursor)) {
            if (prk_is_glob_wildcard(*cursor)) {
                has_wildcard = 1;
            }
            ++cursor;
        }
        if (has_wildcard || *cursor == '\0') {
            break;
        }
        last_static_end = cursor;
        while (*cursor != '\0' && prk_is_path_separator(*cursor)) {
            ++cursor;
        }
        rel_start = cursor;
    }

    size_t out_len = 0;
    if (last_static_end != NULL) {
        const char* p = pattern;
        while (p < last_static_end) {
            const char* seg = NULL;
            size_t seg_len = 0;
            while (p < last_static_end && prk_is_path_separator(*p)) {
                ++p;
            }
            seg = p;
            while (p < last_static_end && !prk_is_path_separator(*p)) {
                ++p;
            }
            seg_len = (size_t)(p - seg);
            if (seg_len == 0 || (seg_len == 1 && seg[0] == '.')) {
                continue;
            }
            const size_t needed = out_len + (out_len > 0 ? 1 : 0) + seg_len;
            if (needed + 1 > directory_capacity) {
                return 0;
            }
            if (out_len > 0) {
                out_directory[out_len++] = '/';
            }
            memcpy(out_directory + out_len, seg, seg_len);
            out_len += seg_len;
        }
    }

    if (out_len == 0) {
        out_directory[0] = '.';
        out_directory[1] = '\0';
    } else {
        out_directory[out_len] = '\0';
    }

    if (*rel_start == '\0') {
        return 0;
    }
    *out_relative_pattern = rel_start;

    int is_recursive = 0;
    for (const char* p = rel_start; *p != '\0'; ++p) {
        if (prk_is_path_separator(*p) || (p[0] == '*' && p[1] == '*')) {
            is_recursive = 1;
            break;
        }
    }
    *out_is_recursive = is_recursive;
    return 1;
}

/** @brief Strips @p root_directory prefix from @p entry_path without allocation. */
static const char* prk_strip_root_prefix(const char* root_directory, const char* entry_path) {
    if (root_directory == NULL || root_directory[0] == '\0') {
        return entry_path;
    }
    const char* r = root_directory;
    const char* e = entry_path;
    while (*r != '\0') {
        const char* r_seg = NULL;
        size_t r_len = 0;
        r = prk_next_segment(r, &r_seg, &r_len);
        if (r_len == 0 || (r_len == 1 && r_seg[0] == '.')) {
            continue;
        }
        const char* e_seg = NULL;
        size_t e_len = 0;
        const char* const e_next = prk_next_segment(e, &e_seg, &e_len);
        if (e_len != r_len || memcmp(r_seg, e_seg, r_len) != 0) {
            return entry_path;
        }
        e = e_next;
    }
    return *e != '\0' ? e : entry_path;
}

int prk_match_directory_entry(const char* root_directory, const char* pattern, const char* entry_path) {
    if (entry_path == NULL || entry_path[0] == '\0') {
        return 0;
    }
    if (pattern == NULL) {
        return 1;
    }
    const char* const relative = prk_strip_root_prefix(root_directory, entry_path);
    int has_separator = 0;
    for (const char* p = pattern; *p != '\0'; ++p) {
        if (prk_is_path_separator(*p)) {
            has_separator = 1;
            break;
        }
    }
    if (has_separator) {
        return prk_match_glob(pattern, relative);
    }
    const char* basename = relative;
    for (const char* p = relative; *p != '\0'; ++p) {
        if (*p == '/') {
            basename = p + 1;
        }
    }
    return prk_match_glob(pattern, basename);
}
