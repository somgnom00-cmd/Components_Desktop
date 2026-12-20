// Открытие файлов и замена старого файла полностью записанной копией.
#pragma once

#include <filesystem>
#include <fstream>

using namespace std;

// Блокировка действует до закрытия программы, в том числе во время входа.
class DirectoryLock {
    int fd;
public:
    explicit DirectoryLock(const filesystem::path& directory);
    ~DirectoryLock();
    DirectoryLock(const DirectoryLock&) = delete;
    DirectoryLock& operator=(const DirectoryLock&) = delete;
};

// Отличает отсутствие от ошибки доступа. Ссылки и специальные файлы не принимаются.
bool dataFileExists(const filesystem::path& path);

// Открывает path для бинарного чтения. При отказе сообщает причину через FileError.
ifstream openInput(const filesystem::path& path);

class TemporaryFile {
    filesystem::path target;
    filesystem::path temporary;
    bool committed = false;

public:
    fstream stream;

    // Создаёт временный файл рядом с path. Старый файл остаётся доступен для чтения.
    explicit TemporaryFile(const filesystem::path& path);
    // Удаляет незавершённую копию, в том числе при выходе по исключению.
    ~TemporaryFile();
    // Закрывает поток и заменяет целевой файл. При ошибке бросает FileError.
    void commit();
};
