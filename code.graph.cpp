

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <ostream>
#include <queue>
#include <sstream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "graph.h"
#include "parse.h"
#include "util.h"
#include "util/timer.h"

struct Node {
  size_t order;
  size_t level;

  size_t rev_order;
  size_t rev_level;

  size_t Tin;
  size_t Tout;
  std::vector<size_t> visited;

  std::vector<size_t> group;
};

template <>
DotNode to_dot(const Node& node) {
  std::stringstream ss;
  // ss << node.group;
  ss                                       //
      << node.order << ", " << node.level  //
      << "\n"
      << node.rev_order << ", " << node.rev_level  //
      // << "\n"
      // << "[" << node.Tin << ", " << node.Tout << "]"  //
      // << "\n"
      // << node.visited  //
      ;
  return DotNode(std::to_string(node.order))
      .set_label(ss.str())
      .set_pos(node.order, node.level)          //
      .set_pos(node.rev_order, node.rev_level)  //
      ;
}

template <>
DotNode to_dot(const size_t& node) {
  return DotNode(std::to_string(node));
}

void assign_levels(Graph<Node>& g) {
  std::vector<bool> visited(g.nodes.size(), false);
  size_t rev_order = 0;

  // struct Assigner : Graph<Node>::Walker {
  //   virtual void on_enter(Node& node) { node.level = 0; };
  //   virtual void on_exit_child(Node& node, const Node& child) {
  //     node.level = std::max(node.level, child.level + 1);
  //   };
  //   virtual void on_exit(Node& node) { node.rev_order = ++order; };
  //   size_t order = 0;
  // } assigner;

  // g.dfs(assigner);

  auto dfs_iter = [&g, &visited, &rev_order](const auto& self,
                                             size_t v) -> size_t {
    visited[v] = true;

    g.nodes[v].level = 0;
    for (auto u : g.deps[v]) {
      if (!visited[u]) self(self, u);
      g.nodes[v].level = std::max(g.nodes[v].level, g.nodes[u].level + 1);
    }
    g.nodes[v].rev_order = rev_order++;
    return g.nodes[v].level;
  };
  for (size_t n = 0; n < g.nodes.size(); ++n) {
    if (!visited[n]) dfs_iter(dfs_iter, n);
  }
}

void smart_traverse(Graph<Node>& g) {
  std::vector<bool> visited(g.nodes.size(), false);
  size_t T = 0;
  auto dfs_iter = [&g, &visited, &T](const auto& self, size_t v) -> void {
    visited[v] = true;

    g.nodes[v].Tin = T++;
    for (auto u : g.deps[v]) {
      if (visited[u]) {
        g.nodes[v].visited.push_back(u);
        continue;
      }

      self(self, u);
      for (size_t uvisited : g.nodes[u].visited)
        g.nodes[v].visited.push_back(uvisited);
    }
    g.nodes[v].Tout = T++;
  };
  for (size_t n = 0; n < g.nodes.size(); ++n) {
    if (!visited[n]) dfs_iter(dfs_iter, n);
  }
}

void assign_rev_stats(Graph<Node>& g) {
  std::vector<bool> visited(g.nodes.size(), false);
  size_t order = 0;
  auto dfs_iter = [&g, &visited, &order](const auto& self, size_t v) -> size_t {
    visited[v] = true;

    g.nodes[v].rev_level = 0;
    for (auto it = g.back_deps[v].rbegin(); it != g.back_deps[v].rend(); ++it) {
      auto u = *it;
      if (!visited[u]) self(self, u);
      g.nodes[v].rev_level =
          std::max(g.nodes[v].rev_level, g.nodes[u].rev_level + 1);
    }
    // TODO: fihure out why
    g.nodes[v].order = order++;
    return g.nodes[v].rev_level;
  };
  for (size_t n = g.nodes.size() - 1; n + 1 > 0; --n) {
    if (!visited[n]) dfs_iter(dfs_iter, n);
  }
}

auto reachability_matrix(Graph<Node>& g) {
  std::vector<bool> visited(g.nodes.size(), false);
  auto dfs_iter = [&g, &visited](const auto& self, size_t v) -> void {
    visited[v] = true;
    for (auto u : g.deps[v]) {
      if (!visited[u]) self(self, u);
    }
  };
  std::vector<std::vector<bool>> reachability;
  for (size_t n = 0; n < g.nodes.size(); ++n) {
    visited.assign(g.nodes.size(), false);
    dfs_iter(dfs_iter, n);
    reachability.push_back(visited);
  }
  return reachability;
}

// input: adj -- adjacency list of G
// output: components -- the strongy connected components in G
// output: adj_cond -- adjacency list of G^SCC (by root vertices)
void strongly_connected_components(std::vector<std::vector<size_t>> const& adj,
                                   std::vector<std::vector<size_t>>& components,
                                   std::vector<std::vector<size_t>>& adj_cond) {
  auto dfs = [](const auto& self, size_t v, std::vector<bool>& visited,
                std::vector<std::vector<size_t>> const& adj,
                std::vector<size_t>& output) -> void {
    visited[v] = true;
    for (auto u : adj[v])
      if (!visited[u]) self(self, u, visited, adj, output);
    output.push_back(v);
  };

  size_t n = adj.size();
  components.clear(), adj_cond.clear();

  std::vector<size_t>
      order;  // will be a sorted list of G's vertices by exit time

  std::vector<bool> visited;
  visited.assign(n, false);

  // first series of depth first searches
  for (size_t i = 0; i < n; i++)
    if (!visited[i]) dfs(dfs, i, visited, adj, order);

  // create adjacency list of G^T
  std::vector<std::vector<size_t>> adj_rev(n);
  for (size_t v = 0; v < n; v++)
    for (size_t u : adj[v]) adj_rev[u].push_back(v);

  visited.assign(n, false);
  std::reverse(order.begin(), order.end());

  std::vector<size_t> roots(n, 0);  // gives the root vertex of a vertex's SCC

  // second series of depth first searches
  for (auto v : order)
    if (!visited[v]) {
      std::vector<size_t> component;
      dfs(dfs, v, visited, adj_rev, component);
      components.push_back(component);
      size_t root = *std::min_element(std::begin(component), end(component));
      for (auto u : component) roots[u] = root;
    }

  std::vector<size_t> root_idxs(n, 0);
  for (size_t i = 0; i < components.size(); ++i) {
    root_idxs[components[i][0]] = i;
  }
  for (size_t i = 0; i < roots.size(); ++i) {
    roots[i] = root_idxs[roots[i]];
  }

  // add edges to condensation graph
  adj_cond.assign(components.size(), {});
  for (size_t v = 0; v < n; v++) {
    for (auto u : adj[v]) {
      if (roots[v] == roots[u]) continue;
      auto& adj_root = adj_cond[roots[v]];
      if (std::find(adj_root.begin(), adj_root.end(), roots[u]) !=
          adj_root.end())
        continue;
      adj_root.push_back(roots[u]);
    }
  }
}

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
std::string getLCP(std::string_view s1, std::string_view s2) {
  std::string prefix = "";
  int i = 0;
  while (i < s1.length() && i < s2.length() && s1[i] == s2[i]) {
    prefix += s1[i];
    i++;
  }
  return prefix;
}

Graph<size_t> resolve_index(std::string_view root_dir, std::string_view db_path,
                            bool local_resolve = true,
                            bool super_local = false) {
  timeit;

  std::unordered_map<std::string_view, std::vector<size_t>> file_index;

  DepDatabase db;
  db.open(db_path);

  auto files = db.select_all_files();
  std::vector<std::vector<size_t>> resolved_deps;
  resolved_deps.resize(files.size());

  for (size_t id = 0; id < files.size(); ++id) {
    std::string_view file_view = files[id];
    file_view.remove_prefix(root_dir.size() + 1);
    files[id] = file_view;
    file_view = files[id];
    // std::filesystem::path path{file_view};
    // auto parent = path.parent_path().generic_string();
    for (const auto chunk : split(file_view, '/')) {
      std::string_view file_suffix(chunk.begin(),
                                   file_view.end() - chunk.begin());
      file_index[file_suffix].push_back(id);
    }
    // break;
  }

  std::unordered_map<std::string, size_t> file_group;

  // std::cerr << (file_index) << "\n";
  auto deps = db.select_all_deps();
  for (const auto& [id, orig_dep] : deps) {
    std::string_view dep{orig_dep};
    std::filesystem::path from_dir = files[id];

    from_dir = from_dir.has_parent_path() ? from_dir.parent_path() : "";

    if (local_resolve) {
      std::string local_name{
          (from_dir / dep).lexically_normal().generic_string()};
      if (auto it = file_index.find(local_name); it != file_index.end()) {
        auto& rdeps = resolved_deps[id];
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

    if (it->second.size() < 2) {
      auto& rdeps = resolved_deps[id];
      rdeps.insert(rdeps.end(), it->second.begin(), it->second.end());
      continue;
    }

    if (local_resolve && super_local) {
      const std::string& fname1 = files[id];
      auto tops = getTop(it->second, [&files, &fname1](const size_t f2) {
        const auto& fname2 = files[f2];
        return getLCP(fname1, fname2).size();
      });
      auto& rdeps = resolved_deps[id];
      rdeps.insert(rdeps.end(), tops.begin(), tops.end());
    } else {
      auto [grit, inserted] =
          file_group.emplace(std::string{dep}, files.size());
      if (inserted) {
        files.push_back(std::string{dep});
        resolved_deps.push_back(it->second);

        // condensate all same names
        // size_t last_gnode = it->second.back();
        // for (auto gnode : it->second) {
        //   resolved_deps[last_gnode].push_back(gnode);
        //   last_gnode = gnode;
        // }
      }

      auto& rdeps = resolved_deps[id];
      rdeps.push_back(grit->second);
    }
  }

  std::vector<size_t> file_ids;
  for (size_t n = 0; n < files.size(); ++n) {
    file_ids.push_back(n);
  }

  size_t total_deps = std::accumulate(
      resolved_deps.begin(), resolved_deps.end(), 0,
      [](auto val, const auto& dps) { return val + dps.size(); });

  std::cerr << "loaded:\n"
            << "  files: " << file_ids.size() << "\n"
            << "  deps : " << total_deps << "\n";

  return Graph{std::move(file_ids), std::move(resolved_deps)};
}

template <typename BinaryOp>
std::vector<bool> op(const std::vector<bool>& lhs,
                     const std::vector<bool>& rhs) {
  auto res = lhs;
  auto oper = BinaryOp{};
  for (size_t i = 0; i < res.size(); ++i) {
    res[i] = oper(res[i], rhs[i]);
  }
  return res;
}

std::vector<bool> operator^(const std::vector<bool>& lhs,
                            const std::vector<bool>& rhs) {
  return op<std::bit_xor<bool>>(lhs, rhs);
}
std::vector<bool> operator&(const std::vector<bool>& lhs,
                            const std::vector<bool>& rhs) {
  return op<std::bit_and<bool>>(lhs, rhs);
}
std::vector<bool> operator|(const std::vector<bool>& lhs,
                            const std::vector<bool>& rhs) {
  return op<std::bit_or<bool>>(lhs, rhs);
}

std::string to_string(const std::vector<bool>& lhs) {
  std::string res;
  res.reserve(lhs.size());
  for (auto b : lhs) {
    res.push_back(b ? '1' : '0');
  }
  return res;
}

static size_t ncheks_precheck = 0;
bool can_reach(const Graph<Node>& g, size_t n1, size_t n2) {
  if (n1 == n2) return true;

  auto pre_checker = [&g](size_t n1, size_t n2) {
    return (g.nodes[n1].order < g.nodes[n2].order &&
            g.nodes[n1].level > g.nodes[n2].level &&
            g.nodes[n1].rev_order > g.nodes[n2].rev_order &&
            g.nodes[n1].rev_level < g.nodes[n2].rev_level);
  };
  std::vector<bool> visited(g.nodes.size(), false);
  auto dfs_iter = [&g, &visited, n2, &pre_checker](const auto& self,
                                                   size_t v) -> bool {
    ++ncheks_precheck;
    visited[v] = true;
    for (auto u : g.deps[v]) {
      if (u == n2) return true;
      if (!visited[u]) {
        if (!pre_checker(u, n2)) {
          visited[u] = true;
          continue;
        }
        if (self(self, u)) return true;
      }
    }
    return false;
  };
  return dfs_iter(dfs_iter, n1);
}

static size_t ncheks_naive = 0;
bool can_reach_naive(const Graph<Node>& g, size_t n1, size_t n2) {
  if (n1 == n2) return true;

  std::vector<bool> visited(g.nodes.size(), false);
  auto dfs_iter = [&g, &visited, n2](const auto& self, size_t v) -> bool {
    ++ncheks_naive;
    visited[v] = true;
    for (auto u : g.deps[v]) {
      if (u == n2) return true;
      if (!visited[u]) {
        if (self(self, u)) return true;
      }
    }
    return false;
  };
  return dfs_iter(dfs_iter, n1);
}

static size_t ncheks_naive_full = 0;
auto can_reach_full_naive(const Graph<Node>& g, size_t n1) {
  // if (n1 == n2) return true;
  std::vector<bool> visited(g.nodes.size(), false);
  visited.assign(visited.size(), false);
  // std::vector<bool> visited(g.nodes.size(), false);
  // std::unordered_set<size_t> visited;
  auto dfs_iter = [&g, &visited](const auto& self, size_t v) -> void {
    ++ncheks_naive_full;
    visited[v] = true;
    // visited.insert(v);
    for (auto u : g.deps[v]) {
      // for (auto it = g.get_compdeps(v); *it != ~size_t{}; ++it) {
      // auto u = *it;
      if (!visited[u]) self(self, u);
      // if (!visited.count(u)) self(self, u);
    }
  };
  dfs_iter(dfs_iter, n1);
  return visited;
}

struct fifo {
  void push(size_t v) { ins.push_back(v); }

  size_t pop() {
    if (outs.empty()) {
      outs.insert(outs.end(), ins.rbegin(), ins.rend());
      ins.clear();
    }
    size_t val = outs.back();
    outs.pop_back();
    return val;
  }

  bool empty() const { return outs.empty() && ins.empty(); }
  void clear() { outs.clear(), ins.clear(); }

  std::vector<size_t> ins;
  std::vector<size_t> outs;
};

static size_t ncheks_naive_full_bfs = 0;
auto can_reach_full_bfs_naive(const Graph<Node>& g, size_t n1, fifo& q,
                              std::vector<bool>& visited) {
  q.clear();
  visited.assign(visited.size(), false);

  q.push(n1);
  visited[n1] = true;

  while (!q.empty()) {
    ++ncheks_naive_full_bfs;
    int v = q.pop();

    // for (int u : g.deps[v]) {
    for (auto it = g.get_compdeps(v); *it != ~size_t{}; ++it) {
      auto u = *it;
      if (!visited[u]) {
        visited[u] = true;
        q.push(u);
      }
    }
  }
}

static size_t ncheks_bfs = 0;
auto can_reach_bfs(const Graph<Node>& g, size_t n1, size_t n2, fifo& q,
                   std::vector<bool>& visited) {
  if (n1 == n2) return true;

  static auto pre_checker = [](const Graph<Node>& g, size_t n1, size_t n2) {
    return (g.nodes[n1].order < g.nodes[n2].order &&
            g.nodes[n1].level > g.nodes[n2].level &&
            g.nodes[n1].rev_order > g.nodes[n2].rev_order &&
            g.nodes[n1].rev_level < g.nodes[n2].rev_level);
  };
  visited.assign(visited.size(), false);
  q.clear();

  q.push(n1);
  visited[n1] = true;

  while (!q.empty()) {
    ++ncheks_bfs;
    int v = q.pop();

    for (int u : g.deps[v]) {
      if (u == n2) return true;
      if (!visited[u]) {
        visited[u] = true;
        if (!pre_checker(g, u, n2)) continue;
        q.push(u);
      }
    }
  }
  return false;
}

int main(int argc, char* argv[]) {
  std::cout << "Hello"
            << "\n";
  auto g = Graph<size_t>::rand(20, 30);
  // g = resolve_index("/home/user/playground/benchmark/openssl",
  //                   "/home/user/playground/depgraph/.db/openssl-dep.db");
  // g = resolve_index("/home/user/playground/benchmark/llvm-project",
  //                   "/home/user/playground/depgraph/.db/llvm-dep.db");
  g = resolve_index("/home/user/playground/benchmark/OpenBCM",
                    "/home/user/playground/depgraph/.db/dep.db");
  {
    std::ofstream of{"example.dot"};
    g.dot(of);
  }
  std::vector<std::vector<size_t>> components;
  std::vector<std::vector<size_t>> adj_cond;
  strongly_connected_components(g.deps, components, adj_cond);

  std::vector<Node> nodes;
  for (const auto& component : components) {
    nodes.push_back(Node{
        .order = nodes.size(),
        .level = 1,
        .group = component,
    });
  }
  Graph gg{nodes, adj_cond};
  std::cerr << "Condensed:\n"
            << "  nodes: " << gg.size() << "\n"
            << "  edges: " << gg.edges_size() << "\n";
  assign_levels(gg);
  assign_rev_stats(gg);
  smart_traverse(gg);
  {
    std::ofstream of{"example-c.dot"};
    gg.dot(of);
  }
  // std::cerr << components << "\n";
  // std::cerr << adj_cond << "\n";

  auto print = [](auto gg, auto cond) {
    for (size_t n1 = 0; n1 < gg.nodes.size(); ++n1) {
      for (size_t n2 = 0; n2 < gg.nodes.size(); ++n2) {
        bool v = cond(n1, n2);
        std::cerr << (v ? "\033[32m" : "\033[31m") << v << "\033[0m ";
      }
      std::cerr << "\n";
    }
    std::cerr << "\n";
  };
  auto check = [](auto gg, auto base, auto hypot) {
    size_t M[2][2] = {0, 0, 0, 0};
    for (size_t n1 = 0; n1 < gg.nodes.size(); ++n1) {
      for (size_t n2 = 0; n2 < gg.nodes.size(); ++n2) {
        M[base(n1, n2)][hypot(n1, n2)] += 1;
      }
    }

    size_t total = gg.nodes.size() * gg.nodes.size();
    for (int exp = 0; exp <= 1; ++exp) {
      for (int act = 0; act <= 1; ++act) {
        double percentage = 100. * M[exp][act] / total;
        printf("%d->%d: %10lu %6.2f%%\n", exp, act, M[exp][act], percentage);
      }
    }
    std::cerr << "\n";
  };

  // auto mtx = reachability_matrix(gg);
  // if (mtx.size() < 30)
  //   print(gg, [&mtx](size_t n1, size_t n2) {
  //     return (mtx[n1][n2] && n1 != n2);  //
  //   });

  // check(
  //     gg,
  //     [&mtx](size_t n1, size_t n2) {
  //       return (mtx[n1][n2] && n1 != n2);  //
  //     },
  //     [&gg](size_t n1, size_t n2) {
  //       return (gg.nodes[n1].order < gg.nodes[n2].order &&
  //               gg.nodes[n1].level > gg.nodes[n2].level &&
  //               gg.nodes[n1].rev_order > gg.nodes[n2].rev_order &&
  //               gg.nodes[n1].rev_level < gg.nodes[n2].rev_level);
  //     });

  // print(gg, [&gg](size_t n1, size_t n2) {
  //   return (true                                                //
  //           && gg.nodes[n1].order < gg.nodes[n2].order          //
  //           && gg.nodes[n1].level > gg.nodes[n2].level          //
  //           && gg.nodes[n1].rev_order > gg.nodes[n2].rev_order  //
  //           && gg.nodes[n1].rev_level < gg.nodes[n2].rev_level);
  // });

  // std::cerr << stats << "\n";
  // std::cerr << ranges_stats << "\n";
  size_t total = 0;
  size_t totalk = 0;

  std::cerr << "" << totalk << "\n";
  std::cerr << "" << total << "\n";

  std::vector<std::vector<bool>> mmm;
  if (true) {
    std::srand(17);
    stimeit("optimised dfs");
    for (size_t n1 = 0; n1 < gg.nodes.size(); ++n1) {
      // auto& row = mmm.emplace_back(std::vector<bool>{});
      for (int i = 0; i < 100; ++i) {
        size_t n2 = rand() % gg.nodes.size();
        bool result = can_reach(gg, n1, n2);
        // row.push_back(result);
      }
    }
    std::cerr << ncheks_precheck << "\n";
  }

  if (false) {
    std::srand(17);
    std::vector<bool> visited(g.nodes.size(), false);
    fifo q;

    stimeit("optimised bfs");
    for (size_t n1 = 0; n1 < gg.nodes.size(); ++n1) {
      for (int i = 0; i < 100; ++i) {
        size_t n2 = rand() % gg.nodes.size();
        bool result = can_reach_bfs(gg, n1, n2, q, visited);
      }
    }
    std::cerr << ncheks_precheck << "\n";
  }

  // std::vector<std::vector<bool>> mmm_naive;
  // {
  //   std::srand(17);
  //   stimeit("naive dfs");
  //   for (size_t n1 = 0; n1 < gg.nodes.size(); ++n1) {
  //     for (int i = 0; i < 100; ++i) {
  //       size_t n2 = rand() % gg.nodes.size();
  //       bool result = can_reach_naive(gg, n1, n2);
  //     }
  //     // if (n1 % 10000) std::cerr << ncheks_precheck << "\n";
  //   }
  //   std::cerr << ncheks_naive << "\n";
  // }
  {
    gg.compact();
    std::srand(17);
    stimeit("naive full dfs");
    for (size_t n1 = 0; n1 < gg.nodes.size(); ++n1) {
      std::vector<bool> visited = can_reach_full_naive(gg, n1);
      for (int i = 0; i < 100; ++i) {
        size_t n2 = rand() % gg.nodes.size();
        if (!(true)) continue;

        bool result = visited[n2];
      }
    }
    std::cerr << ncheks_naive_full << "\n";
  }

  {
    std::srand(17);
    std::vector<bool> visited(g.nodes.size(), false);
    stimeit("naive full bfs");
    fifo q;

    for (size_t n1 = 0; n1 < gg.nodes.size(); ++n1) {
      can_reach_full_bfs_naive(gg, n1, q, visited);
      for (int i = 0; i < 100; ++i) {
        size_t n2 = rand() % gg.nodes.size();
        bool result = visited[n2];
      }
    }
    std::cerr << ncheks_naive_full_bfs << "\n";
  }
  // print(gg, auto cond)
  // check(
  //     gg,  //
  //     [&mtx](size_t n1, size_t n2) { return (mtx[n1][n2] && n1 != n2); },
  //     [&mmm](size_t n1, size_t n2) { return (mmm[n1][n2] && n1 != n2); });

  std::cerr << "precheck      : " << ncheks_precheck << "\n";
  std::cerr << "naive         : " << ncheks_naive << "\n";
  std::cerr << "full naive    : " << ncheks_naive_full << "\n";
  std::cerr << "full naive bfs: " << ncheks_naive_full_bfs << "\n";
  std::cerr << "precheck bfs  : " << ncheks_bfs << "\n";
  return 0;
}
