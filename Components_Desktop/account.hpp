#pragma once

#include "integrity.hpp"
#include <filesystem>

using namespace std;

bool accountExists(const filesystem::path& directory);
Key registerUser(const filesystem::path& directory, const string& name,
                 const string& password, const string& repeat);
int loginWait(const filesystem::path& directory);
Key signIn(const filesystem::path& directory, const string& name,
           const string& password);
