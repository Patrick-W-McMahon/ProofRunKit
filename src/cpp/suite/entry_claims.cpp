/**
 * @file entry_claims.cpp
 * @brief Implementation of the conflict rules between parallel test entries.
 */
#include "entry_claims.hpp"

#include <algorithm>
#include <cctype>

namespace prk {

namespace {

/** @brief Makes a path comparable. Links are not resolved. */
std::string make_comparable_path(const std::string& path, const TestSuiteServices& services) {
    std::string text = services.make_absolute_path ? services.make_absolute_path(path) : path;
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char character) {
        return character == '\\' ? '/' : static_cast<char>(std::tolower(character));
    });
    return text;
}

/** @brief True when @p path is @p folder or lies inside it. */
bool is_same_or_inside(const std::string& path, const std::string& folder) {
    return path.starts_with(folder) &&
           (path.size() == folder.size() || folder.ends_with('/') || path[folder.size()] == '/');
}

/** @brief True when a path @p owner owns is, or contains, any path of @p other. */
bool owns_path_of(const SuiteEntryClaims& owner, const SuiteEntryClaims& other) {
    return std::any_of(owner.owned_paths.begin(), owner.owned_paths.end(), [&other](const std::string& owned) {
        const auto is_inside = [&owned](const std::string& path) { return is_same_or_inside(path, owned); };
        return is_inside(other.working_directory) ||
               std::any_of(other.owned_paths.begin(), other.owned_paths.end(), is_inside) ||
               std::any_of(other.created_paths.begin(), other.created_paths.end(), is_inside);
    });
}

}  // namespace

SuiteEntryClaims collect_entry_claims(const TestEntry& entry, const SuiteRunSettings& settings,
                                      const TestSuiteServices& services) {
    const char separator = services.path_separator;
    const auto add_path = [&](const std::string& base, const std::string& text, std::vector<std::string>& paths) {
        std::string missing;
        if (const std::optional<std::string> path = expand_test_variables(text, settings.variables, missing)) {
            paths.push_back(make_comparable_path(join_suite_path(base, *path, separator), services));
        }
    };
    SuiteEntryClaims claims;
    claims.resources = entry.resources;
    claims.is_cwd_shared = entry.is_cwd_shared;
    std::vector<std::string> cwd;
    add_path(settings.config_dir, entry.working_directory, cwd);
    claims.working_directory = cwd.empty() ? std::string() : cwd.front();
    for (const std::string& folder : entry.clean_dirs) {
        add_path(settings.config_dir, folder, claims.owned_paths);
    }
    for (const std::string& folder : entry.make_dirs) {
        add_path(settings.config_dir, folder, claims.created_paths);
    }
    if (!entry.junit_report_file.empty()) {
        add_path(claims.working_directory, entry.junit_report_file, claims.owned_paths);
    }
    // Written by run_test_entry(): distinct names give distinct files, except when they differ only in case.
    const std::string work_dir = settings.work_dir + separator;
    for (const std::string& path : {work_dir + "results" + separator + entry.name + ".json",
                                    work_dir + "templates" + separator + entry.name}) {
        claims.owned_paths.push_back(make_comparable_path(path, services));
    }
    return claims;
}

bool has_claim_conflict(const SuiteEntryClaims& left, const SuiteEntryClaims& right) {
    const bool has_same_resource =
        std::any_of(left.resources.begin(), left.resources.end(), [&right](const std::string& resource) {
            return std::find(right.resources.begin(), right.resources.end(), resource) != right.resources.end();
        });
    const bool has_same_cwd =
        left.working_directory == right.working_directory && !(left.is_cwd_shared && right.is_cwd_shared);
    return has_same_resource || has_same_cwd || owns_path_of(left, right) || owns_path_of(right, left);
}

}  // namespace prk
