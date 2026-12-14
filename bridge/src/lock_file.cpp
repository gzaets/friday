#include "lock_file.hpp"

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cstdlib>
#include <nlohmann/json.hpp>
#include <system_error>
#include <utility>

#include "file_descriptor.hpp"
#include "log.hpp"

namespace friday {

std::string lock_file_json(const LockFileInfo& info) {
    const nlohmann::json json = {
        {"pid", info.pid},
        {"workspaceFolders", info.workspace_folders},
        {"ideName", "Friday"},
        {"transport", "ws"},
        {"authToken", info.auth_token},
    };
    return json.dump();
}

std::optional<std::filesystem::path> lock_directory() {
    const char* config_dir = std::getenv("CLAUDE_CONFIG_DIR");
    if (config_dir != nullptr && config_dir[0] != '\0') {
        return std::filesystem::path(config_dir) / "ide";
    }
    const char* home = std::getenv("HOME");
    if (home == nullptr || home[0] == '\0') {
        return std::nullopt;
    }
    return std::filesystem::path(home) / ".claude" / "ide";
}

namespace {

// write() may write less than asked.
bool write_all(int fd, const std::string& text) {
    std::size_t written = 0;
    while (written < text.size()) {
        const ssize_t n = ::write(fd, text.data() + written, text.size() - written);
        if (n < 0) {
            return false;
        }
        written += static_cast<std::size_t>(n);
    }
    return true;
}

} // namespace

std::optional<LockFile> LockFile::create(const std::filesystem::path& directory,
                                         const LockFileInfo& info) {
    std::error_code error;
    std::filesystem::create_directories(directory, error);
    if (error) {
        log("cannot create " + directory.string() + ": " + error.message());
        return std::nullopt;
    }
    // It holds secrets.
    ::chmod(directory.c_str(), 0700);

    // Write then rename (atomic). 0600 at creation: the token is never exposed.
    const std::filesystem::path final_path = directory / (std::to_string(info.port) + ".lock");
    const std::filesystem::path temp_path =
        directory / ("." + std::to_string(info.port) + ".lock.tmp." + std::to_string(info.pid));
    {
        FileDescriptor fd(::open(temp_path.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600));
        if (!fd.valid()) {
            log_errno("open " + temp_path.string());
            return std::nullopt;
        }
        if (!write_all(fd.get(), lock_file_json(info))) {
            log_errno("write " + temp_path.string());
            ::unlink(temp_path.c_str());
            return std::nullopt;
        }
    } // fd closes here, before the rename
    if (::rename(temp_path.c_str(), final_path.c_str()) != 0) {
        log_errno("rename " + temp_path.string());
        ::unlink(temp_path.c_str());
        return std::nullopt;
    }
    return LockFile(final_path);
}

LockFile::~LockFile() {
    remove();
}

LockFile::LockFile(LockFile&& other) noexcept : path_(std::exchange(other.path_, {})) {}

LockFile& LockFile::operator=(LockFile&& other) noexcept {
    if (this != &other) {
        remove();
        path_ = std::exchange(other.path_, {});
    }
    return *this;
}

void LockFile::remove() {
    if (!path_.empty()) {
        ::unlink(path_.c_str());
        path_.clear();
    }
}

} // namespace friday
