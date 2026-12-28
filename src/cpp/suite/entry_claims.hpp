/**
 * @file entry_claims.hpp
 * @brief What a parallel test entry uses, and whether two of them may run at the same time. Pure apart from the path
 *        service; reads and writes no files.
 */
#pragma once

#include <string>
#include <vector>

#include "test_suite.hpp"

namespace prk {

/** @brief The names and folders of one entry. Paths are absolute, in lower case, with '/'. */
struct SuiteEntryClaims {
    std::vector<std::string> resources;      ///< `resources`.
    std::string working_directory;           ///< `cwd`, or the config folder.
    bool is_cwd_shared = false;              ///< `shares_cwd`.
    std::vector<std::string> owned_paths;    ///< Cleared or written by prk for this entry: clean_dirs and reports.
    std::vector<std::string> created_paths;  ///< `make_dirs`: only created, so two entries may name the same one.
};

/**
 * @brief Collects the claims of @p entry. Values with an unset variable are left out: such an entry is skipped.
 * @param entry Entry. @param settings Variables and folders. @param services make_absolute_path and the separator.
 * @return Its claims. Lower case makes names that differ only in case count as one, as on Windows.
 */
[[nodiscard]] SuiteEntryClaims collect_entry_claims(const TestEntry& entry, const SuiteRunSettings& settings,
                                                    const TestSuiteServices& services);

/**
 * @brief Tells whether two entries must run one after the other: a shared resource, the same working folder (unless
 *        both share it), or a path that one owns inside or around a path of the other. Symmetric, pure function.
 * @param left One entry's claims. @param right The other's. @return True when they conflict.
 */
[[nodiscard]] bool has_claim_conflict(const SuiteEntryClaims& left, const SuiteEntryClaims& right);

}  // namespace prk
