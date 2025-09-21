#pragma once

#include <iostream>
#include <iterator>

template <typename Iterator>
class tqdm_iterator {
  inline static const std::string_view loader_base =
      "================================                                ";
  inline static const size_t loader_size = 32;

 public:
  // Required typedefs for iterator traits
  using iterator_category = std::forward_iterator_tag;
  using value_type = typename std::iterator_traits<Iterator>::value_type;
  using difference_type =
      typename std::iterator_traits<Iterator>::difference_type;
  using pointer = typename std::iterator_traits<Iterator>::pointer;
  using reference = typename std::iterator_traits<Iterator>::reference;

  tqdm_iterator(Iterator iter, size_t idx)
      : iter(iter), idx(idx), size(idx ? idx : 1) {}
  tqdm_iterator(Iterator iter, size_t idx, size_t size)
      : iter(iter), idx(idx), size(size ? size : 1) {}

  // Fixed comparison operators - should compare with tqdm_iterator, not
  // Iterator
  bool operator==(const tqdm_iterator& other) const {
    return iter == other.iter;
  }
  bool operator!=(const tqdm_iterator& other) const {
    return iter != other.iter;
  }

  tqdm_iterator& operator++() {
    int percentage = 100 * idx / size;
    ++idx;
    ++iter;
    if (last_percentage != percentage) {
      last_percentage = percentage;
      std::cerr << "[" << get_loader(percentage) << "] " << percentage << "%"
                << "\r";
    }
    return *this;
  }
  tqdm_iterator operator++(int) { return tqdm_iterator{iter++}; }

  // Return proper reference type
  reference operator*() const { return *iter; }
  pointer operator->() const { return &(*iter); }

 private:
  static std::string_view get_loader(size_t percentage) {
    return loader_base.substr(loader_size - loader_size * percentage / 100,
                              loader_size);
  }

  Iterator iter;
  size_t idx;
  const size_t size;
  size_t last_percentage = 0;
};

template <typename Range>
class tqdm {
 public:
  using base_iter = typename Range::const_iterator;
  using iterator = tqdm_iterator<base_iter>;

  tqdm(const Range& range) : range(range) {}

  // Return the correct iterator type
  iterator begin() const { return iterator{range.begin(), 0, range.size()}; }
  iterator end() const { return iterator{range.end(), range.size()}; }

 private:
  const Range& range;
};

// Helper function for easier usage
template <typename Range>
auto make_tqdm(const Range& range) {
  return tqdm<Range>{range};
}