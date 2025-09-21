#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "db.h"
#include "enumerate.h"
#include "util/rwfile.h"
#include "util/timer.h"
#include "util/tqdm.h"

inline auto parse_includes(std::string_view content) {
  static const std::string_view include_string = "include";

  std::vector<std::string> deps;

  bool first = true;
  for (size_t pos = 0; pos != std::string_view::npos;
       pos = content.find("\n#")) {
    if (first) {
      first = false;
      if (content.empty() || content.front() != '#') continue;
      content.remove_prefix(1);
    } else {
      content.remove_prefix(pos + 2);
    }
    while (!content.empty() && content.front() == ' ' ||
           content.front() == '\t')
      content.remove_prefix(1);
    if (content.empty()) break;
    if (content.rfind(include_string, include_string.size()) ==
        std::string_view::npos)
      continue;
    content.remove_prefix(include_string.size());
    while (!content.empty() && content.front() == ' ' ||
           content.front() == '\t')
      content.remove_prefix(1);
    if (content.empty()) break;
    const char ending = content.front() == '<' ? '>' : '"';
    if (ending == '"' && content.front() != '"') continue;
    content.remove_prefix(1);
    pos = content.find(ending);
    deps.emplace_back(content.substr(0, pos));
    content.remove_prefix(pos);
  }

  return deps;
}

inline void parse(std::filesystem::path root_dir, std::string_view db_path) {
  auto files = walk(root_dir, 0);

  std::vector<std::pair<size_t, std::string>> file_rows;
  std::vector<std::pair<size_t, std::string>> deps_rows;

  timeit;
  size_t file_id = 0;
  for (const auto& file : tqdm(files)) {
    file_rows.emplace_back(file_id, file.generic_string());
    auto src = read_file(file);
    for (const auto& dep : parse_includes(src)) {
      deps_rows.emplace_back(file_id, dep);
    }

    ++file_id;
  }

  DepDatabase db;
  db.open(db_path);
  db.insert_files(file_rows);
  db.insert_deps(deps_rows);
}