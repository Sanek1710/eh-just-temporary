from random import random
import networkx as nx

N = 10
M = 10*3

nodes = [i for i in range(N)]
edges = []

for n1 in nodes:
  for n2 in nodes:
    if random() < M / N**2:
      edges.append((n1, n2))

g = nx.DiGraph()
g.add_nodes_from(nodes)
g.add_edges_from(edges)

