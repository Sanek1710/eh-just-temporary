#pragma once

#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <algorithm>
#include <cmath>

class CompressedReachability {
public:
    using NodeId = size_t;
    using Edge = std::pair<NodeId, NodeId>;
    using EdgeList = std::vector<Edge>;
    
    // Constructor takes number of nodes and list of edges
    CompressedReachability(size_t N, const EdgeList& edges);
    
    // Query if node 'from' can reach node 'to'
    bool can_reach(NodeId from, NodeId to) const;
    
    // Get all nodes reachable from 'from'
    std::vector<NodeId> get_reachable_nodes(NodeId from) const;
    
    // Get all nodes that can reach 'to'
    std::vector<NodeId> get_reaching_nodes(NodeId to) const;
    
    // Get memory usage statistics
    size_t get_memory_usage() const;
    size_t get_compression_ratio() const;
    
private:
    size_t N_;
    size_t original_size_;
    size_t compressed_size_;
    
    // Core data structures for compressed representation
    std::vector<std::vector<NodeId>> adjacency_list_;  // Original graph
    std::vector<std::vector<NodeId>> compressed_matrix_; // Compressed reachability
    std::vector<std::vector<NodeId>> block_structure_;  // Hierarchical blocks
    
    // Compression parameters
    static constexpr size_t BLOCK_SIZE = 64;  // Size of each block
    static constexpr size_t MAX_LEVELS = 10;  // Maximum hierarchy levels
    
    // Helper methods
    void build_adjacency_list(const EdgeList& edges);
    void compute_transitive_closure();
    void compress_reachability_matrix();
    void build_hierarchical_blocks();
    std::vector<NodeId> get_block_reachability(NodeId block_id, size_t level) const;
    NodeId get_block_id(NodeId node_id) const;
    NodeId get_local_id(NodeId node_id) const;
    size_t get_block_level(NodeId node_id) const;
};
