#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <optional>
#include <ratio>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "db.h"
#include "enumerate.h"
#include "parse.h"
#include "sqlite3.h"
#include "util.h"
#include "util/helper.h"
#include "util/rwfile.h"
#include "util/timer.h"
#include "util/tqdm.h"

std::unordered_set<std::string_view> all_extensions = {
    "c",   "c++", "cc",  "cpp", "cxx", "h",   "h++", "hh",  "hpp",
    "hxx", "inc", "inl", "i",   "ph",  "tpp", "lua", "xml", "yin",
};

using Folder = std::vector<unsigned>;
// ostreamop(Folder, f) { return os << "{" << f.id << ", " << f.file_ids << "}";
// }

class PathCompressor {
 public:
  PathCompressor() { strings.emplace().first->second = 0; }

  std::string compress(std::string foldername) {
    std::string compressed_parent;
    unsigned old_folder_id = folder_id;
    for (auto str : split(foldername, "/")) {
      auto [it, inserted] = strings.emplace(std::string{str}, folder_id);
      folder_id += inserted ? 1 : 0;
      compressed_parent += std::to_string(it->second);
      compressed_parent += '/';
    }
    compressed_parent.pop_back();
    return compressed_parent;
  }

  std::string identity(std::string foldername) { return foldername; }

 private:
  std::unordered_map<std::string, unsigned> strings;
  size_t folder_id = 1;

  friend MemSize memory(const PathCompressor& pc);
};

std::string getLCP(std::string_view s1, std::string_view s2) {
  std::string prefix = "";
  int i = 0;
  while (i < s1.length() && i < s2.length() && s1[i] == s2[i]) {
    prefix += s1[i];
    i++;
  }
  return prefix;
}

size_t getCommonChunks(std::string_view s1, std::string_view s2) {
  auto chunks1 = split(s1, '/');
  std::unordered_set<std::string_view> names{chunks1.begin(), chunks1.end()};

  size_t score = 0;
  for (const auto& chunk2 : split(s2, '/')) score += names.count(chunk2);
  return score;
}

MemSize memory(const PathCompressor& pc) { return memory(pc.strings); }

struct Entry {
  Entry() = default;
  Entry(std::string_view name, const Entry& parent)
      : name(name), parent(&parent) {}

  std::string name;
  std::deque<Entry> dirs;
  std::vector<std::string> files;
  const Entry* parent = nullptr;

 private:
  // Entry* parent;
};
MemSize memory(const Entry& e) {
  size_t total = sizeof(Entry);
  total += memory(e.name).size - sizeof(e.name);
  total += memory(e.dirs).size - sizeof(e.dirs);
  total += memory(e.files).size - sizeof(e.files);
  return total;
}

class FileSystem {
 public:
  FileSystem() {}

  void add(const std::filesystem::path path) {
    Entry* entry = &root;
    std::string parent_path = path.parent_path();
    for (auto dir : split(parent_path, '/')) {
      entry = &find_or_insert(*entry, dir);
    }
    // entry->files.push_back(path.filename());
    files[path.filename().generic_string()].push_back(entry);
  }

  void find(std::string_view filesuffix) {
    std::cerr << filesuffix << ":\n";
    auto dirs = split(filesuffix, '/');
    auto fname = dirs.back();
    dirs.pop_back();

    auto it = files.find(std::string{fname});
    if (it == files.end()) return;
    for (const auto* entry : it->second) {
      auto rit = dirs.rbegin();

      for (; rit != dirs.rend() && entry != nullptr;
           ++rit, entry = entry->parent) {
        if (*rit != entry->name) break;
      }
      if (rit != dirs.rend()) continue;

      std::string folder;
      while (entry != nullptr) {
        folder += '/';
        rinsert(folder, entry->name);
        entry = entry->parent;
      }
      std::cerr << rev(folder) << filesuffix << "\n";
    }
  }

  void print(std::ostream& os) const {
    os << files.size() << "\n";
    size_t sum = 0;
    size_t mx = 0;
    size_t mn = 10000;
    std::string fmx = "";
    for (const auto& f : files) {
      sum += f.second.size();
      if (mx < f.second.size()) {
        mx = std::max(mx, f.second.size());
        fmx = f.first;
      }
      mn = std::min(mn, f.second.size());
    }
    os << "  " << sum << "\n";
    os << "  " << (double(sum) / files.size()) << "\n";
    os << "  " << mx << ":" << fmx << "\n";
    os << "  " << mn << "\n";

    // auto traverse = [&os](const auto& self, const Entry& entry,
    //                       int level = 0) -> void {
    //   os << std::string(level, ' ') << entry.name << "\n";
    //   for (const auto& child : entry.dirs) {
    //     self(self, child, level + 1);
    //   }
    // };
    // traverse(traverse, root);
  }

  MemSize memory() const { return ::memory(root).size + ::memory(files).size; }

  Entry root = Entry();
  std::unordered_map<std::string, std::vector<Entry*>> files;

  Entry& find_or_insert(Entry& entry, std::string_view name) {
    auto iter =
        std::find_if(entry.dirs.begin(), entry.dirs.end(),
                     [name](const Entry& entry) { return entry.name == name; });
    return iter != entry.dirs.end() ? *iter
                                    : entry.dirs.emplace_back(name, entry);
  }
};


struct Index {
  // std::unordered_map<size_t, std::vector<size_t>> resolved_deps;
  // std::unordered_map<size_t, std::vector<size_t>> inverse_deps;
  std::vector<std::string> files;
  std::unordered_set<size_t> hfiles;
  std::vector<std::vector<size_t>> local_deps;
  std::vector<std::vector<size_t>> one_deps;
  std::vector<std::vector<size_t>> multi_deps;
  std::vector<std::vector<size_t>> multi_srink_deps;

  std::unordered_map<std::string, size_t> multi_group_id;
  std::vector<std::vector<size_t>> multi_group;

  std::vector<std::vector<size_t>> inverse_deps;

  std::vector<size_t> compact_ids;
  std::vector<size_t> compact_deps;

  void stats(std::ostream& os) const {
    std::cerr << "nodes: " << files.size() << "\n";
    std::cerr << "    h: " << hfiles.size() << "\n";
    std::cerr << "edges: " << compact_deps.size() - files.size() << "\n";

    size_t nlocal_deps = 0;
    size_t none_deps = 0;
    size_t nmulti_deps = 0;
    for (const auto& ld : local_deps) nlocal_deps += ld.size();
    for (const auto& od : one_deps) none_deps += od.size();
    for (const auto& md : multi_deps) nmulti_deps += md.size();

    std::cerr << "  local: " << nlocal_deps << "\n";
    std::cerr << "  solid: " << none_deps << "\n";
    std::cerr << "   soft:\n";
    std::cerr << "     groups: " << multi_group.size() << "\n";
    std::cerr << "     soft  : " << nmulti_deps << "\n";

    size_t total_ones =
        std::count_if(local_deps.begin(), local_deps.end(),
                      [](auto& deps) { return deps.size() == 1; });
    size_t total_inv_ones =
        std::count_if(inverse_deps.begin(), inverse_deps.end(),
                      [](auto& deps) { return deps.size() == 1; });
    std::cerr << " 1->: " << total_ones << "\n";
    std::cerr << " <-1: " << total_inv_ones << "\n";
  }

  std::vector<size_t> sources() const {
    std::vector<size_t> sources;
    for (size_t id = 0; id < files.size(); ++id) {
      if (inverse_deps[id].empty() && !local_deps[id].empty()) {
        sources.push_back(id);
      }
    }
    return sources;
  }

  std::vector<size_t> sinks() const {
    std::vector<size_t> sinks;
    for (size_t id = 0; id < files.size(); ++id) {
      if (!inverse_deps[id].empty() && local_deps[id].empty()) {
        sinks.push_back(id);
      }
    }
    return sinks;
  }

  size_t degout(size_t n) const { return local_deps[n].size(); }
  size_t degin(size_t n) const { return inverse_deps[n].size(); }

  size_t maxout() const {
    size_t total = 0;
    for (const auto& outs : local_deps) total = std::max(total, outs.size());
    return total;
  }
  size_t maxin() const {
    size_t total = 0;
    for (const auto& outs : inverse_deps) total = std::max(total, outs.size());
    return total;
  }
};

template <typename T, typename F>
std::vector<T> getTop(const std::vector<T>& values, F&& score) {
  std::vector<T> results;
  std::invoke_result_t<F, T> last_score = 0;
  for (const auto& v : values) {
    auto cur_score = score(v);
    if (cur_score < last_score) continue;
    if (cur_score > last_score) results.clear();
    last_score = cur_score;
    results.push_back(v);
  }
  return results;
}

Index resolve_index(std::string_view root_dir, std::string_view db_path,
                    bool local_resolve = true, bool header_only = true,
                    bool proximate = true) {
  timeit;
  Index index;
  static const std::unordered_set<std::string> header_extensions{".h"};

  std::unordered_map<std::string_view, std::vector<size_t>> file_index;

  DepDatabase db;
  db.open(db_path);

  index.files = db.select_all_files();
  index.local_deps.resize(index.files.size());
  index.one_deps.resize(index.files.size());
  index.multi_deps.resize(index.files.size());
  index.multi_srink_deps.resize(index.files.size());
  index.inverse_deps.resize(index.files.size());

  for (size_t id = 0; id < index.files.size(); ++id) {
    std::string_view file_view = index.files[id];
    file_view.remove_prefix(root_dir.size() + 1);
    index.files[id] = file_view;
    file_view = index.files[id];
    // std::filesystem::path path{file_view};
    // auto parent = path.parent_path().generic_string();
    for (const auto chunk : split(file_view, '/')) {
      std::string_view file_suffix(chunk.begin(),
                                   file_view.end() - chunk.begin());
      file_index[file_suffix].push_back(id);
    }
    // break;
  }

  std::unordered_map<size_t, size_t> collision_stats;
  // std::cerr << (file_index) << "\n";
  auto deps = db.select_all_deps();
  for (const auto& [id, orig_dep] : deps) {
    std::string_view dep{orig_dep};
    std::filesystem::path from_dir = index.files[id];
    if (header_only && !header_extensions.count(from_dir.extension())) {
      continue;
    }
    index.hfiles.insert(id);
    from_dir = from_dir.has_parent_path() ? from_dir.parent_path() : "";

    if (local_resolve) {
      std::string local_name{
          (from_dir / dep).lexically_normal().generic_string()};
      if (auto it = file_index.find(local_name); it != file_index.end()) {
        auto& rdeps = index.local_deps[id];
        rdeps.insert(rdeps.end(), it->second.begin(), it->second.end());
        continue;
      } else {
        while (dep.rfind("./", 0) == 0 || dep.rfind("../", 0) == 0) {
          dep.remove_prefix(2);
          if (!dep.empty() && dep.front() == '/') dep.remove_prefix(1);
        }
      }
    }

    // if (!proximate) continue;
    auto it = file_index.find(std::string{dep});
    if (it == file_index.end()) {
      continue;
    }

    collision_stats[it->second.size()]++;

    if (it->second.size() == 1) {
      auto& rdeps = index.one_deps[id];
      rdeps.insert(rdeps.end(), it->second.begin(), it->second.end());
    } else if (it->second.size() > 1) {
      // auto pos = dep.rfind('/');
      std::string name{dep};
      //     std::string{dep.substr(pos != std::string_view::npos ? pos : 0)};
      auto [mgit, inserted] = index.multi_group_id.emplace(name, 0);
      if (inserted) {
        mgit->second = index.multi_group.size();
        index.multi_group.push_back(it->second);
      }
      // index.multi_deps[id].insert(index.multi_deps[id].end(),
      //                             it->second.begin(), it->second.end());
      index.multi_deps[id].push_back(mgit->second);
      const auto& fname1 = index.files[id];
      index.multi_srink_deps[id] =
          getTop(it->second, [&index, &fname1](const size_t f2) {
            const auto& fname2 = index.files[f2];
            // return getCommonChunks(fname1, fname2);
            return getLCP(fname1, fname2).size();
          });
    }
  }
  std::cerr << collision_stats << "\n";
  std::cerr << "deps:" << deps.size() << "\n";
  for (size_t id = 0; id < index.local_deps.size(); ++id) {
    for (auto toid : index.local_deps[id])
      index.inverse_deps[toid].push_back(id);
  }

  for (size_t id = 0; id < index.local_deps.size(); ++id) {
    index.compact_ids.push_back(index.compact_deps.size());
    for (auto dep : index.local_deps[id]) {
      index.compact_deps.push_back(dep);
    }
    index.compact_deps.push_back(~size_t{});
  }

  return index;
}

int getLPSLength(const std::string& s) {
  int res = 0;
  int n = s.length();

  // iterating over all possible lengths
  for (int len = 1; len < n; len++) {
    // Starting index of suffix
    int j = s.length() - len;

    bool flag = true;

    // comparing proper prefix with suffix of length 'len'
    for (int k = 0; k < len; k++) {
      if (s[k] != s[j + k]) {
        flag = false;
        break;
      }
    }

    // if they match, update the result
    if (flag) res = len;
  }

  return res;
}

int main(int argc, char* argv[]) {
  std::string_view root_dir =
      "/home/user/playground/depgraph/benchmark/llvm-project";
  std::string_view db_path = "/home/user/playground/depgraph/.db/llvm-dep.db";

  bool local_resolve = true;
  bool header_only = false;
  bool proimate = false;

  // parse(root_dir, db_path);

  auto index =
      resolve_index(root_dir, db_path, local_resolve, header_only, proimate);
  index.stats(std::cerr);

  std::unordered_map<size_t, std::vector<size_t>> tree_breaker;

  std::vector<size_t> sources = index.sources();
  std::vector<size_t> sinks = index.sinks();

  std::unordered_map<size_t, std::vector<size_t>> leave_stats;
  std::vector<std::vector<size_t>> depstep;
  for (size_t sink : sinks) {
    const auto& parents = index.inverse_deps[sink];
    leave_stats[sink].insert(leave_stats[sink].end(), parents.begin(),
                             parents.end());
    depstep.push_back(parents);
  }

  std::sort(depstep.begin(), depstep.end());
  for (int i = 0; i < 10; ++i) {
    std::cerr << depstep[i] << "\n";
  }

  std::cerr << "sources:" << sources.size() << "\n";
  std::cerr << "sinks  :" << sinks.size() << "\n";

  size_t ntree_breaker = 0;
  std::vector<size_t> masks(index.files.size(), 0);
  size_t to_64 = index.files.size() / 64 + 1;

  auto dfs = [&]() {
    timeit;
    std::vector<bool> visited(index.files.size(), false);
    size_t n = 0;

    auto dfs_iter = [&](const auto& self, size_t node) -> size_t {
      ++n;
      visited[node] = true;
      size_t mask = 1 << (node / to_64);
      for (auto dep : index.local_deps[node]) {
        if (visited[dep]) {
          tree_breaker[node].push_back(dep);
          ntree_breaker++;
          continue;
        }
        mask |= self(self, dep);
      }
      masks[node] = mask;
      return mask;
    };
    std::vector<size_t> nodes = sources;
    for (auto src : nodes) dfs_iter(dfs_iter, src);
    std::cerr << n << "\n";
  };

  auto dfs_compact = [&]() {
    timeit;
    std::vector<bool> visited(index.files.size(), false);
    size_t n = 0;

    auto dfs_iter = [&](const auto& self, size_t node) -> size_t {
      ++n;
      visited[node] = true;
      size_t mask = 1 << (node / to_64);
      for (auto dep = index.compact_deps.begin() + index.compact_ids[node];  //
           *dep != ~size_t{}; ++dep) {
        if (visited[*dep]) {
          tree_breaker[node].push_back(*dep);
          ntree_breaker++;
          continue;
        }
        mask |= self(self, *dep);
      }
      masks[node] = mask;
      return mask;
    };
    std::vector<size_t> nodes = sources;
    for (auto src : nodes) dfs_iter(dfs_iter, src);
    std::cerr << n << "\n";
  };

  // std::cerr << masks << "\n";
  auto bfs = [&]() -> void {
    std::vector<bool> visited(index.files.size(), false);

    std::vector<size_t> nodes = sources;
    std::vector<size_t> next_nodes;

    size_t n = 0;
    while (!nodes.empty()) {
      for (auto next : nodes) {
        ++n;
        for (auto dep : index.local_deps[next]) {
          if (visited[dep]) continue;
          visited[dep] = true;
          next_nodes.push_back(dep);
        }
      }

      std::swap(nodes, next_nodes);
      next_nodes.clear();
    }

    // std::cerr << n << "\n";
  };

  auto bfsearch = [&](size_t n1, size_t n2) -> bool {
    if (~masks[n1] & (1 << (n2 / to_64))) return false;
    std::vector<bool> visited(index.files.size(), false);

    std::vector<size_t> nodes = {n1};
    std::vector<size_t> next_nodes;

    size_t n = 0;
    while (!nodes.empty()) {
      for (auto next : nodes) {
        ++n;
        for (auto dep : index.local_deps[next]) {
          if (dep == n2) return true;
          if (visited[dep]) continue;
          visited[dep] = true;
          if (~masks[dep] & (1 << (n2 / to_64))) continue;
          next_nodes.push_back(dep);
        }
      }

      std::swap(nodes, next_nodes);
      next_nodes.clear();
    }
    return false;
  };

  auto bfs_context = [&]() -> void {
    std::vector<bool> visited(index.files.size(), false);

    using Context = std::vector<size_t>;
    using File = std::pair<size_t, Context>;

    std::vector<File> nodes;
    for (auto sink : sinks) nodes.emplace_back(sink, Context{});
    std::vector<File> next_nodes;

    std::unordered_map<size_t, Context> next_ctx;

    auto mem = [&] {
      size_t total = 0;
      // total += memory(nodes).size;
      // total += memory(next_nodes).size;
      // total += memory(next_ctx).size;
      return total;
    };

    size_t n = 0;
    size_t max_mem = 0;
    while (!nodes.empty()) {
      size_t cur_mem = mem();
      if (max_mem < cur_mem) {
        max_mem = cur_mem;
        std::cerr << "mem: " << cur_mem << "\n";
      }
      // parallel
      for (auto [next, ctx] : nodes) {
        if (visited[next]) std::cerr << "dublicate\n";
        visited[next] = true;
        for (auto dep : index.inverse_deps[next]) {
          auto& ctx = next_ctx[dep];
          ctx.push_back(next);
          if (ctx.size() == index.local_deps[dep].size()) {
            next_nodes.emplace_back(dep, std::move(ctx));
            next_ctx.erase(dep);
          }
        }
      }

      std::swap(nodes, next_nodes);
      next_nodes.clear();
    }

    // std::cerr << n << "\n";
  };

  std::vector<std::optional<size_t>> group_index;
  group_index.resize(index.files.size());

  {
    size_t group_id = 0;
    for (auto& group : index.multi_group) {
      for (auto id : group) {
        group_index[id].emplace(group_id);
      }
      ++group_id;
    }
  }

  std::vector<std::vector<bool>> group_reach;
  group_reach.resize(index.files.size(),
                     std::vector<bool>(index.multi_group.size(), false));

  std::vector<std::vector<size_t>> group_edges;
  // not done
  auto dfs_multy = [&]() {
    timeit;
    std::vector<bool> visited(index.files.size(), false);
    size_t n = 0;

    auto dfs_iter = [&](const auto& self,
                        size_t node) -> std::unordered_set<size_t> {
      ++n;
      visited[node] = true;

      std::unordered_set<size_t> group_nodes;
      for (auto dep : index.local_deps[node]) {
        for (auto g : self(self, dep)) {
          group_nodes.insert(g);
        }
      }
      for (auto dep : index.one_deps[node]) {
        for (auto g : self(self, dep)) {
          group_nodes.insert(g);
        }
      }
      for (auto mdep : index.multi_deps[node]) {
        for (auto dep : index.multi_group[mdep]) {
          for (auto g : self(self, dep)) {
            group_nodes.insert(g);
          }
        }
      }

      size_t mask = 1 << (node / to_64);
      for (auto dep = index.compact_deps.begin() + index.compact_ids[node];  //
           *dep != ~size_t{}; ++dep) {
        if (visited[*dep]) {
          tree_breaker[node].push_back(*dep);
          ntree_breaker++;
          continue;
        }
        self(self, *dep);
      }
      masks[node] = mask;
      return {};
    };
    std::vector<size_t> nodes = sources;
    for (auto src : nodes) dfs_iter(dfs_iter, src);
    std::cerr << n << "\n";
  };
  // {
  //   timeit;
  //   dfs();
  // }
  // {
  //   timeit;
  //   dfs_compact();
  // }
  // {
  //   timeit;
  //   bfs_context();
  // }

  // std::cout << "digraph {\n";
  // std::cout << "  rankdir=LR;\n";
  // for (size_t n1 = 0; n1 < index.one_deps.size(); ++n1) {
  //   const auto& n2s = index.one_deps[n1];
  //   if (n2s.empty()) continue;
  //   for (auto n2 : n2s) std::cout << "  " << n1 << " -> " << n2 << ";\n";
  // }
  // std::cout << "}\n";

  {
    size_t total = 0;
    for (size_t f1 = 0; f1 < index.files.size(); ++f1) {
      const auto& md = index.multi_deps[f1];
      for (const auto& mg : md) {
        total += index.multi_group[mg].size();
      }
    }
    std::cerr << "total mg:" << total << "\n";
  }
  {
    size_t total = 0;
    for (size_t f1 = 0; f1 < index.files.size(); ++f1) {
      total += index.multi_srink_deps[f1].size();
    }
    std::cerr << "total shrinked mg:" << total << "\n";
  }

  return 0;
}

int main0(int argc, char* argv[]) {
  std::filesystem::path root_dir =
      "/home/user/playground/depgraph/benchmark/OpenBCM";
  auto files = walk(root_dir, 0);

  PathCompressor compressor;
  std::unordered_map<std::string, Folder> folders;
  std::unordered_map<std::string_view, std::vector<std::string_view>> deps;

  timeit;

  unsigned file_id = 0;
  for (const auto& file : files) {
    ++file_id;

    std::string foldername = compressor.compress(
        file.lexically_relative(root_dir)  //
                                           // .parent_path()                 //
            .generic_string());

    auto [folder_it, inserted] = folders.emplace(foldername, Folder{});
    folder_it->second.push_back(file_id);
    if (!inserted) continue;

    std::string_view folder_view{folder_it->first};
    while (true) {
      deps[folder_view].emplace_back(folder_it->first);
      int pos = folder_view.find('/');
      if (pos == std::string_view::npos) break;
      folder_view.remove_prefix(pos + 1);
      pos = folder_view.find('/');
    }
  }
  std::cerr << "deps      : " << memory(deps) << "\n";
  std::cerr << "folders   : " << memory(folders) << "\n";
  std::cerr << "compressor: " << memory(compressor) << "\n";

  // std::cerr << "deps      : " << deps << "\n";

  return 0;
}
