#pragma once

#include <cstdlib>
#include <iostream>

// Non-strippable test checks. Unlike assert(), these remain active in Release
// builds compiled with NDEBUG, and a failed check returns a non-zero exit code.
#define CHECK(cond)                                                            \
    do {                                                                       \
        if (!(cond)) {                                                         \
            std::cerr << __FILE__ << ":" << __LINE__                           \
                      << " CHECK failed: " #cond "\n";                         \
            return EXIT_FAILURE;                                               \
        }                                                                      \
    } while (0)
