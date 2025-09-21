#pragma once

#include <iostream>
#include <vector>

#include "sqlite3.hpp"

class DepDatabase : private Database {
 public:
  SqliteError open(std::filesystem::path path) {
    auto err = Database::open(path);
    if (err) return err;
    return execute(create_table_sql);
  }

  auto select_all_files() {
    std::vector<std::pair<int, std::string>> rows;
    select_all(select_files_sql, rows);
    std::vector<std::string> files;
    files.resize(rows.size());
    for (const auto& [id, name] : rows) {
      files[id] = name;
    }
    return files;
  }

  std::vector<std::pair<int, std::string>> select_all_deps() {
    std::vector<std::pair<int, std::string>> rows;
    select_all(select_deps_sql, rows);
    return rows;
  }

  void insert_files(std::vector<std::pair<size_t, std::string>> files) {
    execute("BEGIN TRANSACTION;");
    insert(insert_files_sql, files);
    execute("COMMIT");
  }
  void insert_deps(std::vector<std::pair<size_t, std::string>> deps) {
    execute("BEGIN TRANSACTION;");
    insert(insert_deps_sql, deps);
    execute("COMMIT");
  }

  const char *create_table_sql =
      "CREATE TABLE IF NOT EXISTS files (id INTEGER PRIMARY KEY, name TEXT);"
      "CREATE TABLE IF NOT EXISTS deps (file_id INTEGER, dep TEXT);";

  const char *insert_files_sql = "INSERT INTO files (id, name) VALUES (?, ?);";
  const char *insert_deps_sql =
      "INSERT INTO deps (file_id, dep) VALUES (?, ?);";

  const char *select_files_sql = "SELECT id, name FROM files;";
  const char *select_deps_sql = "SELECT file_id, dep FROM deps;";
};
