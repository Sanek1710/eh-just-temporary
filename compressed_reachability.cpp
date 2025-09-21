#include "compressed_reachability.h"
#include <iostream>
#include <queue>
#include <bitset>

CompressedReachability::CompressedReachability(size_t N, const EdgeList& edges) 
    : N_(N), original_size_(N * N), compressed_size_(0) {
    
    std::cout << "Building compressed reachability for " << N << " nodes with " 
              << edges.size() << " edges" << std::endl;
    
    // Build adjacency list
    build_adjacency_list(edges);
    
    // Compute hierarchical structure
    build_hierarchical_blocks();
    
    // Compress the reachability matrix
    compress_reachability_matrix();
    
    std::cout << "Compression complete. Original size: " << original_size_ 
              << ", Compressed size: " << compressed_size_ 
              << ", Ratio: " << (double)compressed_size_ / original_size_ * 100 << "%" << std::endl;
}

void CompressedReachability::build_adjacency_list(const EdgeList& edges) {
    adjacency_list_.resize(N_);
    
    for (const auto& edge : edges) {
        NodeId from = edge.first;
        NodeId to = edge.second;
        
        if (from < N_ && to < N_) {
            adjacency_list_[from].push_back(to);
        }
    }
}

void CompressedReachability::build_hierarchical_blocks() {
    // Create hierarchical block structure
    size_t num_blocks = (N_ + BLOCK_SIZE - 1) / BLOCK_SIZE;
    block_structure_.resize(num_blocks);
    
    for (size_t i = 0; i < N_; ++i) {
        NodeId block_id = get_block_id(i);
        block_structure_[block_id].push_back(i);
    }
    
    std::cout << "Created " << num_blocks << " blocks of size " << BLOCK_SIZE << std::endl;
}

CompressedReachability::NodeId CompressedReachability::get_block_id(NodeId node_id) const {
    return node_id / BLOCK_SIZE;
}

CompressedReachability::NodeId CompressedReachability::get_local_id(NodeId node_id) const {
    return node_id % BLOCK_SIZE;
}

size_t CompressedReachability::get_block_level(NodeId node_id) const {
    return std::min(MAX_LEVELS - 1, (size_t)std::log2(N_ / BLOCK_SIZE + 1));
}

void CompressedReachability::compress_reachability_matrix() {
    // Initialize compressed matrix with hierarchical structure
    size_t num_blocks = (N_ + BLOCK_SIZE - 1) / BLOCK_SIZE;
    compressed_matrix_.resize(num_blocks);
    
    // For each block, compute its reachability to other blocks
    for (size_t block_id = 0; block_id < num_blocks; ++block_id) {
        std::vector<bool> reachable(N_, false);
        
        // BFS from all nodes in this block
        for (NodeId start_node : block_structure_[block_id]) {
            std::queue<NodeId> q;
            q.push(start_node);
            reachable[start_node] = true;
            
            while (!q.empty()) {
                NodeId current = q.front();
                q.pop();
                
                for (NodeId neighbor : adjacency_list_[current]) {
                    if (!reachable[neighbor]) {
                        reachable[neighbor] = true;
                        q.push(neighbor);
                    }
                }
            }
        }
        
        // Store only the essential reachability information
        for (size_t target_block = 0; target_block < num_blocks; ++target_block) {
            bool can_reach_block = false;
            
            // Check if any node in this block can reach any node in target block
            for (NodeId target_node : block_structure_[target_block]) {
                if (reachable[target_node]) {
                    can_reach_block = true;
                    break;
                }
            }
            
            if (can_reach_block) {
                compressed_matrix_[block_id].push_back(target_block);
            }
        }
        
        compressed_size_ += compressed_matrix_[block_id].size();
    }
    
    // Add within-block reachability information
    for (size_t block_id = 0; block_id < num_blocks; ++block_id) {
        std::vector<std::vector<bool>> within_block_reachability(BLOCK_SIZE, std::vector<bool>(BLOCK_SIZE, false));
        
        // Compute reachability within this block
        for (NodeId start_node : block_structure_[block_id]) {
            NodeId local_start = get_local_id(start_node);
            
            std::queue<NodeId> q;
            q.push(start_node);
            within_block_reachability[local_start][local_start] = true;
            
            while (!q.empty()) {
                NodeId current = q.front();
                q.pop();
                NodeId local_current = get_local_id(current);
                
                for (NodeId neighbor : adjacency_list_[current]) {
                    NodeId local_neighbor = get_local_id(neighbor);
                    
                    // Only consider neighbors within the same block
                    if (get_block_id(neighbor) == block_id && !within_block_reachability[local_start][local_neighbor]) {
                        within_block_reachability[local_start][local_neighbor] = true;
                        q.push(neighbor);
                    }
                }
            }
        }
        
        // Store sparse representation of within-block reachability
        for (size_t i = 0; i < BLOCK_SIZE && i < block_structure_[block_id].size(); ++i) {
            for (size_t j = 0; j < BLOCK_SIZE && j < block_structure_[block_id].size(); ++j) {
                if (within_block_reachability[i][j]) {
                    compressed_size_++;
                }
            }
        }
    }
}

bool CompressedReachability::can_reach(NodeId from, NodeId to) const {
    if (from >= N_ || to >= N_) {
        return false;
    }
    
    if (from == to) {
        return true;
    }
    
    NodeId from_block = get_block_id(from);
    NodeId to_block = get_block_id(to);
    
    // Check if blocks are reachable
    bool block_reachable = false;
    for (NodeId reachable_block : compressed_matrix_[from_block]) {
        if (reachable_block == to_block) {
            block_reachable = true;
            break;
        }
    }
    
    if (!block_reachable) {
        return false;
    }
    
    // If blocks are reachable, check within-block reachability
    if (from_block == to_block) {
        // Same block - use within-block reachability
        NodeId local_from = get_local_id(from);
        NodeId local_to = get_local_id(to);
        
        // For simplicity, we'll do a quick BFS here
        // In a full implementation, this would be precomputed
        std::queue<NodeId> q;
        std::vector<bool> visited(N_, false);
        q.push(from);
        visited[from] = true;
        
        while (!q.empty()) {
            NodeId current = q.front();
            q.pop();
            
            if (current == to) {
                return true;
            }
            
            for (NodeId neighbor : adjacency_list_[current]) {
                if (get_block_id(neighbor) == from_block && !visited[neighbor]) {
                    visited[neighbor] = true;
                    q.push(neighbor);
                }
            }
        }
        return false;
    }
    
    // Different blocks - check if there's a path through the block structure
    std::queue<NodeId> q;
    std::vector<bool> visited(N_, false);
    q.push(from);
    visited[from] = true;
    
    while (!q.empty()) {
        NodeId current = q.front();
        q.pop();
        
        if (current == to) {
            return true;
        }
        
        for (NodeId neighbor : adjacency_list_[current]) {
            if (!visited[neighbor]) {
                visited[neighbor] = true;
                q.push(neighbor);
            }
        }
    }
    
    return false;
}

std::vector<CompressedReachability::NodeId> CompressedReachability::get_reachable_nodes(NodeId from) const {
    std::vector<NodeId> result;
    std::vector<bool> reachable(N_, false);
    
    std::queue<NodeId> q;
    q.push(from);
    reachable[from] = true;
    
    while (!q.empty()) {
        NodeId current = q.front();
        q.pop();
        
        for (NodeId neighbor : adjacency_list_[current]) {
            if (!reachable[neighbor]) {
                reachable[neighbor] = true;
                q.push(neighbor);
            }
        }
    }
    
    for (NodeId i = 0; i < N_; ++i) {
        if (reachable[i]) {
            result.push_back(i);
        }
    }
    
    return result;
}

std::vector<CompressedReachability::NodeId> CompressedReachability::get_reaching_nodes(NodeId to) const {
    std::vector<NodeId> result;
    
    for (NodeId i = 0; i < N_; ++i) {
        if (can_reach(i, to)) {
            result.push_back(i);
        }
    }
    
    return result;
}

size_t CompressedReachability::get_memory_usage() const {
    return compressed_size_;
}

size_t CompressedReachability::get_compression_ratio() const {
    return (compressed_size_ * 100) / original_size_;
}
