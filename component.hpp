#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

using namespace std;

struct Component {
    char inv_number[24]{};
    char category[48]{};
    char model[96]{};
    char manufacturer[64]{};
    int32_t quantity{};
    int32_t min_stock{};
    int32_t price{};
    int32_t status{};
};

constexpr int32_t max_quantity = 100000;

string trim(const string& text);
void setText(char* field, size_t capacity, const string& input,
             const string& fieldName);
void validate(const Component& item);
bool isLowStock(const Component& item);
int64_t stockValue(const Component& item);
