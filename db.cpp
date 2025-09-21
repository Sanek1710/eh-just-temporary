#include "db.h"

#include <sqlite3.h>
#include <stdio.h>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <ostream>
#include <utility>
#include <vector>
#include "enumerate.h"
#include "util/rwfile.h"
#include "util/timer.h"
#include "util/tqdm.h"


auto parse_includes(std::string_view content) {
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

void parse(std::filesystem::path root_dir, std::string_view db_path) {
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

  std::cerr << file_rows.size() << "\n";
  std::cerr << deps_rows.size() << "\n";
  DepDatabase db;
  db.open("/home/user/playground/depgraph/.db/llvm-dep.db");
  db.insert_files(file_rows);
  db.insert_deps(deps_rows);
}

int main() {
  std::string db_path = "/home/user/playground/depgraph/.db/dep.db";
  DepDatabase db;
  db.open(db_path);

  parse("/home/user/playground/benchmark/llvm-project", "");

  // auto deps = db.select_all_deps();
  // auto files = db.select_all_files();

  // std::cerr << files.size() << "\n";
  // std::cerr << deps.size() << "\n";

  return 0;
}