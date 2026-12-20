// Чтение учётных данных и вывод ключа для открываемой базы.
#include "account.hpp"
#include "component.hpp"
#include "files.hpp"
#include "errors.hpp"
#include <algorithm>
#include <ctime>
#include <openssl/crypto.h>

using namespace std;
namespace fs = filesystem;

// Проверяет в указанном каталоге наличие файла учётной записи.
bool accountExists(const fs::path& directory) { return dataFileExists(directory / "account.bin"); }

// Читает ровно size байт в переданную область памяти. Короткое чтение означает повреждение формата.
static void readBytes(istream& in, void* bytes, size_t size) {
    if (!in.read(static_cast<char*>(bytes), size)) throw FileError("Неверный формат account.bin.");
}

// Создаёт account.bin из логина и подтверждённого пароля. Возвращает ключ файлов или сообщает об ошибке.
Key registerUser(const fs::path& directory, const string& name,
                 const string& password, const string& repeat) {
    if (accountExists(directory)) throw InputError("Учётная запись уже существует.");
    // Новая соль дала бы другой ключ. Существующим файлам нужна прежняя учётная запись.
    if (dataFileExists(directory / "components.bin") || dataFileExists(directory / "low_stock.bin"))
        throw FileError("Для существующей базы восстановите account.bin из резервной копии.");
    char username[129]{};
    setText(username, sizeof(username), name, "Логин");
    if (password != repeat) throw InputError("Пароли не совпадают.");
    // В UTF-8 начальный байт символа отличается от байтов продолжения.
    if (count_if(password.begin(), password.end(), [](unsigned char c) { return (c & 0xc0) != 0x80; }) < 8)
        throw InputError("Пароль должен содержать не менее 8 символов.");
    string login = username;
    Salt salt = randomSalt();
    Key root = passwordKey(password, salt);
    // Первое значение сохраняется в account.bin. Второе остаётся в памяти для работы с базой.
    Key verifier = deriveKey(root, "account:" + login);
    Key dataKey = deriveKey(root, "components:data:v1");
    OPENSSL_cleanse(root.data(), root.size());
    TemporaryFile account(directory / "account.bin");
    auto& out = account.stream;
    // Заголовок определяет версию формата. Длина логина помещается в один байт.
    out.write("CWA1", 4).put(static_cast<char>(login.size()));
    out.write(login.data(), login.size());
    out.write(reinterpret_cast<const char*>(salt.data()), salt.size());
    out.write(reinterpret_cast<const char*>(verifier.data()), verifier.size());
    account.commit();
    return dataKey;
}

// Счётчик хранится отдельно, чтобы закрытие окна не сбрасывало паузу.
constexpr int attemptLimit = 5;
constexpr int pauseSeconds = 30;

static int failedAttempts(const fs::path& directory, time_t& last) {
    auto path = directory / "attempts.txt";
    if (!dataFileExists(path)) return 0;
    auto input = openInput(path);
    int count = 0;
    if (!(input >> count >> last) || count < 0 || count > attemptLimit || last < 0)
        throw FileError("Повреждён счётчик попыток входа.");
    return count;
}

int loginWait(const fs::path& directory) {
    time_t last = 0;
    if (failedAttempts(directory, last) < attemptLimit) return 0;
    const auto now = time(nullptr);
    if (last > now || now - last >= pauseSeconds) return 0;
    return pauseSeconds - static_cast<int>(now - last);
}

// Читает параметры из account.bin, проверяет логин и пароль и возвращает ключ файлов при совпадении.
Key signIn(const fs::path& directory, const string& name, const string& password) {
    if (loginWait(directory) > 0) throw InputError("Слишком много попыток. Подождите.");
    auto in = openInput(directory / "account.bin");
    char magic[4];
    readBytes(in, magic, 4);
    int length = in.get();
    if (string(magic, 4) != "CWA1" || length < 1 || length > 128)
        throw FileError("Неверный формат account.bin.");
    string login(length, '\0');
    Salt salt{};
    Key stored{};
    readBytes(in, login.data(), login.size());
    readBytes(in, salt.data(), salt.size());
    readBytes(in, stored.data(), stored.size());
    // После проверочного значения дополнительных полей в этом формате нет.
    if (in.peek() != EOF || in.bad()) throw FileError("Неверный формат account.bin.");
    string entered = trim(name);
    Key root = passwordKey(password, salt);
    Key actual = deriveKey(root, "account:" + entered);
    Key dataKey = deriveKey(root, "components:data:v1");
    OPENSSL_cleanse(root.data(), root.size());
    // Одинаковый ответ при ошибке логина и пароля не подсказывает, какое поле введено неверно.
    auto path = directory / "attempts.txt";
    if (!sameKey(actual, stored) || login != entered) {
        time_t last = 0;
        int count = failedAttempts(directory, last);
        if (count == attemptLimit) count = 0;  // Предыдущая пауза уже закончилась.
        TemporaryFile counter(path);
        counter.stream << count + 1 << ' ' << time(nullptr) << '\n';
        counter.commit();
        throw InputError("Неверный логин или пароль.");
    }
    error_code error;
    fs::remove(path, error);
    if (error) throw FileError("Не удалось сбросить счётчик попыток входа.");
    return dataKey;
}
