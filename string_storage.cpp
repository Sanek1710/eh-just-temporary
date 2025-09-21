#include <iostream>

#include "ankerl/unordered_dense.h"

// default ankerl segmenet size
static constexpr size_t MaxSegmentSizeBytes = 4096;

// structure that matches that size
// (just for the demo, can be n structures of size 4096 / n)
struct BigStruct {
  const char data[MaxSegmentSizeBytes];

  bool operator==(const BigStruct& other) const noexcept {
    return data == other.data;
  }
};

// hasher just to hash
struct BigStructHasher {
  using is_avalanching = void;

  [[nodiscard]] auto operator()(BigStruct const& f) const noexcept -> uint64_t {
    static_assert(std::has_unique_object_representations_v<BigStruct>);
    return ankerl::unordered_dense::detail::wyhash::hash(&f, sizeof(BigStruct));
  }
};

int main(int argc, char* argv[]) {
  BigStruct elem1{"Hello"};
  BigStruct elem2{"World"};
  ankerl::unordered_dense::segmented_set<BigStruct, BigStructHasher> set;

  // insert first element
  auto iter1 = set.insert(elem1);
  // address is some valid address
  std::cerr << (&*iter1.first) << " " << (iter1.first->data)
            << "\n";  // 0x7fffef3e7ee0 Hello
  // insert second element, requires m_blocks reallocation
  // therefore m_data stored in the iterator invalidates
  set.insert(elem2);
  // address is invalid
  std::cerr << (&*iter1.first) << " " << (iter1.first->data)
            << "\n";  // 0 or any junk really

  return 0;
}
