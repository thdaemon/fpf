#pragma once

#include <stdio.h>

#define assert_eq(type, fmt, le, re) do { \
        type left = (le); \
        type right = (re); \
        if (left != right) { \
            fprintf(stderr, "[FAIL][%d] assertion %s == %s failed! (left = " fmt ", right = " fmt ")\n", __LINE__, #le, #re, left, right);\
            exit(1); \
        } else { \
            fprintf(stderr, "[OK][%d] %s == %s (" fmt ")\n", __LINE__, #le, #re, left);\
        } \
    } while(0);
