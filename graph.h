#pragma once

#include <cstddef>
#include <iomanip>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include "util/timer.h"

class DotNode {
 public:
  DotNode(std::string identifier) : identifier(identifier) {
    label = identifier;
  }

  DotNode& set_label(std::string_view value) {
    // label = identifier;
    // label += ": ";
    label = value;
    return *this;
  }

  DotNode& set_pos(size_t x, size_t y) {
    pos = std::to_string(x);
    pos += ',';
    pos += std::to_string(y);
    pos += '!';
    return *this;
  }

  std::string to_string() {
    std::stringstream ss;
    ss  << " [";
    if (!label.empty()) ss << "label=" << std::quoted(label) << ", ";
    if (!pos.empty()) ss << "pos=" << std::quoted(pos) << ", ";
    ss << "];";
    return ss.str();
  }

  std::string identifier;
  std::string label;
  std::string pos;
};

template <typename T>
DotNode to_dot(const T& node);

template <typename T = size_t>
struct Graph {
  struct Walker {
    virtual void on_enter(T& node) const {};
    virtual void on_exit_child(T& node, const T& child) const {};
    virtual void on_exit(T& node) const {};
  };

  std::vector<T> nodes;
  std::vector<std::vector<size_t>> deps;
  std::vector<std::vector<size_t>> back_deps;

  std::vector<size_t> compact_nodes;
  std::vector<size_t> compact_deps;

  Graph() = default;
  Graph(std::vector<T> nodes, std::vector<std::vector<size_t>> edges)
      : nodes(nodes), deps(edges) {
    back_deps.resize(nodes.size());
    for (size_t n1 = 0; n1 < nodes.size(); ++n1) {
      for (size_t n2 : deps[n1]) {
        back_deps[n2].push_back(n1);
      }
    }
  }

  void compact() {
    timeit;
    compact_deps.clear();
    compact_deps.resize(nodes.size(), 0);
    for (auto n1 = 0; n1 < nodes.size(); ++n1) {
      compact_deps[n1] = compact_deps.size();
      compact_deps.insert(compact_deps.end(), deps[n1].begin(), deps[n1].end());
      compact_deps.push_back(~size_t{});
    }
  }
  std::vector<size_t>::const_iterator get_compdeps(size_t n) const {
    return compact_deps.begin() + compact_deps[n];
  }

  static Graph rand(size_t N, size_t E) {
    Graph g;
    for (size_t n = 0; n < N; ++n) g.nodes.push_back(n);
    g.deps.resize(g.nodes.size());
    g.back_deps.resize(g.nodes.size());

    for (size_t n1 = 0; n1 < g.nodes.size(); ++n1) {
      auto& deps = g.deps[n1];
      size_t e = std::rand() % (2 * E / N + 1);
      for (int i = 0; i < e; ++i) {
        size_t n2 = std::rand() % g.nodes.size();
        deps.push_back(n2);
        g.back_deps[n2].push_back(n1);
      }
    }
    return g;
  }

  size_t size() const { return nodes.size(); }
  size_t edges_size() const {
    size_t total_edges = 0;
    for (const auto& dep : deps) total_edges += dep.size();
    return total_edges;
  }

  // void print(std::ostream& os) const {
  //   for (const auto& dep : deps) {
  //     // os << dep;
  //   }
  // }

  void dfs(const Walker& walker, bool reverse = false) {
    std::vector<bool> visited(nodes.size(), false);
    auto& tdeps = reverse ? back_deps : deps;

    auto dfs_iter = [this, &visited, &walker, &tdeps](const auto& self,
                                                      size_t v) -> void {
      visited[v] = true;
      walker.on_enter(nodes[v]);
      for (auto u : tdeps[v]) {
        if (!visited[u]) self(self, u);
        walker.on_exit_child(nodes[v], nodes[u]);
      }
      walker.on_exit(nodes[v]);
    };
    for (size_t n = 0; n < nodes.size(); ++n) {
      if (!visited[n]) dfs_iter(dfs_iter, n);
    }
  }

  void dot(std::ostream& os) const {
    os << "digraph {\n  ";
    os << "node [shape=rect];\n  ";
    for (auto n1 = 0; n1 < nodes.size(); ++n1) {
      os << n1 << to_dot(nodes[n1]).to_string() << "\n";
    }
    os << "\n";
    for (auto n1 = 0; n1 < nodes.size(); ++n1) {
      for (auto n2 : deps[n1]) os << "  " << n1 << "->" << n2 << ";\n";
    }
    os << "}\n";
  }
};
