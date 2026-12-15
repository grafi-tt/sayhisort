#include "sayhisort_profile_util.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <functional>
#include <iostream>
#include <tuple>

#include "sayhisort_bench_data.h"
#include "sayhisort_test_util.h"

#include "sayhisort_bench_runner.h"
#include "sayhisort_profile_bench_runner.h"
#include "stablesort_bench_runner.h"

#ifdef SAYHISORT_THIRDPARTY_BENCH
#include "third_party/grailsort_bench_runner.h"
#include "third_party/logsort_bench_runner.h"
#include "third_party/octosort_bench_runner.h"
#include "third_party/wikisort_bench_runner.h"
#endif

int main() {
    using namespace sayhisort::test;

    YamlReporter reporter(std::cout);

    constexpr int global_seed = 42;
    constexpr uint64_t kSize = 1500000;

#define BENCHDATA(name)                                                        \
    std::tuple<const char*, void (*)(uint64_t*, uint64_t, std::mt19937_64&)> { \
        #name, name                                                            \
    }
    static std::array kBenchData{
        BENCHDATA(Random),          BENCHDATA(RandomSqrtKeys),   BENCHDATA(RandomFewKeys),
        BENCHDATA(MostlyAscending), BENCHDATA(MostlyDescending), BENCHDATA(MostlyEqual),
        BENCHDATA(Ascending),       BENCHDATA(Descending),       BENCHDATA(Equal),
    };

    std::vector<uint64_t> data(kSize);
    std::vector<uint64_t> expected(kSize);
    for (auto [name, fn] : kBenchData) {
        reporter.push_key(name);
        const std::mt19937_64 gen = GetRNG(global_seed, "SayhiSortBench", name);

        std::mt19937_64 tmpgen = gen;
        fn(data.data(), kSize, tmpgen);
        RunStableSort(data);
        std::copy(data.begin(), data.end(), expected.begin());

        tmpgen = gen;
        fn(data.data(), kSize, tmpgen);
        {
            SAYHISORT_PERF_TRACE("sayhisort_profile");
            RunSayhiSortProfile(data);
        }
        Report(reporter, "sayhisort_profile", true);
        Report(reporter);
        reporter.pop();
        if (data != expected) {
            std::cout << "Result check failed!" << std::endl;
            return 1;
        }

        tmpgen = gen;
        fn(data.data(), kSize, tmpgen);
        {
            SAYHISORT_PERF_TRACE("sayhisort");
            RunSayhiSort(data);
        }
        Report(reporter, "sayhisort");
        if (data != expected) {
            std::cout << "Result check failed!" << std::endl;
            return 1;
        }

#ifdef SAYHISORT_THIRDPARTY_BENCH
        tmpgen = gen;
        fn(data.data(), kSize, tmpgen);
        {
            SAYHISORT_PERF_TRACE("wikisort");
            RunWikiSort(data);
        }
        Report(reporter, "wikisort");
        if (data != expected) {
            std::cout << "Result check failed!" << std::endl;
            return 1;
        }

        tmpgen = gen;
        fn(data.data(), kSize, tmpgen);
        {
            SAYHISORT_PERF_TRACE("octosort");
            RunOctoSort(data.data(), kSize);
        }
        Report(reporter, "octosort");
        if (data != expected) {
            std::cout << "Result check failed!" << std::endl;
            return 1;
        }

        tmpgen = gen;
        fn(data.data(), kSize, tmpgen);
        {
            SAYHISORT_PERF_TRACE("grailsort");
            RunGrailSort(data);
        }
        Report(reporter, "grailsort");
        if (data != expected) {
            std::cout << "Result check failed!" << std::endl;
            return 1;
        }
#endif

        tmpgen = gen;
        fn(data.data(), kSize, tmpgen);
        {
            SAYHISORT_PERF_TRACE("std::stable_sort");
            RunStableSort(data);
        }
        Report(reporter, "std::stable_sort");
        if (data != expected) {
            std::cout << "Result check failed!" << std::endl;
            return 1;
        }

#ifdef SAYHISORT_THIRDPARTY_BENCH
        tmpgen = gen;
        fn(data.data(), kSize, tmpgen);
        {
            SAYHISORT_PERF_TRACE("logsort");
            RunLogSort(data.data(), kSize);
        }
        Report(reporter, "logsort");
        if (data != expected) {
            std::cout << "Result check failed!" << std::endl;
            return 1;
        }
#endif

        reporter.pop();
    }

    return 0;
}
