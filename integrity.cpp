// Получение ключей и вычисление HMAC. Криптографические алгоритмы выполняет OpenSSL.
#include "integrity.hpp"
#include "errors.hpp"
#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/hmac.h>
#include <openssl/rand.h>
#include <openssl/core_names.h>
#include <openssl/params.h>
#include <limits>

using namespace std;

// Возвращает 16 случайных байт соли. Ошибка генератора прерывает создание учётной записи.
Salt randomSalt() {
    Salt salt{};
    if (RAND_bytes(salt.data(), salt.size()) != 1) throw FileError("Ошибка генерации соли.");
    return salt;
}

// Получает 32-байтовый промежуточный ключ из пароля и соли за 600000 итераций PBKDF2.
Key passwordKey(const string& password, const Salt& salt) {
    Key root{};
    if (password.size() > static_cast<size_t>(numeric_limits<int>::max()) ||
        PKCS5_PBKDF2_HMAC(password.data(), static_cast<int>(password.size()),
                         salt.data(), salt.size(), 600000, EVP_sha256(),
                         root.size(), root.data()) != 1)
        throw FileError("Не удалось получить ключ.");
    return root;
}

// Вычисляет HMAC метки label на промежуточном ключе. Разные метки дают ключам разное назначение.
Key deriveKey(const Key& root, const string& label) {
    Key result{};
    auto bytes = reinterpret_cast<const unsigned char*>(label.data());
    if (!HMAC(EVP_sha256(), root.data(), root.size(), bytes, label.size(), result.data(), nullptr))
        throw FileError("Ошибка вычисления HMAC.");
    return result;
}

// Сравнивает два значения фиксированной длины средствами OpenSSL, проверяя все байты.
bool sameKey(const Key& left, const Key& right) {
    return CRYPTO_memcmp(left.data(), right.data(), left.size()) == 0;
}

// Один потоковый контекст хранит состояние HMAC между порциями данных.
// Деструктор освобождает память и при нормальном возврате, и при ошибке чтения.
class MacContext {
public:
    EVP_MAC_CTX* handle;
    // Получает алгоритм HMAC у OpenSSL и создаёт для него контекст одной операции.
    MacContext() {
        EVP_MAC* algorithm = EVP_MAC_fetch(nullptr, "HMAC", nullptr);
        if (!algorithm) throw FileError("Не удалось начать проверку HMAC.");
        handle = EVP_MAC_CTX_new(algorithm);
        EVP_MAC_free(algorithm);  // У контекста уже есть собственная ссылка на алгоритм.
        if (!handle) throw FileError("Не удалось начать проверку HMAC.");
    }
    // Освобождает единственный контекст. Копирование владельца запрещено.
    ~MacContext() { EVP_MAC_CTX_free(handle); }
    MacContext(const MacContext&) = delete;
    MacContext& operator=(const MacContext&) = delete;
};

// Возвращает HMAC имени файла и оставшихся байтов потока. Заголовок пропущен вызывающим кодом.
Key fileTag(istream& payload, const Key& key, const string& purpose) {
    MacContext mac;
    char digest[] = "SHA256";
    OSSL_PARAM options[] = {
        OSSL_PARAM_construct_utf8_string(OSSL_MAC_PARAM_DIGEST, digest, 0),
        OSSL_PARAM_construct_end()
    };
    if (EVP_MAC_init(mac.handle, key.data(), key.size(), options) != 1)
        throw FileError("Не удалось начать проверку HMAC.");
    // Метка различает базу и отбор, даже если записи в них одинаковы.
    auto label = reinterpret_cast<const unsigned char*>(purpose.data());
    if (EVP_MAC_update(mac.handle, label, purpose.size()) != 1)
        throw FileError("Не удалось начать проверку HMAC.");

    array<char, 8192> block{};
    while (payload) {
        payload.read(block.data(), block.size());
        auto count = payload.gcount();
        // Последний блок часто короче 8192 байт. Включаем только фактически прочитанное.
        if (count > 0 && EVP_MAC_update(mac.handle,
                reinterpret_cast<const unsigned char*>(block.data()), count) != 1)
            throw FileError("Ошибка вычисления HMAC.");
    }
    if (payload.bad() || !payload.eof()) throw FileError("Ошибка чтения записей.");
    Key tag{};
    size_t length = 0;
    if (EVP_MAC_final(mac.handle, tag.data(), &length, tag.size()) != 1 || length != tag.size())
        throw FileError("Ошибка завершения HMAC.");
    return tag;
}
