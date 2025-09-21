

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <fstream>
#include <functional>
#include <iostream>
#include <vector>

#include "graph.h"
#include "util.h"

struct Node {
  size_t id;

  size_t order;
  size_t level;

  size_t rev_order;
  size_t rev_level;

  size_t Tin;
  size_t Tout;
  std::vector<size_t> visited;
};

template <>
DotNode to_dot(const size_t& node) {
  return DotNode("");
}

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
  return DotNode(std::to_string(node.id))
      .set_label(ss.str())
      .set_pos(node.order, node.level)  //
      // .set_pos(node.rev_order, node.level)  //
      // .set_pos(node.order, node.rev_level)  //
      // .set_pos(node.rev_order, node.rev_level)  //
      ;
}

// input: adj -- adjacency list of G
// output: components -- the strongy connected components in G
// output: adj_cond -- adjacency list of G^SCC (by root vertices)
auto strongly_connected_components(const Graph<size_t>& g) {
  auto dfs = [](const auto& self, size_t v, std::vector<bool>& visited,
                std::vector<std::vector<size_t>> const& adj,
                std::vector<size_t>& output) -> void {
    visited[v] = true;
    for (auto u : adj[v])
      if (!visited[u]) self(self, u, visited, adj, output);
    output.push_back(v);
  };

  auto& adj = g.deps;
  size_t n = adj.size();
  std::vector<std::vector<size_t>> components;
  std::vector<std::vector<size_t>> adj_cond;

  std::vector<size_t>
      order;  // will be a sorted list of G's vertices by exit time

  std::vector<bool> visited;
  visited.assign(n, false);

  // first series of depth first searches
  for (size_t i = 0; i < n; i++)
    if (!visited[i]) dfs(dfs, i, visited, adj, order);

  // create adjacency list of G^T
  auto& adj_rev = g.back_deps;

  visited.assign(n, false);

  std::vector<size_t> roots(n, 0);  // gives the root vertex of a vertex's SCC
  for (auto it = order.rbegin(); it != order.rend(); ++it) {
    auto v = *it;
    if (visited[v]) continue;

    std::vector<size_t> component;
    dfs(dfs, v, visited, adj_rev, component);
    components.push_back(component);
    for (auto u : component) roots[u] = components.size() - 1;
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

  std::vector<Node> nodes;
  for (size_t n = 0; n < components.size(); ++n) {
    nodes.emplace_back(Node{.id = n});
  }
  return Graph<Node>{nodes, adj_cond};
}

template <typename Node, typename F>
void sort_graph(Graph<Node>& g, F key) {
  std::vector<size_t> pivot;

  for (size_t n = 0; n < g.size(); ++n) pivot.push_back(n);
  std::sort(pivot.begin(), pivot.end(),
            [&key, &g](auto n1, auto n2) { return key(n1) < key(n2); });

  pivot = [&pivot]() {
    std::vector<size_t> ids(pivot.size(), 0);
    for (size_t n = 0; n < pivot.size(); ++n) {
      ids[pivot[n]] = n;
    }
    return ids;
  }();

  for (auto& dep : g.deps)
    for (auto& v : dep) v = pivot[v];

  for (auto& dep : g.back_deps)
    for (auto& v : dep) v = pivot[v];

  for (int i = 0; i < g.size(); i++) {
    while (pivot[i] != i) {
      std::swap(g.deps[i], g.deps[pivot[i]]);
      std::swap(g.back_deps[i], g.back_deps[pivot[i]]);
      std::swap(g.nodes[i], g.nodes[pivot[i]]);
      std::swap(pivot[i], pivot[pivot[i]]);
    }
  }
}

int main(int argc, char* argv[]) {
  auto g = Graph<size_t>::rand(20, 30);

  sort_graph(g, [&g](size_t n) { return g.deps[n].size(); });

  for (auto& deps : g.deps) {
    std::sort(deps.begin(), deps.end(), [&g](size_t lhs, size_t rhs) {
      return g.back_deps[lhs].size() > g.back_deps[rhs].size();
    });
  }
  for (auto& deps : g.back_deps) {
    std::sort(deps.begin(), deps.end(), [&g](size_t lhs, size_t rhs) {
      return g.deps[lhs].size() > g.deps[rhs].size();
    });
  }

  Graph gg = strongly_connected_components(g);

  struct RevAssigner : Graph<Node>::Walker {
    virtual void on_enter(Node& node) const { node.rev_level = 0; };

    virtual void on_exit_child(Node& node, const Node& child) const {
      node.rev_level = std::max(node.rev_level, child.rev_level + 1);
    };
    virtual void on_exit(Node& node) const { node.rev_order = order++; };
    mutable size_t order = 0;
  };

  struct Assigner : Graph<Node>::Walker {
    virtual void on_enter(Node& node) const { node.level = 0; };
    virtual void on_exit_child(Node& node, const Node& child) const {
      node.level = std::max(node.level, child.level + 1);
    };
    virtual void on_exit(Node& node) const { node.order = order++; };
    mutable size_t order = 0;
  };
  gg.dfs(Assigner{}, /*reverse*/ false);
  gg.dfs(RevAssigner{}, /*reverse*/ true);

  {
    std::ofstream of{"example.dot"};
    gg.dot(of);
  }
  // getchar();
  {
    // sort_graph(gg, [](const Node& node) { return node.rev_order; });
    // gg.dfs(Assigner{}, /*reverse*/ false);
    // gg.dfs(RevAssigner{}, /*reverse*/ true);
    // sort_graph(gg, [](const Node& node) { return node.order; });
    // gg.dfs(Assigner{}, /*reverse*/ false);
    // gg.dfs(RevAssigner{}, /*reverse*/ true);

    std::ofstream of{"example.dot"};
    gg.dot(of);
  }

  return 0;
}