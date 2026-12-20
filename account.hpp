// Создание и проверка единственной локальной учётной записи.
#pragma once

#include "integrity.hpp"
#include <filesystem>

using namespace std;

// Проверяет в указанном каталоге наличие файла учётной записи.
bool accountExists(const filesystem::path& directory);
// Создаёт account.bin из логина и подтверждённого пароля. Возвращает ключ файлов или сообщает об ошибке.
Key registerUser(const filesystem::path& directory, const string& name,
                 const string& password, const string& repeat);
// Сколько секунд осталось до следующей попытки входа.
int loginWait(const filesystem::path& directory);
// Читает параметры из account.bin, проверяет логин и пароль и возвращает ключ файлов при совпадении.
Key signIn(const filesystem::path& directory, const string& name,
           const string& password);
