#pragma once

#include <fstream>
#include <string>

inline std::string read_file(const std::string& path) {
  std::ifstream file(path);
  if (!file.is_open()) {
    // Handle error: file could not be opened
    return "";
  }

  // Get file size
  file.seekg(0, std::ios::end);
  std::streamsize fileSize = file.tellg();
  file.seekg(0, std::ios::beg);

  // Pre-allocate string buffer
  std::string content;
  content.resize(fileSize);

  // Read file directly into string
  file.read(content.data(), fileSize);

  return content;
}

// inline std::string read_file(const std::string& filename) {
//   std::ifstream ifs{filename};
//   return std::string{std::istreambuf_iterator<char>{ifs},
//                      std::istreambuf_iterator<char>{}};
// }

inline void read_file(const std::string& filename, std::string& out) {
  std::ifstream ifs{filename};
  out.assign(std::istreambuf_iterator<char>{ifs},
             std::istreambuf_iterator<char>{});
}

inline void write_file(const std::string& filename, std::string_view s) {
  std::ofstream ofs{filename};
  ofs.write(s.data(), s.size());
}
