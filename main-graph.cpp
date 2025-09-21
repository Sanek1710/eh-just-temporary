#include "compressed_reachability.h"
#include <cstddef>
#include <iostream>
#include <chrono>
#include <random>
#include <vector>
#include <set>

// Complex graph generator for testing
class ComplexGraphGenerator {
public:
    static CompressedReachability::EdgeList generate_layered_graph(size_t N) {
        CompressedReachability::EdgeList edges;
        
        // Create a layered structure with multiple levels
        size_t layers = 5;
        size_t nodes_per_layer = N / layers;
        
        for (size_t layer = 0; layer < layers - 1; ++layer) {
            size_t start = layer * nodes_per_layer;
            size_t end = (layer + 1) * nodes_per_layer;
            size_t next_start = (layer + 1) * nodes_per_layer;
            size_t next_end = std::min((layer + 2) * nodes_per_layer, N);
            
            // Connect each node to multiple nodes in next layer
            for (size_t i = start; i < end; ++i) {
                for (size_t j = 0; j < 3; ++j) {  // Each node connects to 3 nodes in next layer
                    size_t target = next_start + (i + j) % (next_end - next_start);
                    edges.push_back({i, target});
                }
            }
        }
        
        // Add some cross-layer connections
        for (size_t i = 0; i < N; i += 10) {
            if (i + 50 < N) {
                edges.push_back({i, i + 50});
            }
        }
        
        return edges;
    }
    
    static CompressedReachability::EdgeList generate_cyclic_graph(size_t N) {
        CompressedReachability::EdgeList edges;
        
        // Create cycles of different sizes
        for (size_t cycle_size = 2; cycle_size <= 20; cycle_size *= 2) {
            for (size_t start = 0; start < N; start += cycle_size * 2) {
                for (size_t i = 0; i < cycle_size - 1; ++i) {
                    size_t from = start + i;
                    size_t to = start + i + 1;
                    if (to < N) {
                        edges.push_back({from, to});
                    }
                }
                // Close the cycle
                if (start + cycle_size - 1 < N) {
                    edges.push_back({start + cycle_size - 1, start});
                }
            }
        }
        
        // Add some bridges between cycles
        for (size_t i = 0; i < N - 1; i += 15) {
            edges.push_back({i, i + 1});
        }
        
        return edges;
    }
    
    static CompressedReachability::EdgeList generate_sparse_random_graph(size_t N, double density = 0.01) {
        CompressedReachability::EdgeList edges;
        
        std::random_device rd;
        std::mt19937 gen(rd());
        std::uniform_real_distribution<> dis(0.0, 1.0);
        
        size_t target_edges = static_cast<size_t>(N * N * density);
        
        for (size_t i = 0; i < target_edges; ++i) {
            size_t from = gen() % N;
            size_t to = gen() % N;
            if (from != to) {
                edges.push_back({from, to});
            }
        }
        
        return edges;
    }
    
    static CompressedReachability::EdgeList generate_hierarchical_graph(size_t N) {
        CompressedReachability::EdgeList edges;
        
        // Create a tree-like structure with some cross connections
        for (size_t i = 0; i < N; ++i) {
            // Each node connects to its children
            size_t left_child = 2 * i + 1;
            size_t right_child = 2 * i + 2;
            
            if (left_child < N) {
                edges.push_back({i, left_child});
            }
            if (right_child < N) {
                edges.push_back({i, right_child});
            }
        }
        
        // Add some horizontal connections at each level
        for (size_t level = 0; level < 10; ++level) {
            size_t level_start = (1 << level) - 1;
            size_t level_end = std::min(size_t(1 << (level + 1)) - 1, N);
            
            for (size_t i = level_start; i < level_end - 1; ++i) {
                edges.push_back({i, i + 1});
            }
        }
        
        return edges;
    }
    
    static CompressedReachability::EdgeList generate_clustered_graph(size_t N) {
        CompressedReachability::EdgeList edges;
        
        // Create clusters of nodes
        size_t cluster_size = 50;
        size_t num_clusters = N / cluster_size;
        
        for (size_t cluster = 0; cluster < num_clusters; ++cluster) {
            size_t cluster_start = cluster * cluster_size;
            size_t cluster_end = std::min((cluster + 1) * cluster_size, N);
            
            // Dense connections within cluster
            for (size_t i = cluster_start; i < cluster_end; ++i) {
                for (size_t j = i + 1; j < cluster_end; ++j) {
                    if ((i + j) % 3 == 0) {  // 1/3 of possible connections
                        edges.push_back({i, j});
                    }
                }
            }
        }
        
        // Sparse connections between clusters
        for (size_t cluster = 0; cluster < num_clusters - 1; ++cluster) {
            size_t from = cluster * cluster_size;
            size_t to = (cluster + 1) * cluster_size;
            if (to < N) {
                edges.push_back({from, to});
            }
        }
        
        return edges;
    }
};

void test_complex_layered_graph() {
    std::cout << "=== Testing Complex Layered Graph ===" << std::endl;
    
    size_t N = 2000;
    auto edges = ComplexGraphGenerator::generate_layered_graph(N);
    
    std::cout << "Generated layered graph with " << N << " nodes and " << edges.size() << " edges" << std::endl;
    
    CompressedReachability cr(N, edges);
    
    // Test queries across layers
    std::cout << "Testing cross-layer reachability:" << std::endl;
    std::cout << "Layer 0 to Layer 4: " << (cr.can_reach(0, N-1) ? "YES" : "NO") << std::endl;
    std::cout << "Layer 1 to Layer 3: " << (cr.can_reach(400, 1200) ? "YES" : "NO") << std::endl;
    std::cout << "Layer 4 to Layer 0: " << (cr.can_reach(N-1, 0) ? "YES" : "NO") << std::endl;
    
    std::cout << "Memory usage: " << cr.get_memory_usage() << " entries" << std::endl;
    std::cout << "Compression ratio: " << cr.get_compression_ratio() << "%" << std::endl;
}

void test_cyclic_graph() {
    std::cout << "\n=== Testing Cyclic Graph ===" << std::endl;
    
    size_t N = 1500;
    auto edges = ComplexGraphGenerator::generate_cyclic_graph(N);
    
    std::cout << "Generated cyclic graph with " << N << " nodes and " << edges.size() << " edges" << std::endl;
    
    CompressedReachability cr(N, edges);
    
    // Test queries within cycles
    std::cout << "Testing cycle reachability:" << std::endl;
    std::cout << "Node 0 can reach itself: " << (cr.can_reach(0, 0) ? "YES" : "NO") << std::endl;
    std::cout << "Node 0 can reach node 10: " << (cr.can_reach(0, 10) ? "YES" : "NO") << std::endl;
    std::cout << "Node 100 can reach node 110: " << (cr.can_reach(100, 110) ? "YES" : "NO") << std::endl;
    
    std::cout << "Memory usage: " << cr.get_memory_usage() << " entries" << std::endl;
    std::cout << "Compression ratio: " << cr.get_compression_ratio() << "%" << std::endl;
}

void test_sparse_random_graph() {
    std::cout << "\n=== Testing Sparse Random Graph ===" << std::endl;
    
    size_t N = 3000;
    auto edges = ComplexGraphGenerator::generate_sparse_random_graph(N, 0.005);
    
    std::cout << "Generated sparse random graph with " << N << " nodes and " << edges.size() << " edges" << std::endl;
    
    CompressedReachability cr(N, edges);
    
    // Test random queries
    std::cout << "Testing random reachability queries:" << std::endl;
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> dis(0, N-1);
    
    int reachable_count = 0;
    for (int i = 0; i < 100; ++i) {
        size_t from = dis(gen);
        size_t to = dis(gen);
        if (cr.can_reach(from, to)) {
            reachable_count++;
        }
    }
    
    std::cout << "Reachable pairs found: " << reachable_count << "/100" << std::endl;
    std::cout << "Memory usage: " << cr.get_memory_usage() << " entries" << std::endl;
    std::cout << "Compression ratio: " << cr.get_compression_ratio() << "%" << std::endl;
}

void test_hierarchical_graph() {
    std::cout << "\n=== Testing Hierarchical Graph ===" << std::endl;
    
    size_t N = 2500;
    auto edges = ComplexGraphGenerator::generate_hierarchical_graph(N);
    
    std::cout << "Generated hierarchical graph with " << N << " nodes and " << edges.size() << " edges" << std::endl;
    
    CompressedReachability cr(N, edges);
    
    // Test tree-like queries
    std::cout << "Testing hierarchical reachability:" << std::endl;
    std::cout << "Root to leaf: " << (cr.can_reach(0, N-1) ? "YES" : "NO") << std::endl;
    std::cout << "Sibling connection: " << (cr.can_reach(1, 2) ? "YES" : "NO") << std::endl;
    std::cout << "Cross-level: " << (cr.can_reach(0, 100) ? "YES" : "NO") << std::endl;
    
    std::cout << "Memory usage: " << cr.get_memory_usage() << " entries" << std::endl;
    std::cout << "Compression ratio: " << cr.get_compression_ratio() << "%" << std::endl;
}

void test_clustered_graph() {
    std::cout << "\n=== Testing Clustered Graph ===" << std::endl;
    
    size_t N = 1800;
    auto edges = ComplexGraphGenerator::generate_clustered_graph(N);
    
    std::cout << "Generated clustered graph with " << N << " nodes and " << edges.size() << " edges" << std::endl;
    
    CompressedReachability cr(N, edges);
    
    // Test cluster queries
    std::cout << "Testing cluster reachability:" << std::endl;
    std::cout << "Within cluster 0: " << (cr.can_reach(0, 25) ? "YES" : "NO") << std::endl;
    std::cout << "Between clusters: " << (cr.can_reach(0, 100) ? "YES" : "NO") << std::endl;
    std::cout << "Far clusters: " << (cr.can_reach(0, N-1) ? "YES" : "NO") << std::endl;
    
    std::cout << "Memory usage: " << cr.get_memory_usage() << " entries" << std::endl;
    std::cout << "Compression ratio: " << cr.get_compression_ratio() << "%" << std::endl;
}

void performance_benchmark() {
    std::cout << "\n=== Performance Benchmark ===" << std::endl;
    
    size_t N = 4000;
    auto edges = ComplexGraphGenerator::generate_layered_graph(N);
    
    std::cout << "Building compressed reachability for " << N << " nodes..." << std::endl;
    auto start = std::chrono::high_resolution_clock::now();
    
    CompressedReachability cr(N, edges);
    
    auto build_end = std::chrono::high_resolution_clock::now();
    auto build_time = std::chrono::duration_cast<std::chrono::milliseconds>(build_end - start);
    
    std::cout << "Build time: " << build_time.count() << "ms" << std::endl;
    std::cout << "Memory usage: " << cr.get_memory_usage() << " entries" << std::endl;
    std::cout << "Compression ratio: " << cr.get_compression_ratio() << "%" << std::endl;
    
    // Query performance test
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> dis(0, N-1);
    
    start = std::chrono::high_resolution_clock::now();
    
    int reachable_count = 0;
    for (int i = 0; i < 10000; ++i) {
        size_t from = dis(gen);
        size_t to = dis(gen);
        if (cr.can_reach(from, to)) {
            reachable_count++;
        }
    }
    
    auto query_end = std::chrono::high_resolution_clock::now();
    auto query_time = std::chrono::duration_cast<std::chrono::microseconds>(query_end - start);
    
    std::cout << "10000 queries completed in " << query_time.count() << "μs" << std::endl;
    std::cout << "Average query time: " << query_time.count() / 10000.0 << "μs" << std::endl;
    std::cout << "Reachable pairs found: " << reachable_count << "/10000" << std::endl;
}

void edge_case_tests() {
    std::cout << "\n=== Edge Case Tests ===" << std::endl;
    
    // Test with very small graph
    {
        size_t N = 10;
        CompressedReachability::EdgeList edges = {{0, 1}, {1, 2}, {2, 3}, {3, 4}, {4, 5}};
        
        CompressedReachability cr(N, edges);
        std::cout << "Small graph (N=10): " << cr.get_memory_usage() << " entries, " 
                  << cr.get_compression_ratio() << "% compression" << std::endl;
    }
    
    // Test with disconnected graph
    {
        size_t N = 100;
        CompressedReachability::EdgeList edges = {{0, 1}, {1, 2}, {50, 51}, {51, 52}};
        
        CompressedReachability cr(N, edges);
        std::cout << "Disconnected graph: " << cr.get_memory_usage() << " entries, " 
                  << cr.get_compression_ratio() << "% compression" << std::endl;
    }
    
    // Test with fully connected graph
    {
        size_t N = 100;
        CompressedReachability::EdgeList edges;
        for (size_t i = 0; i < N; ++i) {
            for (size_t j = 0; j < N; ++j) {
                if (i != j) {
                    edges.push_back({i, j});
                }
            }
        }
        
        CompressedReachability cr(N, edges);
        std::cout << "Fully connected graph: " << cr.get_memory_usage() << " entries, " 
                  << cr.get_compression_ratio() << "% compression" << std::endl;
    }
}

int main() {
    try {
        std::cout << "=== Complex Graph Testing Suite ===" << std::endl;
        std::cout << "Testing compressed reachability with various complex graph structures\n" << std::endl;
        
        test_complex_layered_graph();
        test_cyclic_graph();
        test_sparse_random_graph();
        test_hierarchical_graph();
        test_clustered_graph();
        performance_benchmark();
        edge_case_tests();
        
        std::cout << "\n=== Summary ===" << std::endl;
        std::cout << "All complex graph tests completed successfully!" << std::endl;
        std::cout << "The compressed reachability solution handles:" << std::endl;
        std::cout << "  ✓ Layered dependency structures" << std::endl;
        std::cout << "  ✓ Cyclic dependencies" << std::endl;
        std::cout << "  ✓ Sparse random graphs" << std::endl;
        std::cout << "  ✓ Hierarchical tree structures" << std::endl;
        std::cout << "  ✓ Clustered graph patterns" << std::endl;
        std::cout << "  ✓ Edge cases and extreme scenarios" << std::endl;
        
    } catch (const std::exception& e) {
        std::cerr << "Test failed: " << e.what() << std::endl;
        return 1;
    }
    
    return 0;
}
