#ifndef SAYHISORT_TEST_UTIL_H
#define SAYHISORT_TEST_UTIL_H

#include <random>

namespace sayhisort::test {

std::mt19937_64 GetRNG(int global_seed, const char* suite_name, const char* test_name);

}  // namespace sayhisort::test

#endif  // SAYHISORT_TEST_UTIL_H
