#pragma once

#include "component.hpp"
#include "integrity.hpp"
#include "files.hpp"

using namespace std;

constexpr size_t maxRecords = 100000;

enum class FileKind { Main, Selection };

bool readNext(istream& input, Component& item);

class RecordWriter {
    TemporaryFile file;
    Key key;
    string purpose;
    size_t count = 0;
public:
    RecordWriter(const filesystem::path& path, const Key& key);
    void append(const Component& item);
    void finish();
};

class Storage {
    filesystem::path directory;
    Key key;
public:
    Storage(const filesystem::path& directory, const Key& key);
    filesystem::path path(FileKind kind) const;
    ifstream open(FileKind kind) const;
    RecordWriter writer(FileKind kind) const;
};
