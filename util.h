#pragma once

#include <deque>
#include <iostream>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

template <typename Callback>
inline auto split(std::string_view str, char delim, Callback callback) {
  auto pos = str.find(delim);
  while (pos != std::string_view::npos) {
    callback(str.substr(0, pos));
    str.remove_prefix(pos + 1);
    pos = str.find(delim);
  }
  callback(str);
}

inline std::vector<std::string_view> split(std::string_view str,
                                           std::string_view delim) {
  std::vector<std::string_view> res;
  auto pos = str.find(delim);
  while (pos != std::string_view::npos) {
    res.push_back(str.substr(0, pos));
    str.remove_prefix(pos + delim.size());
    pos = str.find(delim);
  }
  res.push_back(str);
  return res;
}

inline std::vector<std::string_view> split(std::string_view str, char delim) {
  std::vector<std::string_view> res;
  auto pos = str.find(delim);
  while (pos != std::string_view::npos) {
    res.push_back(str.substr(0, pos));
    str.remove_prefix(pos + 1);
    pos = str.find(delim);
  }
  res.push_back(str);
  return res;
}

inline std::vector<std::string_view> rsplit(std::string_view str,
                                            std::string_view delim) {
  std::vector<std::string_view> res;
  auto pos = str.rfind(delim);
  while (pos != std::string_view::npos) {
    res.push_back(str.substr(pos + 1));
    str.remove_suffix(str.size() - pos);
    pos = str.rfind(delim);
  }
  res.push_back(str);
  return res;
}

template <typename T1, typename T2>
std::ostream& operator<<(std::ostream& os, const std::pair<T1, T2>& p) {
  return os << "(" << p.first << ", " << p.second << ")";
}

template <typename V>
std::ostream& operator<<(std::ostream& os, const std::vector<V>& vec) {
  bool first = true;
  os << "[ ";
  for (auto v : vec) os << (first ? "" : ", ") << v, first = false;
  return os << " ]";
}
template <typename K, typename V>
std::ostream& operator<<(std::ostream& os,
                         const std::unordered_map<K, V>& map) {
  bool first = true;
  os << "{";
  for (const auto& [k, v] : map)
    os << (first ? "" : ",") << "\n  " << k << ": " << v, first = false;
  return os << "\n}\n";
}
template <typename V>
std::ostream& operator<<(std::ostream& os, const std::unordered_set<V>& set) {
  bool first = true;
  os << "{";
  for (const auto& v : set)
    os << (first ? "" : ",") << "\n  " << v, first = false;
  return os << "\n}\n";
}

struct MemSize {
  constexpr MemSize(size_t size) : size(size) {}
  size_t size;
};
inline std::ostream& operator<<(std::ostream& os, const MemSize& mem) {
  if (mem.size > (1ULL << 30))
    return os << (mem.size >> 30) << "."
              << ((100 * ((mem.size >> 20) % (1 << 10)) / (1 << 10))) << "Gb";
  if (mem.size > (1ULL << 20))
    return os << (mem.size >> 20) << "."
              << ((100 * ((mem.size >> 10) % (1 << 10)) / (1 << 10))) << "Mb";
  if (mem.size > (1ULL << 10))
    return os << (mem.size >> 10) << "."
              << ((100 * ((mem.size >> 0) % (1 << 10)) / (1 << 10))) << "Kb";
  return os << (mem.size >> 0) << "b";
}

template <typename T>
constexpr std::enable_if_t<std::is_integral_v<T>, MemSize> memory(T) {
  return sizeof(T);
}
template <typename T>
constexpr std::enable_if_t<std::is_pointer_v<T>, MemSize> memory(T) {
  return sizeof(T);
}
inline MemSize memory(const std::string_view&) {
  return sizeof(std::string_view);
}
inline MemSize memory(const std::string& str) {
  const static size_t sso_length = std::string{}.capacity();
  size_t total = sizeof(std::string);
  if (str.size() > sso_length) total += str.size();
  return total;
}
template <typename V>
MemSize memory(const std::vector<V>& vec) {
  size_t total = sizeof(vec) + vec.capacity() * sizeof(V);
  for (const auto& v : vec) total += memory(v).size - sizeof(v);
  return total;
}
template <typename V>
MemSize memory(const std::deque<V>& vec) {
  size_t total = sizeof(vec);
  for (const auto& v : vec) total += memory(v).size - sizeof(v);
  return total;
}

template <typename K, typename V>
MemSize memory(const std::unordered_map<K, V>& map) {
  size_t total = sizeof(map) + map.load_factor() * map.bucket_count() *
                                   sizeof(std::pair<const K, V>);
  for (const auto& [k, v] : map)
    total += memory(k).size + memory(v).size - sizeof(std::pair<const K, V>);
  return total;
}
template <typename V>
MemSize memory(const std::unordered_set<V>& map) {
  size_t total =
      sizeof(map) + map.load_factor() * map.bucket_count() * sizeof(V);
  for (const auto& v : map) total += memory(v).size - sizeof(V);
  return total;
}

inline void rinsert(std::string& str, std::string_view other) {
  str.append(other.rbegin(), other.rend());
}

inline std::string rev(std::string_view other) {
  std::string str;
  str.append(other.rbegin(), other.rend());
  return str;
}
