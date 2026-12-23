#pragma once

#include <stddef.h>
#include <stdint.h>

enum {
    SORT_KEY_CAPACITY = 1024
};

size_t sort_key_make(const char *text, char *key, size_t capacity);
char sort_key_initial(const char *text);
char sort_key_fold(uint32_t code_point);
int sort_key_compare(const char *left, const char *right);
size_t case_fold_make(const char *text, size_t length, char *folded, size_t capacity);
