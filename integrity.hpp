// Типы ключа и соли и интерфейс криптографических операций.
#pragma once

#include <array>
#include <istream>
#include <string>

using namespace std;

using Key = array<unsigned char, 32>;
using Salt = array<unsigned char, 16>;

// Возвращает 16 случайных байт соли. Ошибка генератора прерывает создание учётной записи.
Salt randomSalt();
// Получает 32-байтовый промежуточный ключ из пароля и соли за 600000 итераций PBKDF2.
Key passwordKey(const string& password, const Salt& salt);
// Вычисляет HMAC метки label на промежуточном ключе. Разные метки дают ключам разное назначение.
Key deriveKey(const Key& root, const string& label);
// Сравнивает два значения фиксированной длины средствами OpenSSL, проверяя все байты.
bool sameKey(const Key& left, const Key& right);
// Читает поток с текущей позиции и возвращает единый тег имени файла и данных. Ошибка вызывает FileError.
Key fileTag(istream& payload, const Key& key, const string& purpose);
