#pragma once
#include "account.hpp"

struct Profile {
    filesystem::path directory;
    Key key;
    string login;
};

Profile createProfile(const filesystem::path& root, const string& name,
                      const string& password, const string& repeat);
Profile openProfile(const filesystem::path& root, const string& name, const string& password);
int profileWait(const filesystem::path& root, const string& name);
