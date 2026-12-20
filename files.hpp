#pragma once

#include <filesystem>
#include <fstream>

using namespace std;

class DirectoryLock {
    int fd;
public:
    explicit DirectoryLock(const filesystem::path& directory);
    ~DirectoryLock();
    DirectoryLock(const DirectoryLock&) = delete;
    DirectoryLock& operator=(const DirectoryLock&) = delete;
};

bool dataFileExists(const filesystem::path& path);

ifstream openInput(const filesystem::path& path);

class TemporaryFile {
    filesystem::path target;
    filesystem::path temporary;
    bool committed = false;

public:
    fstream stream;

    explicit TemporaryFile(const filesystem::path& path);
    ~TemporaryFile();
    void commit();
};
