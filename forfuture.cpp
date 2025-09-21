class Condition {};

template <typename T>
class Column {
 public:
  bool operator>(const T &val);
  bool operator<(const T &val);
  bool operator==(const T &val);
  bool operator!=(const T &val);
  bool between(const T &l, const T &r);

  bool operator>(const Column &other);
  bool operator<(const Column &other);
  bool operator==(const Column &other);
  bool operator!=(const Column &other);
};

class Table {
 public:
  static Column<int> id;
};

class Database {};

class StatementBuilder {
 public:
  template <typename Condition>
  StatementBuilder &where(Condition &&) {
    return *this;
  }
  template <typename Table, typename Condition>
  StatementBuilder &join(Condition &&) {
    return *this;
  }
};

template <typename Table, typename... Args>
StatementBuilder select(Args &&...args);

int main() {
  select<Table>(Table::id)
      .join<Table>(Table::id == Table::id)
      .where(Table::id > 1);
}