#include "sayhisort_test_util.h"

#include "picoseeder/picoseeder.h"

namespace sayhisort::test {

std::mt19937_64 GetRNG(int global_seed, const char* suite_name, const char* test_name) {
    picoseeder::Seeder s;
    s << global_seed << suite_name << test_name;
    std::seed_seq seq = s.emit_seed_seq();
    return std::mt19937_64{seq};
}

}  // namespace sayhisort::test
