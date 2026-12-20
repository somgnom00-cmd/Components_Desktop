// Бинарный формат базы и отбора. Читатель и писатель работают с одной записью за раз.
#pragma once

#include "component.hpp"
#include "integrity.hpp"
#include "files.hpp"

using namespace std;

// Один и тот же предел для чтения, добавления и создания новой базы.
constexpr size_t maxRecords = 100000;

enum class FileKind { Main, Selection };

// Читает одну запись в item. Возвращает false при штатном конце файла.
bool readNext(istream& input, Component& item);

class RecordWriter {
    TemporaryFile file;
    Key key;
    string purpose;
    size_t count = 0;
public:
    // Открывает временный файл и резервирует место под HMAC.
    RecordWriter(const filesystem::path& path, const Key& key);
    // Проверяет поля item и записывает ровно 248 байт.
    void append(const Component& item);
    // Сохраняет HMAC и передаёт готовый файл на замену. При ошибке бросает FileError.
    void finish();
};

class Storage {
    filesystem::path directory;
    Key key;
public:
    // Запоминает каталог базы и ключ, полученный после входа.
    Storage(const filesystem::path& directory, const Key& key);
    // Возвращает фиксированный путь к основному файлу или отбору.
    filesystem::path path(FileKind kind) const;
    // Проверяет заголовок, HMAC и длину файла. Возвращает поток на первой записи.
    ifstream open(FileKind kind) const;
    // Проверяет существующий файл перед заменой и создаёт писатель.
    RecordWriter writer(FileKind kind) const;
};
