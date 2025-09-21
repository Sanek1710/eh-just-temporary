#pragma once

#include "ankerl/unordered_dense.h"

namespace dense {

namespace dense = ankerl::unordered_dense;

struct hash_string_view {
  using hasher = dense::hash<std::string_view>;

 public:
  constexpr hash_string_view() : h(0){};
  explicit hash_string_view(std::string_view s) : s(s), h(hasher{}(s)) {}

  constexpr bool operator==(std::string_view str) const noexcept {
    return str == s;
  }

  constexpr std::string_view value() const noexcept { return s; }
  constexpr size_t hash() const noexcept { return h; }

 private:
  size_t h;
  std::string_view s;
};

struct string_hash {
  using is_transparent = void;  // enable heterogeneous overloads
  using is_avalanching = void;  // mark class as high quality avalanching hash

  [[nodiscard]] auto operator()(std::string_view str) const noexcept
      -> uint64_t {
    return dense::hash<std::string_view>{}(str);
  }
  auto operator()(hash_string_view str) const noexcept -> uint64_t {
    return str.hash();
  }
};

template <typename Value>
using string_map = dense::map<std::string, Value, string_hash, std::equal_to<>>;
using string_set = dense::set<std::string, string_hash, std::equal_to<>>;

template <typename Value>
using string_view_map = dense::map<std::string_view, Value, string_hash, std::equal_to<>>;
using string_view_set = dense::set<std::string_view, string_hash, std::equal_to<>>;

template <typename Value>
using seg_string_map =
    dense::segmented_map<std::string, Value, string_hash, std::equal_to<>>;
using seg_string_set =
    dense::segmented_set<std::string, string_hash, std::equal_to<>>;

}  // namespace dense
