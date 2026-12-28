/**
 * @file script_host.cpp
 * @brief Implementation of the script host services (#12, #148). Only make_disk_script_host_services touches disk.
 */
#include "script_host.hpp"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <utility>
#include <vector>

namespace prk {

namespace {

struct PendingDirectory {
    std::filesystem::path fs_path;
    std::string prefix;
    int depth = 0;
};

/** @brief Converts a filesystem path filename to a UTF-8 std::string across platforms. */
std::string filename_to_utf8(const std::filesystem::path& path) {
    const std::u8string u8 = path.filename().u8string();
    return std::string(reinterpret_cast<const char*>(u8.data()), u8.size());
}

/** @brief Walks @p path on disk with depth/entry bounds, skipping symlinks, and emits sorted UTF-8 paths. */
PrkFileAccessStatus list_disk_directory(const std::string& path, const PrkDirectoryListOptions& options,
                                        PrkReceiveDirectoryEntry receive_entry, void* sink) {
    std::error_code error;
    const std::filesystem::path root(path);
    const std::filesystem::file_status root_status = std::filesystem::symlink_status(root, error);
    if (error) {
        return PRK_FILE_ACCESS_NOT_FOUND;
    }
    if (std::filesystem::is_symlink(root_status)) {
        return PRK_FILE_ACCESS_DENIED;
    }
    if (!std::filesystem::is_directory(root_status)) {
        return PRK_FILE_ACCESS_NOT_FOUND;
    }

    std::vector<std::string> entries;
    std::vector<PendingDirectory> stack;
    stack.push_back({root, normalize_script_directory_prefix(path), 0});

    while (!stack.empty()) {
        const PendingDirectory current = std::move(stack.back());
        stack.pop_back();

        std::error_code iter_error;
        std::filesystem::directory_iterator it(current.fs_path,
                                               std::filesystem::directory_options::skip_permission_denied, iter_error);
        if (iter_error) {
            if (current.depth == 0) {
                return PRK_FILE_ACCESS_READ_ERROR;
            }
            continue;
        }
        const std::filesystem::directory_iterator end;
        for (; it != end; it.increment(iter_error)) {
            if (iter_error) {
                break;
            }
            std::error_code status_error;
            const std::filesystem::file_status status = it->symlink_status(status_error);
            if (status_error || std::filesystem::is_symlink(status)) {
                continue;
            }
            const std::string name = filename_to_utf8(it->path());
            if (name.empty()) {
                continue;
            }
            std::string relative = current.prefix.empty() ? name : current.prefix + "/" + name;
            if (std::filesystem::is_regular_file(status)) {
                if (entries.size() >= PRK_SCRIPT_MAX_DIRECTORY_ENTRIES) {
                    return PRK_FILE_ACCESS_LIMIT_EXCEEDED;
                }
                entries.push_back(std::move(relative));
            } else if (std::filesystem::is_directory(status)) {
                if (options.include_directories != 0) {
                    if (entries.size() >= PRK_SCRIPT_MAX_DIRECTORY_ENTRIES) {
                        return PRK_FILE_ACCESS_LIMIT_EXCEEDED;
                    }
                    entries.push_back(relative);
                }
                if (options.is_recursive != 0 && current.depth < PRK_SCRIPT_MAX_DIRECTORY_DEPTH) {
                    stack.push_back({it->path(), std::move(relative), current.depth + 1});
                }
            }
        }
    }

    std::sort(entries.begin(), entries.end());
    for (const std::string& entry : entries) {
        if (receive_entry(sink, entry.data(), entry.size()) == 0) {
            break;
        }
    }
    return PRK_FILE_ACCESS_OK;
}

}  // namespace

bool is_script_data_path_allowed(std::string_view path) {
    if (path.empty() || path.front() == '/' || path.front() == '\\' ||
        path.find_first_of(std::string_view(":\0", 2)) != std::string_view::npos) {
        return false;
    }
    std::size_t start = 0;
    while (start <= path.size()) {
        const std::size_t end = std::min(path.find_first_of("/\\", start), path.size());
        if (path.substr(start, end - start) == "..") {
            return false;
        }
        start = end + 1;
    }
    return true;
}

std::string normalize_script_directory_prefix(std::string_view path) {
    std::string normalized;
    std::size_t start = 0;
    while (start <= path.size()) {
        const std::size_t end = std::min(path.find_first_of("/\\", start), path.size());
        const std::string_view segment = path.substr(start, end - start);
        if (!segment.empty() && segment != ".") {
            if (!normalized.empty()) {
                normalized.push_back('/');
            }
            normalized.append(segment);
        }
        start = end + 1;
    }
    return normalized;
}

ScriptHostServices make_disk_script_host_services() {
    ScriptHostServices services;
    services.read_monotonic_milliseconds = [] {
        const auto now = std::chrono::steady_clock::now().time_since_epoch();
        return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(now).count());
    };
    services.find_file = [](const std::string& path) {
        std::error_code error;
        return std::filesystem::is_regular_file(std::filesystem::path(path), error) ? PRK_FILE_ACCESS_OK
                                                                                    : PRK_FILE_ACCESS_NOT_FOUND;
    };
    services.process_runner = prk_get_system_process_runner();
    services.stream_file = [](const std::string& path, PrkReceiveFileBytes receive, void* sink) {
        std::error_code error;
        if (!std::filesystem::is_regular_file(std::filesystem::path(path), error)) {
            return PRK_FILE_ACCESS_NOT_FOUND;
        }
        std::ifstream file(path, std::ios::binary);
        if (!file) {
            return PRK_FILE_ACCESS_READ_ERROR;
        }
        char bytes[16384];
        while (file.read(bytes, sizeof bytes) || file.gcount() > 0) {
            receive(sink, bytes, static_cast<std::size_t>(file.gcount()));
        }
        return file.bad() ? PRK_FILE_ACCESS_READ_ERROR : PRK_FILE_ACCESS_OK;
    };
    services.list_directory = &list_disk_directory;
    return services;
}

ScriptHost::ScriptHost(ScriptHostServices services, std::ostream& print_output)
    : services_(std::move(services)), print_output_(print_output) {}

ScriptHost::~ScriptHost() {
    prk_release_msvc_toolchain(&msvc_toolchain_);
}

PrkScriptHost ScriptHost::make_c_host() {
    return PrkScriptHost{&ScriptHost::write_text,
                         services_.read_monotonic_milliseconds ? &ScriptHost::read_monotonic_milliseconds : nullptr,
                         services_.find_file ? &ScriptHost::find_file : nullptr,
                         services_.read_file || services_.stream_file ? &ScriptHost::read_file : nullptr,
                         this,
                         services_.process_runner,
                         &msvc_toolchain_,
                         services_.list_directory ? &ScriptHost::list_directory : nullptr};
}

void ScriptHost::write_text(void* host_state, const char* text, std::size_t length) {
    try {
        static_cast<ScriptHost*>(host_state)->print_output_.write(text, static_cast<std::streamsize>(length));
    } catch (...) {
        // print() output is best effort; a failing stream must not unwind through Lua.
    }
}

std::uint64_t ScriptHost::read_monotonic_milliseconds(void* host_state) {
    try {
        return static_cast<ScriptHost*>(host_state)->services_.read_monotonic_milliseconds();
    } catch (...) {
        return 0;
    }
}

PrkFileAccessStatus ScriptHost::find_file(void* host_state, const char* path) {
    if (path == nullptr || !is_script_data_path_allowed(path)) {
        return PRK_FILE_ACCESS_DENIED;
    }
    try {
        return static_cast<ScriptHost*>(host_state)->services_.find_file(path);
    } catch (...) {
        return PRK_FILE_ACCESS_READ_ERROR;
    }
}

PrkFileAccessStatus ScriptHost::read_file(void* host_state, const char* path, PrkReceiveFileBytes receive_bytes,
                                          void* sink) {
    if (path == nullptr || !is_script_data_path_allowed(path)) {
        return PRK_FILE_ACCESS_DENIED;
    }
    try {
        const auto& services = static_cast<ScriptHost*>(host_state)->services_;
        if (services.stream_file) {
            return services.stream_file(path, receive_bytes, sink);
        }
        std::string bytes;
        const PrkFileAccessStatus status = services.read_file(path, bytes);
        if (status == PRK_FILE_ACCESS_OK) {
            receive_bytes(sink, bytes.data(), bytes.size());
        }
        return status;
    } catch (...) {
        return PRK_FILE_ACCESS_READ_ERROR;
    }
}

PrkFileAccessStatus ScriptHost::list_directory(void* host_state, const char* path,
                                               const PrkDirectoryListOptions* options,
                                               PrkReceiveDirectoryEntry receive_entry, void* sink) {
    if (path == nullptr || !is_script_data_path_allowed(path)) {
        return PRK_FILE_ACCESS_DENIED;
    }
    if (receive_entry == nullptr) {
        return PRK_FILE_ACCESS_READ_ERROR;
    }
    const PrkDirectoryListOptions effective = options != nullptr ? *options : PrkDirectoryListOptions{0, 0};
    try {
        return static_cast<ScriptHost*>(host_state)->services_.list_directory(path, effective, receive_entry, sink);
    } catch (...) {
        return PRK_FILE_ACCESS_READ_ERROR;
    }
}

}  // namespace prk
