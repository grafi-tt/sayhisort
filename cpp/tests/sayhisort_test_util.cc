#include "sayhisort_test_util.h"

#include "picoseeder/picoseeder.h"

namespace sayhisort::test {

std::mt19937_64 GetRNG(int seed, std::initializer_list<const char*> name) {
    picoseeder::Seeder s{seed};
    for (const char* n : name) {
        s << n;
    }
    std::seed_seq seq = s.emit_seed_seq();
    return std::mt19937_64{seq};
}

}  // namespace sayhisort::test
