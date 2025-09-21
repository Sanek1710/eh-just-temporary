#include <pstl/glue_algorithm_defs.h>

#include <algorithm>
#include <cstddef>
#include <functional>
#include <iostream>
#include <map>
#include <ostream>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <vector>

#include "db.h"
#include "dense.h"
#include "graph.h"
#include "util.h"
#include "util/timer.h"

class FileIndex {
 public:
  using GroupId = size_t;
  static constexpr GroupId emptyGroupId = ~GroupId{};

 private:
  using FileData = size_t;
  using FileStorage = dense::seg_string_map<FileData>;
  // using FileSuffixIndex = dense::string_view_map<GroupId>;
  using FileSuffixIndex = std::map<std::string_view, GroupId>;

  using EntryPtr = FileStorage::const_pointer;
  struct FileSuffixGroup {
    std::vector<EntryPtr> entries;
  };

 public:
  FileIndex() { groups.emplace_back(); }

  void add(std::string_view filepath, FileData data) {
    EntryPtr stored_file = store_file(filepath, data);
    split(stored_file->first, '/', [this, &stored_file](std::string_view path) {
      const std::string_view suffix(
          path.begin(), stored_file->first.end().base() - path.begin());
      const auto group_id = emplace_suffix_group(suffix);
      groups[group_id].entries.push_back(stored_file);
    });
  }

  GroupId find(std::string_view any_rel_path) {
    auto iter = filesuffix_index.find(any_rel_path);
    return iter != filesuffix_index.end() ? iter->second : emptyGroupId;
  }
  GroupId find_or_emplace(std::string_view any_rel_path) {
    return emplace_suffix_group(any_rel_path);
  }

  const auto& group(GroupId group_id) const { return groups[group_id].entries; }
  size_t size() const { return groups.size(); }

  auto find_by_prefix(std::string prefix) {
    std::vector<std::string> res;
    constexpr char max_char = 0x7f;
    const auto begin = filesuffix_index.lower_bound(prefix);
    const auto end = filesuffix_index.upper_bound(prefix + max_char);

    for (auto it = begin; it != end; ++it) {
      res.emplace_back(it->first);
    }
    return res;
  }

  void print(std::ostream& os) const {
    for (const auto& [name, gid] : filesuffix_index) {
      os << name << ":\n";
      for (const auto& entry : groups[gid].entries) {
        os << "  " << entry->second << "\n";
      }
    }
  }

  size_t memory(std::ostream& os) const {
    size_t files_mem = file_storage.size() * sizeof(*std::declval<EntryPtr>());
    for (const auto& entry : file_storage)
      files_mem += sizeof(std::string) + entry.first.capacity();

    size_t suffixes_mem =
        filesuffix_index.size() * (sizeof(std::string_view) + sizeof(size_t));

    size_t groups_mem = groups.size() * sizeof(FileSuffixGroup);
    for (const auto& group : groups)
      groups_mem += group.entries.capacity() * sizeof(EntryPtr);

    os << "Memory:\n"
       << "  files   : " << files_mem << "\n"
       << "  suffixes: " << suffixes_mem << "\n"
       << "  groups  : " << groups_mem << "\n";

    return files_mem + suffixes_mem + groups_mem;
  };

  auto& print_stats(std::ostream& os) const {
    size_t total_group_links = 0;
    for (const auto& group : groups) total_group_links += group.entries.size();

    os << "File Index:\n"
       << "  files   : " << file_storage.size() << "\n"
       << "  suffixes: " << filesuffix_index.size() << "\n"
       << "  groups  : " << groups.size() << "\n"
       << "    total group links: " << total_group_links << "\n";
    memory(os);
    return os << "\n";
  }

 private:
  FileStorage file_storage;
  FileSuffixIndex filesuffix_index;
  std::vector<FileSuffixGroup> groups;

  EntryPtr store_file(std::string_view str, FileData data) {
    return &*file_storage.emplace(str, data).first;
  }

  GroupId emplace_suffix_group(std::string_view suffix) {
    const auto [group_it, inserted] =
        filesuffix_index.emplace(suffix, groups.size());
    if (inserted) groups.emplace_back();
    return group_it->second;
  }
};

// dense::seg_string_map<size_t> string_storage;

// dense::seg_string_map<size_t>::iterator store_file(std::string_view str,
//                                                    size_t value) {
//   return string_storage.emplace(str, value).first;
// }

struct Index {
  std::string root_path;
  std::vector<std::string> files;
  std::vector<std::pair<int, std::string>> deps;

  static Index load(std::string root_path, std::string db_path) {
    DepDatabase db;
    db.open(db_path);
    Index index;
    index.root_path = root_path;
    index.files = db.select_all_files();
    index.deps = db.select_all_deps();
    return index;
  }

  void trim(size_t max_file_id) {
    files.resize(max_file_id);
    deps.erase(std::remove_if(deps.begin(), deps.end(),
                              [max_file_id](auto entry) {
                                return entry.first >= max_file_id;
                              }),
               deps.end());
  }

  void export_to_index(FileIndex& findex) {
    size_t file_id = 0;
    for (std::string_view filepath : files) {
      filepath.remove_prefix(root_path.size());
      findex.add(filepath, file_id++);
    }
  }
};

struct DepGraph {
  DepGraph(size_t size) : graph(size, std::vector<FileIndex::GroupId>{}) {}

  void load_files(Index& index) {}
  void load_deps(FileIndex& findex, Index& index) {
    for (const auto& [file_id, file_dep] : index.deps) {
      auto group_id = findex.find_or_emplace(file_dep);
      graph[file_id].push_back(group_id);
    }
  }

  size_t edges_size(const FileIndex& findex) const {
    size_t edges = 0;
    for (const auto& group_ids : graph) {
      for (auto g : group_ids) edges += findex.group(g).size();
    }
    std::cerr << "Total Edges: " << edges << "\n";
    return edges;
  }

  auto dfs(const FileIndex& findex, size_t id) const {
    std::vector<bool> visited(graph.size(), false);
    visited[id] = true;

    std::vector<bool> visited_groups(findex.size(), false);

    auto dfs = [this, &visited, &findex, &visited_groups](auto self,
                                                          size_t node) -> void {
      // std::cerr << node << " ";
      for (auto group_id : graph[node]) {
        if (visited_groups[group_id]) continue;
        visited_groups[group_id] = true;

        for (const auto& v : findex.group(group_id)) {
          if (visited[v->second]) continue;
          visited[v->second] = true;

          self(self, v->second);
        }
      }
    };
    dfs(dfs, id);
    return visited;
  }

  std::vector<std::vector<FileIndex::GroupId>> graph;
};

void h1(const char* name) { std::cerr << "\033[34m" << name << "\033[0m\n"; }
void h2(const char* name) { std::cerr << "  ", h1(name); }
void h3(const char* name) { std::cerr << "  ", h2(name); }

int main(int argc, char* argv[]) {
  auto g = Graph<size_t>::rand(20, 30);
  // g = resolve_index("/home/user/playground/benchmark/openssl",
  //                   "/home/user/playground/depgraph/.db/openssl-dep.db");
  // g = resolve_index("/home/user/playground/benchmark/llvm-project",
  //                   "/home/user/playground/depgraph/.db/llvm-dep.db");

  auto index = Index::load("/home/user/playground/benchmark/OpenBCM",
                           "/home/user/playground/depgraph/.db/dep.db");
  // auto index = Index::load("/home/user/playground/benchmark/openssl",
  //                          "/home/user/playground/depgraph/.db/openssl-dep.db");

  {
    h1("Build DG -> Export");

    FileIndex findex;
    DepGraph dg(index.files.size());
    {
      stimeit("Build DG -> Export");
      dg.load_deps(findex, index);
      index.export_to_index(findex);
      dg.edges_size(findex);
    }
  }

  {
    h1("Export + Build DG");
    FileIndex findex;
    DepGraph dg(index.files.size());
    {
      stimeit("Export + Build DG");
      index.export_to_index(findex);
      dg.load_deps(findex, index);
      dg.edges_size(findex);
    }

    {
      stimeit("full dfs");
      volatile size_t total = 0;
      for (size_t file_id = 0; file_id < index.files.size(); ++file_id) {
        std::cerr << file_id << " / " << index.files.size() << "\r";
        auto closure = dg.dfs(findex, file_id);
        total += closure.size();
      }
    }
    // findex.print_stats(std::cerr) << "\n";
  }

  // dg.dfs(findex, 0);

  // findex.find(de)

  // findex.print(std::cerr);
  // auto res = findex.find_by_prefix("x509");
  // std::cerr << res << "\n";
  // auto deps = db.select_all_deps();
}