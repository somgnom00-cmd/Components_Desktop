// Диалог входа и форма одной складской позиции.
#pragma once
#include "account.hpp"
#include "component.hpp"
#include <optional>
#include <functional>
#include <QWidget>

using namespace std;

// На первом запуске создаёт учётную запись. При отмене возвращает nullopt.
optional<Key> loginDialog(const filesystem::path& directory);

// При ошибке ввода оставляет все поля открытыми для исправления.
bool componentDialog(QWidget* parent, const Component* old,
                     const function<void(const Component&)>& save);
