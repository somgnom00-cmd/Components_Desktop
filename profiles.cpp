#include "profiles.hpp"
#include "component.hpp"
#include "errors.hpp"
#include "files.hpp"
#include <openssl/sha.h>
#include <sys/stat.h>

namespace fs = filesystem;

static string firstLogin(const fs::path& root) {
    auto in = openInput(root / "account.bin");
    char magic[4];
    in.read(magic, 4);
    int length = in.get();
    if (!in || string(magic, 4) != "CWA1" || length < 1 || length > 128)
        throw FileError("Повреждён файл первой учётной записи.");
    string name(length, '\0');
    if (!in.read(name.data(), length)) throw FileError("Не удалось прочитать логин.");
    return name;
}

static fs::path folder(const fs::path& root, const string& login) {
    if (login.empty() || (accountExists(root) && firstLogin(root) == login)) return root;
    unsigned char hash[SHA256_DIGEST_LENGTH];
    if (!SHA256(reinterpret_cast<const unsigned char*>(login.data()), login.size(), hash))
        throw FileError("Не удалось определить каталог пользователя.");
    string id = "user-";
    for (auto byte : hash) {
        const char* hex = "0123456789abcdef";
        id += hex[byte >> 4];
        id += hex[byte & 15];
    }
    auto path = root / id;
    auto state = fs::symlink_status(path);
    if (fs::exists(state) && !fs::is_directory(state))
        throw FileError("Недопустимый каталог пользователя.");
    return path;
}

Profile createProfile(const fs::path& root, const string& name,
                      const string& password, const string& repeat) {
    char value[129]{};
    setText(value, sizeof(value), name, "Логин");
    string login = value;
    auto path = folder(root, login);
    if (path == root || fs::exists(path))
        throw InputError("Этот логин занят. Выберите другой.");
    if (!accountExists(root))
        return {root, registerUser(root, login, password, repeat), login};
    if (mkdir(path.c_str(), 0700) != 0)
        throw FileError("Не удалось создать каталог пользователя.");
    try {
        return {path, registerUser(path, login, password, repeat), login};
    } catch (...) {
        error_code ignored;
        fs::remove(path, ignored);
        throw;
    }
}

Profile openProfile(const fs::path& root, const string& name, const string& password) {
    string login = trim(name);
    auto path = folder(root, login);
    if (!accountExists(path)) throw InputError("Неверный логин или пароль.");
    return {path, signIn(path, login, password), login};
}

int profileWait(const fs::path& root, const string& name) {
    return loginWait(folder(root, trim(name)));
}
