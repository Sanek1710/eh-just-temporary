#pragma once

#include <sqlite3.h>

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

class SqliteError {
 public:
  SqliteError() : rc(SQLITE_OK) {}
  SqliteError(int rc) : rc(rc) {}
  operator bool() const { return rc != SQLITE_OK; }

  bool operator==(SqliteError other) const { return rc == other.rc; }
  bool operator!=(SqliteError other) const { return !(*this == other); }

 private:
  int rc;
};

class Statement {
 public:
  template <typename... Args>
  SqliteError bind(const Args &...args) {
    if constexpr (sizeof...(args) > 0) return bind<0>(args...);
  }
  template <typename... Args>
  void columns(Args &...args) {
    if constexpr (sizeof...(args) > 0) column<0>(args...);
  }
  SqliteError step() { return sqlite3_step(stmt); };
  SqliteError finalise() { return sqlite3_finalize(stmt); };
  SqliteError reset() { return sqlite3_reset(stmt); }
  ~Statement() {}

 private:
  Statement(sqlite3 *db, sqlite3_stmt *stmt) : db(db), stmt(stmt) {}
  Statement(sqlite3 *db, SqliteError err) : db(db), err(err) {}
  sqlite3 *db = nullptr;
  sqlite3_stmt *stmt = nullptr;
  SqliteError err = SQLITE_OK;
  friend class Database;

  template <int N, typename Arg, typename... Args>
  SqliteError bind(const Arg &arg, const Args &...args) {
    if (auto err = bind_value(N + 1, arg)) return err;
    if constexpr (sizeof...(args) > 0) return bind<N + 1>(args...);
    return {};
  }

  SqliteError bind_value(int i, uint64_t number) {
    return sqlite3_bind_int64(stmt, i, number);
  }
  SqliteError bind_value(int i, int number) {
    return sqlite3_bind_int(stmt, i, number);
  }
  SqliteError bind_value(int i, const std::string &text) {
    return sqlite3_bind_text(stmt, i, text.data(), text.size(),
                             SQLITE_TRANSIENT);
  }

  template <int N, typename Arg, typename... Args>
  void column(Arg &arg, Args &...args) {
    column_value(N, arg);
    if constexpr (sizeof...(args) > 0) column<N + 1>(args...);
  }

  void column_value(int i, uint64_t &number) {
    number = sqlite3_column_int64(stmt, i);
  }
  void column_value(int i, int &number) {
    number = sqlite3_column_int(stmt, i);
  }
  void column_value(int i, std::string &text) {
    text = reinterpret_cast<const char *>(sqlite3_column_text(stmt, i));
  }
};

template <typename T>
SqliteError to_row(Statement &stmt, const T &t);
template <typename T>
SqliteError from_row(Statement &stmt, const T &t);

template <typename K, typename V>
SqliteError to_row(Statement &stmt, const std::pair<K, V> &pair) {
  return stmt.bind(pair.first, pair.second);
}
template <typename K, typename V>
void from_row(Statement &stmt, std::pair<K, V> &pair) {
  stmt.columns(pair.first, pair.second);
}

class Database {
 public:
  Database() {}
  ~Database() {
    if (db) sqlite3_close(db);
  }
  SqliteError open(std::filesystem::path path) {
    return sqlite3_open(path.c_str(), &db);
  }

  SqliteError execute(const char *create_table_sql) {
    return sqlite3_exec(db, create_table_sql, 0, 0, 0);
  }

  std::string get_error() { return sqlite3_errmsg(db); }

  template <typename T>
  SqliteError insert(const char *sql, const std::vector<T> &values) {
    auto stmt = prepare(sql);
    for (const auto v : values) {
      to_row(stmt, v);
      auto rc = stmt.step();
      stmt.reset();
      if (rc != SqliteError{SQLITE_DONE}) break;
    }
    return stmt.finalise();
  }

  template <typename T>
  SqliteError select_all(const char *sql, std::vector<T> &results) {
    results.clear();
    auto stmt = prepare(sql);
    auto err = stmt.step();
    for (; err == SqliteError{SQLITE_ROW}; err = stmt.step()) {
      from_row(stmt, results.emplace_back());
    }
    if (err != SqliteError{SQLITE_DONE}) return err;
    return stmt.finalise();
  }

 private:
  sqlite3 *db = nullptr;

  Statement prepare(const char *sql) {
    sqlite3_stmt *stmt;
    SqliteError rc = sqlite3_prepare_v2(db, sql, -1, &stmt, 0);
    if (rc) return Statement{db, rc};
    return Statement{db, stmt};
  }
};
