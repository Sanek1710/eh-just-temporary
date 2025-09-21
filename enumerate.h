#pragma once

#include <filesystem>
#include <iostream>
#include <string>
#include <unordered_set>
#include <vector>

inline std::vector<std::filesystem::path> walk(std::filesystem::path directory,
                                               size_t limit = 0) {
  // std::unordered_set<std::string> extensions{".cpp", ".c", ".h", ".cc"};
  const std::unordered_set<std::string> extensions = {
      ".c",   ".c++", ".cc",  ".cpp", ".cxx", ".h",  ".h++", ".hh",
      ".hpp", ".hxx", ".inc", ".inl", ".i",   ".ph", ".tpp",  // "lua", "xml", "yin",
  };

  std::vector<std::filesystem::path> files;
  // std::unordered_set<std::filesystem::path> visited_dirs;

  try {
    auto traverse = [&](const auto& self,
                        const std::filesystem::path& dir) -> void {
      if (limit && files.size() >= limit) return;
      // if (visited_dirs.count(dir)) return;  // Avoid cycles
      // visited_dirs.insert(dir);

      for (const auto& entry : std::filesystem::directory_iterator(dir)) {
        if (entry.is_symlink()) continue;  // Skip all symlinks

        if (entry.is_directory()) {
          self(self, entry.path());
        } else if (entry.is_regular_file()) {
          auto path = entry.path();
          if (extensions.count(path.extension().generic_string())) {
            files.push_back(path);
            if (limit && files.size() >= limit) return;
          }
        }
      }
    };

    traverse(traverse, directory);
  } catch (const std::filesystem::filesystem_error& ex) {
    std::cerr << ex.what() << std::endl;
  }
  return files;
}
