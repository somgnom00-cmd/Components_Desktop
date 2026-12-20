#pragma once
#include "profiles.hpp"
#include "component.hpp"
#include <optional>
#include <functional>
#include <QWidget>

using namespace std;

optional<Profile> loginDialog(const filesystem::path& directory);

bool componentDialog(QWidget* parent, const Component* old,
                     const function<void(const Component&)>& save);
