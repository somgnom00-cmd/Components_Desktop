// Работа с путями и потоками Linux. Здесь не требуется знать формат записи.
#include "files.hpp"
#include "errors.hpp"
#include <cerrno>
#include <unistd.h>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>

using namespace std;
namespace fs = filesystem;

// Linux снимает flock при закрытии дескриптора, даже если процесс завершился аварийно.
DirectoryLock::DirectoryLock(const fs::path& directory) {
    fd = open(directory.c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    if (fd < 0) throw FileError("Не удалось открыть рабочий каталог.");
    struct stat info{};
    if (fstat(fd, &info) != 0 || info.st_uid != geteuid() || fchmod(fd, 0700) != 0) {
        close(fd);
        throw FileError("Не удалось ограничить доступ к каталогу данных.");
    }
    if (flock(fd, LOCK_EX | LOCK_NB) != 0) {
        const bool busy = errno == EWOULDBLOCK;
        close(fd);
        if (busy) throw FileError("Этот склад уже открыт. Перейдите в первое окно программы.");
        throw FileError("Не удалось заблокировать каталог данных.");
    }
}

DirectoryLock::~DirectoryLock() { close(fd); }

bool dataFileExists(const fs::path& path) {
    error_code error;
    auto state = fs::symlink_status(path, error);
    if (error == errc::no_such_file_or_directory) return false;
    if (error) throw FileError("Нет доступа к файлу: " + path.filename().string());
    if (!fs::is_regular_file(state))
        throw FileError("Ожидался обычный файл: " + path.filename().string());
    return true;
}

// Отличает отсутствующий файл от запрета доступа и возвращает открытый поток.
ifstream openInput(const fs::path& path) {
    if (!dataFileExists(path)) throw FileError("Файл отсутствует: " + path.filename().string());
    ifstream input(path, ios::binary);
    if (input) return input;
    const int error = errno;
    string name = path.filename().string();
    if (error == ENOENT) throw FileError("Файл отсутствует: " + name);
    if (error == EACCES || error == EPERM) throw FileError("Нет прав доступа: " + name);
    throw FileError("Не удалось открыть файл: " + name);
}

// mkstemp атомарно создаёт отдельный файл с правами владельца и подставляет уникальное имя.
TemporaryFile::TemporaryFile(const fs::path& path) : target(path) {
    string pattern = path.string() + ".XXXXXX";
    int fd = mkstemp(pattern.data());
    if (fd < 0) throw FileError("Не удалось создать временный файл для " + path.string());
    close(fd);  // Дальше данные читает и пишет обычный поток C++.
    temporary = pattern;
    stream.open(temporary, ios::binary | ios::in | ios::out);
    if (!stream) {
        error_code ignored;
        fs::remove(temporary, ignored);
        throw FileError("Не удалось открыть файл: " + temporary.filename().string());
    }
}

// Если запись или подтверждение сорвалось, убирает только временный файл.
TemporaryFile::~TemporaryFile() {
    if (!committed) {
        if (stream.is_open()) stream.close();
        error_code ignored;
        fs::remove(temporary, ignored);
    }
}

// Закрытие сбрасывает буфер потока. После успешного rename новое имя указывает на готовую копию.
void TemporaryFile::commit() {
    stream.close();
    if (!stream) throw FileError("Ошибка сохранения " + target.string());
    error_code error;
    fs::rename(temporary, target, error);
    if (error) throw FileError("Ошибка сохранения " + target.string());
    committed = true;
}
