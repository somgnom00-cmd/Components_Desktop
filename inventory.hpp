#pragma once

#include "storage.hpp"
#include <optional>
#include <set>
#include <vector>

using namespace std;

enum class SortField { Number, Quantity, Price };
struct Summary {
    int64_t total = 0;
    size_t deficit = 0;
    size_t positions = 0;
    int64_t units = 0;
};

class NewBase {
    RecordWriter writer;
    set<string> keys;
public:
    explicit NewBase(const Storage& files);
    void add(const Component& item);
    void finish();
};

class Inventory {
    Storage files;
    void rewrite(const string& number, const Component* replacement);
public:
    Inventory(const filesystem::path& directory, const Key& key);
    NewBase create();
    bool exists(FileKind kind) const;
    ifstream open(FileKind kind) const;
    static bool nextMatch(istream& in, const string& number, Component& item);
    optional<Component> find(const string& number) const;
    void add(const Component& item);
    void edit(const string& number, const Component& item);
    void moveStock(const string& number, int change);
    void remove(const string& number);
    void selectLow() const;
    Summary summary() const;
    vector<Component> view(SortField field, bool ascending, const string& category,
                           optional<int> status, FileKind kind = FileKind::Main) const;
};
