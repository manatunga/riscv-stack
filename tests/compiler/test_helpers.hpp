#include <cstdlib>
#include <format>
#include <iostream>

#define CHECK(expr)                                                                    \
    do                                                                                 \
    {                                                                                  \
        if (!(expr))                                                                   \
        {                                                                              \
            std::cerr << std::format("FAIL [{}:{}]: {}\n", __FILE__, __LINE__, #expr); \
            std::exit(1);                                                              \
        }                                                                              \
    } while (false)
