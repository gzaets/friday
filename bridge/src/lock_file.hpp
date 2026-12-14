#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace friday {

// ~/.claude/ide/<port>.lock tells Claude Code where the Bridge is.

struct LockFileInfo {
    std::uint16_t port = 0;
    int pid = 0;
    std::vector<std::string> workspace_folders;
    std::string auth_token;
};

std::string lock_file_json(const LockFileInfo& info);

// $CLAUDE_CONFIG_DIR/ide, else ~/.claude/ide.
std::optional<std::filesystem::path> lock_directory();

// Owns the file: the destructor deletes it. Move-only.
class LockFile {
  public:
    // File 0600 in a 0700 directory.
    static std::optional<LockFile> create(const std::filesystem::path& directory,
                                          const LockFileInfo& info);

    ~LockFile();
    LockFile(LockFile&& other) noexcept;
    LockFile& operator=(LockFile&& other) noexcept;
    LockFile(const LockFile&) = delete;
    LockFile& operator=(const LockFile&) = delete;

    const std::filesystem::path& path() const {
        return path_;
    }

  private:
    explicit LockFile(std::filesystem::path path) : path_(std::move(path)) {}
    void remove();

    std::filesystem::path path_; // empty after being moved from
};

} // namespace friday
