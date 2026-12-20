#pragma once

#include <array>
#include <istream>
#include <string>

using namespace std;

using Key = array<unsigned char, 32>;
using Salt = array<unsigned char, 16>;

Salt randomSalt();
Key passwordKey(const string& password, const Salt& salt);
Key deriveKey(const Key& root, const string& label);
bool sameKey(const Key& left, const Key& right);
Key fileTag(istream& payload, const Key& key, const string& purpose);
