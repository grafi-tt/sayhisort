#ifndef SAYHISORT_H
#define SAYHISORT_H

#ifndef SAYHISORT_PERF_TRACE
#define SAYHISORT_PERF_TRACE(...)
#define SAYHISORT_H_PERF_TRACE_STUB
#endif

#include <algorithm>
#include <functional>
#include <iterator>
#include <type_traits>
#include <utility>

#if __cpp_concepts >= 201707L && __cpp_lib_concepts >= 201907L && __cpp_lib_ranges >= 201911L
#include <ranges>
#endif

#if __cpp_lib_constexpr_algorithms >= 201806L
#define SAYHISORT_CONSTEXPR_SWAP constexpr
#else
#define SAYHISORT_CONSTEXPR_SWAP
#endif

// Fix inlining decisions, instead of depending on the compiler's heuristic threshold.
// MergeOneLevel is the boundary: routines in the merge loop are always inlined into it, and the routines running once
// per merge are kept out of it.
#if defined(__GNUC__)
#define SAYHISORT_ALWAYS_INLINE __attribute__((always_inline)) inline
#define SAYHISORT_NOINLINE __attribute__((noinline))
#elif defined(_MSC_VER)
#define SAYHISORT_ALWAYS_INLINE __forceinline
#define SAYHISORT_NOINLINE __declspec(noinline)
#else
#define SAYHISORT_ALWAYS_INLINE inline
#define SAYHISORT_NOINLINE
#endif

namespace sayhisort {

namespace detail {

using ::std::iter_swap;

template <typename Iterator>
struct ReversedIterator {
    using difference_type = typename ::std::iterator_traits<Iterator>::difference_type;
    using value_type = typename ::std::iterator_traits<Iterator>::value_type;
    using pointer = typename ::std::iterator_traits<Iterator>::pointer;
    using reference = typename ::std::iterator_traits<Iterator>::reference;
    using iterator_category = typename ::std::iterator_traits<Iterator>::iterator_category;

    Iterator base;

    constexpr ReversedIterator& operator++() {
        --base;
        return *this;
    }
    constexpr ReversedIterator& operator--() {
        ++base;
        return *this;
    }
    constexpr ReversedIterator& operator+=(difference_type d) {
        base -= d;
        return *this;
    }
    constexpr ReversedIterator& operator-=(difference_type d) {
        base += d;
        return *this;
    }

    constexpr ReversedIterator operator++(int) { return ReversedIterator{base--}; }
    constexpr ReversedIterator operator--(int) { return ReversedIterator{base++}; }
    constexpr ReversedIterator operator+(difference_type d) const { return ReversedIterator{base - d}; }
    constexpr ReversedIterator operator-(difference_type d) const { return ReversedIterator{base + d}; }

    constexpr reference operator*() const {
        Iterator tmp = base;
        return *--tmp;
    }
    constexpr pointer operator->() const {
        Iterator tmp = base;
        if constexpr (::std::is_pointer_v<Iterator>) {
            return --tmp;
        } else {
            return (--tmp).operator->();
        }
    }

    constexpr friend ReversedIterator operator+(difference_type d, ReversedIterator a) { return a + d; }
    constexpr friend difference_type operator-(ReversedIterator a, ReversedIterator b) { return b.base - a.base; }

    constexpr friend bool operator==(ReversedIterator a, ReversedIterator b) { return a.base == b.base; }
    constexpr friend bool operator!=(ReversedIterator a, ReversedIterator b) { return a.base != b.base; }
    constexpr friend bool operator<(ReversedIterator a, ReversedIterator b) { return a.base > b.base; }
    constexpr friend bool operator<=(ReversedIterator a, ReversedIterator b) { return a.base >= b.base; }
    constexpr friend bool operator>(ReversedIterator a, ReversedIterator b) { return a.base < b.base; }
    constexpr friend bool operator>=(ReversedIterator a, ReversedIterator b) { return a.base <= b.base; }

private:
    friend SAYHISORT_ALWAYS_INLINE void iter_swap(ReversedIterator a, ReversedIterator b) {
        iter_swap(--a.base, --b.base);
    }
};

template <typename Iterator>
ReversedIterator(Iterator) -> ReversedIterator<Iterator>;

// Whether `Iterator` moves forward. Code generic over the direction uses it, e.g. to divide sequences from the end.
template <typename Iterator>
constexpr bool kForward = true;
template <typename Iterator>
constexpr bool kForward<ReversedIterator<Iterator>> = false;

/**
 * @brief Identity projection, used when no projection is given.
 */
struct Identity {
    template <typename T>
    constexpr T&& operator()(T&& t) const noexcept {
        return static_cast<T&&>(t);
    }
};

/**
 * @brief Comparator of elements pointed by iterators, applying projection.
 *
 * To benefit from EBO, each of `Comp` and `Proj` is inherited if it is an empty and non-final class type. Other
 * function objects (function pointers, member pointers, final classes and stateful objects) are held as members.
 * If `Comp` and `Proj` are the same class or one is a base of the other, EBO is disabled for both, since inheriting
 * both makes ambiguous (or even inaccessible) bases. Such a case is unusual and need not be optimized.
 */
// EBO applied for both Comp and Proj
template <typename Comp, typename Proj,
          bool = std::is_empty_v<Comp> && !std::is_final_v<Comp> && !std::is_base_of_v<Comp, Proj> &&
                 !std::is_base_of_v<Proj, Comp>,
          bool = std::is_empty_v<Proj> && !std::is_final_v<Proj> && !std::is_base_of_v<Comp, Proj> &&
                 !std::is_base_of_v<Proj, Comp>>
struct IterComp : Comp, Proj {
    constexpr IterComp(Comp comp, Proj proj) : Comp{comp}, Proj{proj} {}
    template <typename Iterator, bool strict = true>
    constexpr bool operator()(Iterator lhs, Iterator rhs, std::bool_constant<strict> = {}) {
        Comp& comp = *this;
        Proj& proj = *this;
        if constexpr (strict) {
            return std::invoke(comp, std::invoke(proj, *lhs), std::invoke(proj, *rhs));
        } else {
            return !std::invoke(comp, std::invoke(proj, *rhs), std::invoke(proj, *lhs));
        }
    }
    template <typename Iterator, bool strict = true>
    constexpr bool operator()(ReversedIterator<Iterator> lhs, ReversedIterator<Iterator> rhs,
                              std::bool_constant<strict> = {}) {
        Comp& comp = *this;
        Proj& proj = *this;
        if constexpr (strict) {
            return std::invoke(comp, std::invoke(proj, *rhs), std::invoke(proj, *lhs));
        } else {
            return !std::invoke(comp, std::invoke(proj, *lhs), std::invoke(proj, *rhs));
        }
    }
};

// EBO applied for Comp
template <typename Comp, typename Proj>
struct IterComp<Comp, Proj, true, false> : Comp {
    constexpr IterComp(Comp comp, Proj proj) : Comp{comp}, proj_{proj} {}
    template <typename Iterator, bool strict = true>
    constexpr bool operator()(Iterator lhs, Iterator rhs, std::bool_constant<strict> = {}) {
        Comp& comp = *this;
        if constexpr (strict) {
            return std::invoke(comp, std::invoke(proj_, *lhs), std::invoke(proj_, *rhs));
        } else {
            return !std::invoke(comp, std::invoke(proj_, *rhs), std::invoke(proj_, *lhs));
        }
    }
    template <typename Iterator, bool strict = true>
    constexpr bool operator()(ReversedIterator<Iterator> lhs, ReversedIterator<Iterator> rhs,
                              std::bool_constant<strict> = {}) {
        Comp& comp = *this;
        if constexpr (strict) {
            return std::invoke(comp, std::invoke(proj_, *rhs), std::invoke(proj_, *lhs));
        } else {
            return !std::invoke(comp, std::invoke(proj_, *lhs), std::invoke(proj_, *rhs));
        }
    }

private:
    Proj proj_;
};

// EBO applied for Proj
template <typename Comp, typename Proj>
struct IterComp<Comp, Proj, false, true> : Proj {
    constexpr IterComp(Comp comp, Proj proj) : Proj{proj}, comp_{comp} {}
    template <typename Iterator, bool strict = true>
    constexpr bool operator()(Iterator lhs, Iterator rhs, std::bool_constant<strict> = {}) {
        Proj& proj = *this;
        if constexpr (strict) {
            return std::invoke(comp_, std::invoke(proj, *lhs), std::invoke(proj, *rhs));
        } else {
            return !std::invoke(comp_, std::invoke(proj, *rhs), std::invoke(proj, *lhs));
        }
    }
    template <typename Iterator, bool strict = true>
    constexpr bool operator()(ReversedIterator<Iterator> lhs, ReversedIterator<Iterator> rhs,
                              std::bool_constant<strict> = {}) {
        Proj& proj = *this;
        if constexpr (strict) {
            return std::invoke(comp_, std::invoke(proj, *rhs), std::invoke(proj, *lhs));
        } else {
            return !std::invoke(comp_, std::invoke(proj, *lhs), std::invoke(proj, *rhs));
        }
    }

private:
    Comp comp_;
};

// no EBO
template <typename Comp, typename Proj>
struct IterComp<Comp, Proj, false, false> {
    constexpr IterComp(Comp comp, Proj proj) : comp_{comp}, proj_{proj} {}
    template <typename Iterator, bool strict = true>
    constexpr bool operator()(Iterator lhs, Iterator rhs, std::bool_constant<strict> = {}) {
        if constexpr (strict) {
            return std::invoke(comp_, std::invoke(proj_, *lhs), std::invoke(proj_, *rhs));
        } else {
            return !std::invoke(comp_, std::invoke(proj_, *rhs), std::invoke(proj_, *lhs));
        }
    }
    template <typename Iterator, bool strict = true>
    constexpr bool operator()(ReversedIterator<Iterator> lhs, ReversedIterator<Iterator> rhs,
                              std::bool_constant<strict> = {}) {
        if constexpr (strict) {
            return std::invoke(comp_, std::invoke(proj_, *rhs), std::invoke(proj_, *lhs));
        } else {
            return !std::invoke(comp_, std::invoke(proj_, *lhs), std::invoke(proj_, *rhs));
        }
    }

private:
    Comp comp_;
    Proj proj_;
};

template <typename Iterator>
using diff_t = typename ::std::iterator_traits<Iterator>::difference_type;

//
// Utilities
//

/**
 * @brief Rotate two chunks split at `middle`
 *
 * @param first
 * @param middle
 *   @pre first < middle
 * @param last
 *   @pre middle < last
 */
template <typename Iterator>
SAYHISORT_CONSTEXPR_SWAP void Rotate(Iterator first, Iterator middle, Iterator last) {
    diff_t<Iterator> l_len = middle - first;
    diff_t<Iterator> r_len = last - middle;

    // Helix rotation while the shorter side has 32 or more items
    // description available: https://github.com/scandum/rotate#helix-rotation
    //
    // Each sweep swaps two ranges whose distance is the length of the shorter side. A short distance causes chains of
    // store-to-load forwarding and makes vectorization impossible, so the sweep is used only if the distance is 32 or
    // more.
    //
    // The sweep is written as a double loop, which swaps the same items in the same order as a single loop. In a
    // single loop, the two swapped ranges `[first, first + r_len)` and `[middle, middle + r_len)` overlap, and the
    // distance of 32 or more isn't known at compile time. GCC vectorizes it with a runtime check of the distance, but
    // Clang checks only whether the ranges overlap at all, and always falls back to the scalar loop. Splitting the
    // sweep into blocks of the shorter length makes the two ranges of each inner loop adjacent and non-overlapping,
    // so that Clang also takes the vectorized loop. The outer loop and the runtime check cost is little, since each
    // block has 32 or more items.
    while (true) {
        if (l_len <= r_len) {
            if (l_len < 32) {
                break;
            }
            // Helix rotation from left to right
            diff_t<Iterator> rem = r_len % l_len;
            Iterator stop = middle;
            do {
                // End of the current block, without advancing the iterator beyond `last`
                stop = last - stop < l_len ? last : stop + l_len;
                do {
                    iter_swap(first++, middle++);
                } while (middle != stop);
            } while (middle != last);
            if (!rem) {
                return;
            }
            middle = last - rem;
            l_len -= rem;
            r_len = rem;
        } else {
            if (r_len < 32) {
                break;
            }
            // Helix rotation from right to left
            diff_t<Iterator> rem = l_len % r_len;
            Iterator stop = middle;
            do {
                // Start of the current block, without advancing the iterator beyond `first`
                stop = stop - first < r_len ? first : stop - r_len;
                do {
                    iter_swap(--last, --middle);
                } while (middle != stop);
            } while (middle != first);
            if (!rem) {
                return;
            }
            middle = first + rem;
            r_len -= rem;
            l_len = rem;
        }
    }

    // Triple reversal if the shorter side has less than 32 items
    //
    // Each item moves at most twice and the swaps of each reversal are independent, so there are no long chains of
    // store-to-load forwarding even if one side is very short. Reversals are vectorizable since the swapped ranges
    // don't overlap.
    Iterator f = first;
    Iterator m = middle;
    Iterator l = last;
    while (f < --m) {
        iter_swap(f++, m);
    }
    while (middle < --l) {
        iter_swap(middle++, l);
    }
    while (first < --last) {
        iter_swap(first++, last);
    }
}

/**
 * @brief Search for key in sorted sequence.
 *
 * @param first
 *   @pre first < last
 * @param last
 * @return pos
 *   @post If strict=true:  for any x in [first, last),  comp(proj(*x), proj(*key)) iff x < pos
 *   @post If strict=false: for any x in [first, last), !comp(proj(*key), proj(*x)) iff x < pos
 */
template <bool strict, typename Iterator, typename Comp, typename Proj>
constexpr Iterator BinarySearch(Iterator first, Iterator last, Iterator key, IterComp<Comp, Proj> iter_comp) {
    // So-called monobound binary search
    // The algorithm statically determines how many times the loop body runs, so that CPU pipeline becomes happier
    // See https://github.com/scandum/binary_search for idea
    Iterator base = first;
    diff_t<Iterator> len = last - first + 1;
    diff_t<Iterator> mid{};

    while ((mid = len / 2)) {
        Iterator pivot = base + mid;
        if (iter_comp(pivot - 1, key, std::bool_constant<strict>{})) {
            base = pivot;
        }
        len -= mid;
    }
    return base;
}

//
// Basic merge routines
//

template <typename Iterator>
struct MergeResult {
    bool xs_consumed;
    Iterator rest;
};

/**
 * @brief Merge adjacent sequences xs and ys into the buffer before xs. The buffer moves while merging.
 *
 * When xs or ys becomes empty, the function returns which of xs or ys is fully consumed, as well as
 * the iterator to the rest data.
 *
 * The sequence ys cannot be longer than the length of the buffer (because buffer overrun isn't checked.)
 *
 * @param buf
 *   @pre buf < xs. We let buf_len = xs - buf.
 *   @post rest - buf = buf_len.
 * @param xs
 *   @pre xs < ys
 * @param ys
 *   @pre ys < ys_last
 *   @pre ys_last - ys <= buf_len
 * @param ys_last
 * @param iter_comp
 * @return xs_consumed: Whether `rest` contains elements from `ys`.
 * @return rest: Elements not merged.
 *   @post xs < rest < ys_last
 *
 * @note The implementation actually works if xs or ys is empty, but the behaviour shall not be depended on.
 */
template <bool is_xs_from_right, typename Iterator, typename Comp, typename Proj>
SAYHISORT_ALWAYS_INLINE SAYHISORT_CONSTEXPR_SWAP MergeResult<Iterator> MergeWithBuf(Iterator& buf, Iterator xs,
                                                                                    Iterator ys, Iterator ys_last,
                                                                                    IterComp<Comp, Proj> iter_comp) {
    Iterator xs_last = ys;

#if 0
    while (xs < xs_last && ys < ys_last) {
        if (iter_comp(xs, ys, std::bool_constant<is_xs_from_right>{})) {
            iter_swap(buf++, xs++);
        } else {
            iter_swap(buf++, ys++);
        }
    }
    bool xs_consumed = xs == xs_last;
#else
    // So-called cross merge optimization is applied
    // See https://github.com/scandum/quadsort#cross-merge for idea
    while (xs < xs_last - 1 && ys < ys_last - 1) {
        if (iter_comp(xs + 1, ys, std::bool_constant<is_xs_from_right>{})) {
            iter_swap(buf++, xs++);
            iter_swap(buf++, xs++);
        } else if (!iter_comp(xs, ys + 1, std::bool_constant<is_xs_from_right>{})) {
            iter_swap(buf++, ys++);
            iter_swap(buf++, ys++);
        } else {
            bool y_pos = iter_comp(xs, ys, std::bool_constant<is_xs_from_right>{});
            iter_swap(buf + !y_pos, xs++);
            iter_swap(buf + y_pos, ys++);
            buf += 2;
        }
    }

    bool xs_consumed = xs == xs_last;

    if (xs == xs_last - 1) {
        xs_consumed = false;
        do {
            if (iter_comp(xs, ys, std::bool_constant<is_xs_from_right>{})) {
                iter_swap(buf++, xs++);
                xs_consumed = true;
                break;
            }
            iter_swap(buf++, ys++);
        } while (ys < ys_last);

    } else if (ys == ys_last - 1) {
        xs_consumed = true;
        do {
            if (!iter_comp(xs, ys, std::bool_constant<is_xs_from_right>{})) {
                iter_swap(buf++, ys++);
                xs_consumed = false;
                break;
            }
            iter_swap(buf++, xs++);
        } while (xs < xs_last);
    }
#endif

    // Case: xs == xs_last
    //    [ merged | buffer | buffer | right ]
    //            buf       xs       ys    ys_last
    if (xs_consumed) {
        return {true, ys};
    }

    // Case: ys == ys_last
    //    [ merged | buffer | left  | buffer ]
    //            buf       xs   xs_last     ys
    // -> After repeatedly applying swaps:
    //    [ merged | buffer | buffer | left  ]
    //            buf       xs       ys    ys_last
    do {
        iter_swap(--ys, --xs_last);
    } while (xs_last != xs);
    return {false, ys};
}

/**
 * @brief Merge sequences xs and ys in-place.
 *
 * When xs or ys becomes empty, the function returns which of xs or ys is fully consumed, as well as
 * the iterator to the rest data.
 *
 * @param xs
 *   @pre xs < ys
 * @param ys
 *   @pre ys < ys_last
 * @param ys_last
 * @param iter_comp
 * @note For better performance, `xs` shouldn't be longer than `ys`.
 *       The time complexity is `O((m + log(n)) * min(m, n, j, k) + n)`, where
 *       `m` and `n` are the lengths of `xs` and `ys`, whereas `j` and `k` are
 *       the numbers of unique keys in `xs` and `ys`.
 */
template <bool is_xs_from_right, typename Iterator, typename Comp, typename Proj>
SAYHISORT_ALWAYS_INLINE SAYHISORT_CONSTEXPR_SWAP MergeResult<Iterator> MergeWithoutBuf(Iterator xs, Iterator ys,
                                                                                       Iterator ys_last,
                                                                                       IterComp<Comp, Proj> iter_comp) {
    while (true) {
        // Seek xs so that xs[0] > ys[0]
        xs = BinarySearch<is_xs_from_right>(xs, ys, ys, iter_comp);
        if (xs == ys) return {true, ys};
        // Insert xs into ys
        Iterator ys_upper = ys + 1;
        if (ys_upper != ys_last) {
            ys_upper = BinarySearch<!is_xs_from_right>(ys_upper, ys_last, xs, iter_comp);
        }
        Rotate(xs, ys, ys_upper);
        xs += ys_upper - ys;
        ys = ys_upper;
        if (ys_upper == ys_last) {
            return {false, xs};
        }
    }
}

//
// Block merge subroutines
//

/**
 * @brief Interleave blocks from two sorted sequences, so that blocks are sorted by their first elements.
 *
 * @param imit
 * @param blocks
 *   @pre [imit, imit + imit_len) and [blocks, blocks + num_blocks * block_len) are non-overlapping
 * @param imit_len
 *   @pre imit_len is a non-negative multiple of 2
 * @param block_len
 *   @pre block_len is positive
 * @param iter_comp
 */
template <typename Iterator, typename Comp, typename Proj>
SAYHISORT_NOINLINE SAYHISORT_CONSTEXPR_SWAP Iterator InterleaveBlocks(Iterator imit, Iterator blocks,
                                                                      diff_t<Iterator> imit_len,
                                                                      diff_t<Iterator> block_len,
                                                                      IterComp<Comp, Proj> iter_comp) {
    if (!imit_len) {
        return imit;
    }

    // Algorithm similar to wikisort's block movement
    // https://github.com/BonzaiThePenguin/WikiSort/blob/master/Chapter%203.%20In-Place.md
    //
    // While interleaving, the state of blocks is like:
    //   [interleaved | left_permuted | right]
    // We pick the least block `least_left` from `left_permuted` by linear search.
    // Then we compare `least_left` with `right[0]`, and swap the selected block for
    // `left_permuted[0]`.

    auto swapBlock = [block_len](Iterator a, Iterator b) {
        if (a == b) {
            return;
        }
        diff_t<Iterator> i = block_len;
        do {
            iter_swap(a++, b++);
        } while (--i);
    };

    Iterator left_keys = imit;
    Iterator right_keys = imit + imit_len / 2;
    Iterator left_blocks = blocks;
    Iterator right_blocks = left_blocks + imit_len / 2 * block_len;

    Iterator least_left_key = left_keys;
    Iterator least_left_block = left_blocks;
    Iterator least_right_key = right_keys;
    Iterator orig_right_key = right_keys;
    Iterator last_right_key = right_keys + imit_len / 2;

    while (true) {
        if (right_keys == last_right_key || !iter_comp(right_blocks, least_left_block)) {
            iter_swap(left_keys, least_left_key);
            swapBlock(left_blocks, least_left_block);

            ++left_keys;
            left_blocks += block_len;
            if (left_keys == right_keys) {
                break;
            }

            least_left_key = left_keys;
            least_left_block = left_blocks;
            for (Iterator key = left_keys < orig_right_key ? orig_right_key : left_keys + 1; key < right_keys; ++key) {
                if (iter_comp(key, least_left_key)) {
                    least_left_key = key;
                }
            }
            least_left_block += (least_left_key - left_keys) * block_len;

        } else {
            iter_swap(left_keys, right_keys);
            swapBlock(left_blocks, right_blocks);

            if (left_keys == least_left_key) {
                least_left_key = right_keys;
                least_left_block = right_blocks;
            }
            if (right_keys == least_right_key) {
                least_right_key = left_keys;
            }

            ++left_keys;
            ++right_keys;
            left_blocks += block_len;
            right_blocks += block_len;
        }
    }

    return least_right_key;
}

/**
 * @brief Sort interleaved keys in imitation buffer, using another auxiliary buffer.
 *
 * @param imit
 * @param imit_len
 *   @pre imit_len is a positive multiple of 2
 * @param buf
 *   @pre [imit, imit + imit_len) and [buf, buf + imit_len / 2) are non-overlapping
 * @param mid_key
 * @param iter_comp
 */
template <typename Iterator, typename Comp, typename Proj>
SAYHISORT_NOINLINE SAYHISORT_CONSTEXPR_SWAP void DeinterleaveImitation(Iterator imit, diff_t<Iterator> imit_len,
                                                                       Iterator buf, Iterator mid_key,
                                                                       IterComp<Comp, Proj> iter_comp) {
    // Bin-sort like algorithm based on partitioning.
    // The same algorithm is found in HolyGrailsort.
    // https://github.com/HolyGrailSortProject/Holy-Grailsort/blob/ccfcc4315c6ccafbca5f6a51886710898a06c8a1/Holy%20Grail%20Sort/Java/Summer%20Dragonfly%20et%20al.'s%20Rough%20Draft/src/holygrail/HolyGrailSort.java#L1328-L1330
    iter_swap(mid_key, buf);
    Iterator left_cur = mid_key;
    Iterator right_cur = buf + 1;
    Iterator cur = mid_key + 1;
    mid_key = buf;

    while (cur != imit + imit_len) {
        if (iter_comp(cur, mid_key)) {
            iter_swap(left_cur++, cur++);
        } else {
            iter_swap(right_cur++, cur++);
        }
    }

    // Append right keys in `buf` to `left_cur`
    do {
        iter_swap(left_cur++, buf++);
    } while (buf != right_cur);
}

/**
 * @brief Sort interleaved keys in imitation buffer, in-place.
 *
 * @param imit
 * @param imit_len
 *   @pre imit_len is a positive multiple of 2
 * @param mid_key
 * @param iter_comp
 */
template <typename Iterator, typename Comp, typename Proj>
SAYHISORT_NOINLINE SAYHISORT_CONSTEXPR_SWAP void DeinterleaveImitation(Iterator imit, diff_t<Iterator> imit_len,
                                                                       Iterator mid_key,
                                                                       IterComp<Comp, Proj> iter_comp) {
    // We colour each key by whether they are from left or right.
    // Then we can see the imitation buffer as a sequence of runs with alternating colour.
    //
    // In one iteration, the algorithm rotates pairs of (right, left)-runs alternately.
    // When no such a pair is found, all keys are properly sorted.
    // Each iteration halves the number of pairs, so the algorithm works in O(N log N), where
    // N is size of `imit`.
    //
    // If the number of pairs doesn't decrease, the comparator must be inconsistent. The loop is aborted in that case
    // to ensure termination.
    //
    // The idea to rotate pairs of runs is borrowed from HolyGrailsort's algorithm.
    // https://github.com/HolyGrailSortProject/Holy-Grailsort/blob/ccfcc4315c6ccafbca5f6a51886710898a06c8a1/Holy%20Grail%20Sort/Java/Summer%20Dragonfly%20et%20al.'s%20Rough%20Draft/src/holygrail/HolyGrailSort.java#L1373-L1376
    diff_t<Iterator> l_runlength = 0;
    // Initialized with an upper bound, since there are at most `imit_len / 2` pairs.
    diff_t<Iterator> num_rl_pairs = imit_len;
    diff_t<Iterator> old_num_rl_pairs{};

    do {
        diff_t<Iterator> r_runlength = 0;
        old_num_rl_pairs = num_rl_pairs;
        num_rl_pairs = 0;

        Iterator cur = imit;
        while (true) {
            if (cur == imit + imit_len || !iter_comp(cur, mid_key)) {
                if (l_runlength) {
                    if (++num_rl_pairs % 2) {
                        Iterator l_run = cur - l_runlength;
                        Iterator r_run = l_run - r_runlength;
                        Rotate(r_run, l_run, cur);
                        if (num_rl_pairs == 1) {
                            mid_key = cur - r_runlength;
                        }
                    }
                    l_runlength = 0;
                    r_runlength = 0;
                }
                if (cur == imit + imit_len) {
                    break;
                }
                ++r_runlength;
            } else {
                l_runlength += !!r_runlength;
            }
            ++cur;
        }
    } while (num_rl_pairs > 1 && num_rl_pairs < old_num_rl_pairs);
}

//
// Full block merge
//

template <typename SsizeT>
struct BlockingParam {
    SsizeT num_blocks;
    SsizeT block_len;
    SsizeT first_block_len;
    SsizeT last_block_len;
};

template <bool has_buf, typename Iterator, typename Comp, typename Proj>
SAYHISORT_ALWAYS_INLINE SAYHISORT_CONSTEXPR_SWAP MergeResult<Iterator> DispatchMerge(bool is_xs_from_right,
                                                                                     Iterator& buf, Iterator xs,
                                                                                     Iterator ys, Iterator ys_last,
                                                                                     IterComp<Comp, Proj> iter_comp) {
    if constexpr (has_buf) {
        if (is_xs_from_right) {
            return MergeWithBuf<true>(buf, xs, ys, ys_last, iter_comp);
        } else {
            return MergeWithBuf<false>(buf, xs, ys, ys_last, iter_comp);
        }
    } else {
        if (is_xs_from_right) {
            return MergeWithoutBuf<true>(xs, ys, ys_last, iter_comp);
        } else {
            return MergeWithoutBuf<false>(xs, ys, ys_last, iter_comp);
        }
    }
}

template <bool has_buf, typename Iterator, typename Comp, typename Proj>
SAYHISORT_ALWAYS_INLINE SAYHISORT_CONSTEXPR_SWAP void MergeAdjacentBlocks(Iterator imit, Iterator& buf, Iterator blocks,
                                                                          const BlockingParam<diff_t<Iterator>>& p,
                                                                          Iterator mid_key,
                                                                          IterComp<Comp, Proj> iter_comp) {
    diff_t<Iterator> num_remained_blocks = p.num_blocks;

    enum BlockOrigin {
        kLeft,
        kRight,
    };

    Iterator xs = blocks;
    Iterator last_block_before_ys = xs;
    BlockOrigin xs_origin = kLeft;
    --num_remained_blocks;

    Iterator ys = xs + p.first_block_len;

    do {
        Iterator ys_last = ys + (--num_remained_blocks ? p.block_len : p.last_block_len);
        BlockOrigin ys_origin = (num_remained_blocks && iter_comp(imit++, mid_key)) ? kLeft : kRight;

        if (ys_origin == xs_origin) {
            last_block_before_ys = ys;
            ys = ys_last;
            continue;
        }

        if (xs != last_block_before_ys) {
            if constexpr (has_buf) {
                if (num_remained_blocks) {
                    // Safely skip continuing blocks that have the same origin.
                    // Blocks are sorted by the first elements, so we can safely seek to
                    // the position `last_block_before_ys + 1`.
                    // The sequence `xs` won't be empty, since `block_len >= 2`.
                    do {
                        iter_swap(buf++, xs++);
                    } while (xs != last_block_before_ys + 1);
                }
            } else {
                if (num_remained_blocks) {
                    // Safely skip continuing blocks as done in `has_buf` case.
                    xs = last_block_before_ys + 1;
                } else if (ys - xs > p.last_block_len) {
                    // Ensure that `xs` is not longer than `ys`. This is crucial to ensure time complexity due to
                    // implementation of `MergeWithoutBuf`.
                    Rotate(xs, ys, ys_last);
                    ys = xs + p.last_block_len;
                    xs_origin = kRight;
                }
            }
        }

        MergeResult<Iterator> mr = DispatchMerge<has_buf>(xs_origin == kRight, buf, xs, ys, ys_last, iter_comp);
        xs = mr.rest;
        last_block_before_ys = xs;
        xs_origin = static_cast<BlockOrigin>(static_cast<bool>(xs_origin) ^ mr.xs_consumed);

        ys = ys_last;
    } while (num_remained_blocks);

    if constexpr (has_buf) {
        while (xs != ys) {
            iter_swap(buf++, xs++);
        }
    }
}

template <bool has_buf, typename Iterator, typename Comp, typename Proj>
SAYHISORT_ALWAYS_INLINE SAYHISORT_CONSTEXPR_SWAP void MergeBlocking(Iterator imit, Iterator& buf, Iterator blocks,
                                                                    const BlockingParam<diff_t<Iterator>>& p,
                                                                    IterComp<Comp, Proj> iter_comp) {
    // Skip interleaving the first block and the last one, which may have shorter length.
    diff_t<Iterator> imit_len = p.num_blocks - 2;
    Iterator mid_key = InterleaveBlocks(imit, blocks + p.first_block_len, imit_len, p.block_len, iter_comp);

    MergeAdjacentBlocks<has_buf>(imit, buf, blocks, p, mid_key, iter_comp);

    // `imit_len` is 0 if there are only two blocks, e.g. no keys are collected. Skip the call in that case, since the
    // prologue and epilogue of `DeinterleaveImitation` may be costly (e.g. saving registers and vzeroupper).
    if (!imit_len) {
        return;
    }
    if constexpr (has_buf) {
        DeinterleaveImitation(imit, imit_len, buf, mid_key, iter_comp);
    } else {
        DeinterleaveImitation(imit, imit_len, mid_key, iter_comp);
    }
}

//
// Blocking control
//

/**
 * @brief Compute an over-approximation of sqrt(x)
 *
 * @param x
 *   @pre x >= 8
 * @return r
 *   @post r = 3, if x = 8
 *   @post r = 4, if 9 <= x <= 16 (exhaustively checked by test)
 *   @post sqrt(x) <= r < sqrt(x) * 1.25, if x > 16 (exhaustively checked for x < 28 by test, and
 *                                                   mathematically shown for x >= 28 in code comments)
 *         This is a rough bound required for algorithm correctness. Actual value is much more precise.
 */
template <typename SsizeT>
constexpr SsizeT OverApproxSqrt(SsizeT x) {
    // https://en.wikipedia.org/wiki/Methods_of_computing_square_roots#Binary_estimates
    //
    // Find a number `n`, so that `x` can be represented as `x = a * 2^{2n}` where `a` in [0.5, 2.0).
    SsizeT n = 1;
    SsizeT p = x;
    do {
        ++n;
        p /= 4;
    } while (p >= 8);

    // `r0 = 2^{n-1} + ceil(x * 2^{-(n+1)}) = ceil((0.5 + 0.5 * a) * 2^n)`, which is an over-approx of `sqrt(x)` .
    //
    // We can bound `r0` using the well-known formula:
    //
    //   sqrt(x) <= (0.5 + 0.5 * a) * 2^n <= (1.5/sqrt(2)) * sqrt(x) .
    //
    // The upper bound of `r0` is
    //
    //   r0 <= (0.5 + 0.5 * a) * 2^n + 1
    //      <= (1.5 / sqrt(2)) * sqrt(x) + 1
    //      = (1.5 / sqrt(2) + 1 / sqrt(x)) * sqrt(x) .
    //
    // For `x >= 28`, it's easy to check that `r0 < 1.25 * sqrt(x)`.
    SsizeT r0 = (SsizeT{1} << (n - 1)) + ((x - 1) >> (n + 1)) + 1;

    // Apply Newton's method (also known as Heron's method) and take ceil.
    // https://en.wikipedia.org/wiki/Methods_of_computing_square_roots#Heron's_method
    // As `r0` is an over-approx, the method returns a refined over-approx value `r`,
    // which satisfies `sqrt(x) <= r <= r0`.
    return (r0 + (x - 1) / r0) / 2 + 1;
}

template <typename SsizeT>
struct MergeSortControl {
    /**
     * @param num_keys
     *   @pre num_keys == 0 or num_keys >= 8
     * @param data_len
     *   @pre data_len > 8
     * @post 5 <= this->seq_len <= 8
     *
     * The space consisting of unique keys is divided by imitation buffer (recording block permutation) and
     * merge buffer (holding merged block elements). So `num_keys = imit_len + buf_len` holds.
     *
     * We don't record the leftmost and rightmost block into the imitation buffer (due to remainder handling).
     * Therefore the number of blocks is at most `imit_len + 2`.
     *
     * The value `bufferable_len` is the maximum length of a sequence, that can be block-merged with buffering.
     * Imitation buffer holds permutation of blocks in the two sequences which will be block-merged, and
     * merge buffer must be large enough to store a block. So it's defined by
     *
     *   bufferable_len = (imit_len + 2) / 2 * buf_len .
     *
     * When `num_keys = num_desired_key`, where `num_desired_key = 2 * OverApproxSqrt(len) - 2`,
     *
     *   (imit_len + 2) / 2 =  floor(OverApproxSqrt(len) / 2)
     *                      >= (OverApproxSqrt(len) - 1) / 2, and
     *
     *   buf_len = num_desired_key - imit_len
     *           = (num_desired_key + 2) - (imit_len + 2)
     *           = 2 * OverApproxSqrt(len) - floor(OverApproxSqrt(len) / 2) * 2
     *           >= OverApproxSqrt(len) .
     *
     * In this case
     *
     *   bufferable_len >= (OverApproxSqrt(len)^2 - OverApproxSqrt(len)) / 2
     *                  =  (OverApproxSqrt(len)^2 - (num_keys + 2) / 2) / 2
     *                  >= (len - (num_keys / 2) - 1) / 2 .
     *
     * As `num_keys >= 2`, we have `bufferable_len * 2 >= len - (num_keys / 2) - 1 >= len - num_keys`.
     * Thus buffering is enabled until the last merge level, ensuring O(len) time complexity for each merge level.
     *
     */
    constexpr MergeSortControl(SsizeT num_keys, SsizeT data_len) : data_len{data_len} {
        if (num_keys) {
            // Need to ensure that
            //
            //   (1) imit_len >= 2 ,
            //   (2) buf_len >= imit_len + 2 ,
            //   (3) bufferable_len >= 8 .
            //
            // (1) is straightforward, because we require `num_keys >= 8`.
            //
            // To prove (2), we use `imit_len + 2 <= (num_keys + 2) / 2`, which is immediate from definition. Now we
            // have
            //
            //   buf_len = num_keys - imit_len
            //           = (num_keys + 2) - (imit_len + 2)
            //           >= (num_keys + 2) / 2
            //           >= imit_len + 2 .
            //
            // Using (1) and (2), we can show (3) as follows:
            //
            //     bufferable_len = (imit_len + 2) / 2 * buf_len
            //                    >= (imit_len + 2) * (imit_len + 2) / 2
            //                    >= 8 .
            imit_len = (num_keys + 2) / 4 * 2 - 2;
            buf_len = num_keys - imit_len;
            bufferable_len = (imit_len + 2) / 2 * buf_len;
        }

        while ((data_len - 1) >> (log2_num_seqs + 3)) {
            ++log2_num_seqs;
        }
        // Here `5 <= seq_len <= 8` holds.
        // If `num_keys != 0`, we can safely adopt buffered merge logic at the first level.
        // Since `bufferable_len >= 8` is assured, `seq_len <= bufferable_len` is always satisfied here.
        seq_len = ((data_len - 1) >> log2_num_seqs) + 1;
    }

    constexpr SsizeT Next() {
        --log2_num_seqs;
        seq_len = ((data_len - 1) >> log2_num_seqs) + 1;

        if (!buf_len) {
            return 0;
        }
        forward = !forward;

        if (log2_num_seqs == 0 || seq_len > bufferable_len) {
            // No more buffered merge will be done. Need to clean up the buffer here.
            SsizeT old_buf_len = buf_len;
            imit_len += buf_len / 2 * 2;
            buf_len = 0;
            bufferable_len = 0;
            return old_buf_len;
        }
        return 0;
    }

    /**
     * imit_len is non-negative and multiple of 2.
     * imit_len + buf_len = num_keys.
     */
    SsizeT imit_len = 0;
    /**
     * buf_len is non-negative.
     * If buf_len > 0
     *   - seq_len <= bufferable_len
     *   - imit_len + 2 <= buf_len
     */
    SsizeT buf_len = 0;
    //! bufferable_len = ((imit_len + 2) / 2) * buf_len
    SsizeT bufferable_len = 0;
    //! data_len > 8
    SsizeT data_len;

    SsizeT log2_num_seqs = 1;
    SsizeT seq_len{};
    bool forward = true;
};

template <typename SsizeT>
constexpr BlockingParam<SsizeT> DetermineBlocking(const MergeSortControl<SsizeT>& ctrl) {
    SsizeT seq_len = ctrl.seq_len;

    SsizeT max_num_blocks = ctrl.imit_len + 2;
    SsizeT num_blocks{};
    if (ctrl.buf_len) {
        // We don't need to check `num_blocks <= max_num_blocks` since it's ensured by `seq_len <= bufferable_len`.
        num_blocks = ((seq_len - 1) / ctrl.buf_len + 1) * 2;
    } else if (!ctrl.imit_len) {
        // No keys are available, so `num_blocks = max_num_blocks = 2`. (`limit_num_blocks >= 2` always holds.)
        // Skipping `limit_num_blocks` also avoids computing `seq_len * 2`, which may exceed `len` when `len <= 16`.
        num_blocks = 2;
    } else {
        // Limit the number of blocks by `sqrt(2 * seq_len)`. It must be O(`sqrt(seq_len)`) to assure that
        // `InterleaveBlocks` runs in O(`seq_len`) time complexity.
        SsizeT limit_num_blocks = seq_len / OverApproxSqrt(seq_len * 2) * 2;
        num_blocks = max_num_blocks < limit_num_blocks ? max_num_blocks : limit_num_blocks;
    }

    // Proof that `block_len >= 3`.
    // (NOTE: probably a tighter bound is possible. For the sake of algorithm correctness `block_len >= 2` is enough.)
    //
    // If `buf_len = 0`, it's easy to see `block_len` is over-approx of `sqrt(2 * seq_len)`, since `limit_num_blocks`
    // must be a multiple of 2 and under-approx of `sqrt(2 * seq_len)`. As `seq_len >= 5`, we have `block_len >= 3`.
    //
    // Otherwise, we first note that
    //
    //    ceil(seq_len / buf_len) <= seq_len / buf_len + 1
    //                            = seq_len * (1 / buf_len + 1 / seq_len) .
    //
    // Using `buf_len >= imit_len + 2 >= 4` and `seq_len >= 5`, we also have
    //
    //    1 / buf_len + 1 / seq_len <= 1/4 + 1/5
    //                              = 0.45 .
    //
    // Therefore
    //
    //    ceil(seq_len / buf_len) <= seq_len * 0.45
    //
    // holds.
    //
    // From the definition of `block_len`, we have
    //
    //   block_len = ceil(seq_len / ceil(seq_len / buf_len))
    //             >= seq_len / ceil(seq_len / buf_len)
    //             >= 1 / 0.45 .
    //
    // Thus `block_len >= 3` follows, as `block_len` is an integer.
    SsizeT block_len = (seq_len - 1) / (num_blocks / 2) + 1;

    // We need to prove `residual_len >= 2` to assure that all blocks have positive length.
    // (Note that `residual_len` may be decremented once in `MergeOneLevel`.)
    //
    // Proof:
    // We first show the following lemma. Let `N` and `m` be positive integers, such that
    // `N >= m ** 2`, `N >= 2` and `m >= 1`.
    //
    //   (lemma):  N - ceil(N / m) * (m - 1) >= 2 .
    //
    // There are three cases.
    //
    //   (1):  m = 1 .
    //   (2):  m >= 2, and N is a multiple of m .
    //   (3):  m >= 2, and N isn't a multiple of m .
    //
    // If case (1) and (2), it's trivial to check that (lemma) holds.
    // For case (3), we can use the following property:
    //
    //   ceil(N / m) <= (N / m) + ((m - 1) / m) .
    //
    // By multiplying `m` to left and right hand sides, we have
    //
    //   ceil(N / m) * m <= N + (m - 1) .
    //
    // So
    //
    //   ceil(N / m) * (m - 1) <= N + (m - 1) - ceil(N / m) .
    //
    // holds.
    //
    // Since `N >= (m ** 2) + 1` from (3), `ceil(N / m) >= m + 1` holds. Thus we have
    //
    //   ceil(N / m) * (m - 1) <= N + (m - 1) - (m + 1)
    //                         =  N - 2 ,
    //
    // which is equivalent to (lemma). Thus the lemma is proven.
    //
    // To prove `residual_len >= 2`, let `N = seq_len` and `m = num_blocks / 2`. Now it's enough to show that
    //
    //   (proposition):  seq_len >= (num_blocks / 2) ** 2 ,
    //   (*):            seq_len >= 2 , and
    //   (**):           num_blocks / 2 >= 1 .
    //
    // Note that (*) and (**) are immediate from the function's requirement.
    //
    // When `buf_len = 0`, the definition of `limit_num_blocks` ensures that (proposition) is satisfied.
    // For the case `buf_len > 0`, we use the following constraints.
    //
    //   (a):  imit_len + 2 <= buf_len .                   (by MergeSortControl)
    //   (b):  seq_len <= (imit_len + 2) / 2 * buf_len .   (by MergeSortControl)
    //   (c):  num_blocks / 2 = ceil(seq_len / buf_len) .  (by definition)
    //
    // From (a) and (b), we have `seq_len <= (buf_len ** 2) / 2`. Therefore
    //
    //   (d):  buf_len >= sqrt(2) * sqrt(seq_len)
    //
    // holds. Using (c) and (d), we have
    //
    //   (e):  num_blocks / 2 <= ceil(sqrt(seq_len) / sqrt(2)) .
    //
    // Thanks to (e), it's easy to see that the following (subprop) is enough to prove (proposition).
    //
    //   (subprop):  sqrt(seq_len) >= ceil(sqrt(seq_len) / sqrt(2)) .
    //
    // As the function requires `seq_len >= 5`, we show subprop for the cases
    //
    //   (1): 5 <= seq_len <= 11 , and
    //   (2): seq_len >= 12 .
    //
    // For the case (1), subprop can be shown by exhaustive search. For the case (2), we have
    // `sqrt(seq_len) >= sqrt(seq_len) / sqrt(2) + 1`. Thus (subprop) is satisfied.
    //
    // Therefore we have proven `residual_len >= 2`.

    SsizeT residual_len = seq_len - block_len * (num_blocks / 2 - 1);

    return {num_blocks, block_len, residual_len, residual_len};
}

//
// Bottom-up merge sort logics
//

/**
 * @brief Helper to evenly divide an array whose length may not be a power of 2
 *
 * The algorithm simulates real-number division. That is, when an array with its length `L` is
 * divided into `n` sequences, the `i`-th sequence is the slice of the following range:
 *   [ floor(i * (L/n)) , floor((i+1) * (L/n)) ) .
 * Since `n` is power of 2, we can exactly compute the range by tracking the fractional part by an integer.
 */
template <typename SsizeT, bool forward = true>
struct SequenceDivider {
    constexpr SequenceDivider(SsizeT data_len, SsizeT log2_num_seqs)
        : log2_num_seqs{log2_num_seqs},
          num_seqs{SsizeT{1} << log2_num_seqs},
          remainder{(data_len - 1) % num_seqs + 1},
          frac_counter{0} {
        if constexpr (!forward) {
            remainder = num_seqs - remainder;
        }
    }

    constexpr bool Next() {
        frac_counter += remainder;
        bool no_carry = !(frac_counter & (SsizeT{1} << log2_num_seqs));
        if constexpr (!forward) {
            no_carry = !no_carry;
        }
        frac_counter &= (SsizeT{1} << log2_num_seqs) - 1;
        --num_seqs;
        return no_carry;
    }

    constexpr bool IsEnd() const { return !num_seqs; }

    SsizeT log2_num_seqs;
    SsizeT num_seqs;
    SsizeT remainder;
    SsizeT frac_counter;
};

/**
 * @brief Merge each pair of adjacent sequences, doubling the sequence length.
 *
 * The layout is `[imit | buf | data]` in the direction of `Iterator`. If `Iterator` is `ReversedIterator`, the
 * sequences are divided from the end, and `imit` is the start of the reversed imitation buffer.
 */
template <bool has_buf, typename Iterator, typename Comp, typename Proj>
SAYHISORT_NOINLINE SAYHISORT_CONSTEXPR_SWAP void MergeOneLevel(Iterator imit, Iterator buf, Iterator data,
                                                               const MergeSortControl<diff_t<Iterator>>& ctrl,
                                                               BlockingParam<diff_t<Iterator>> p,
                                                               IterComp<Comp, Proj> iter_comp) {
    SAYHISORT_PERF_TRACE("MergeOneLevel");
    SequenceDivider<diff_t<Iterator>, kForward<Iterator>> seq_div{ctrl.data_len, ctrl.log2_num_seqs};
    diff_t<Iterator> residual_len = p.first_block_len;
    do {
        bool lseq_decr = seq_div.Next();
        bool rseq_decr = seq_div.Next();
        diff_t<Iterator> merging_len = (ctrl.seq_len - lseq_decr) + (ctrl.seq_len - rseq_decr);
        p.first_block_len = residual_len - lseq_decr;
        p.last_block_len = residual_len - rseq_decr;

        MergeBlocking<has_buf>(imit, buf, data, p, iter_comp);
        data += merging_len;
    } while (!seq_div.IsEnd());
}

//
// Small array sorting
//

/**
 * @brief Sort data by odd-even sort algorithm. Sorting is stable.
 *
 * It's suitable for small data. Data length is passed as a template argument for generating specialized code.
 * This overload is for trivially copyable items. All passes are fully unrolled by recursion.
 *
 * @tparam len
 *   @pre len >= 0
 * @param data
 * @param iter_comp
 */
template <int len, typename Iterator, typename Comp, typename Proj, int i = 0>
SAYHISORT_CONSTEXPR_SWAP auto OddEvenSort(Iterator data, IterComp<Comp, Proj> iter_comp)
    -> std::enable_if_t<std::is_trivially_copyable_v<typename std::iterator_traits<Iterator>::value_type>> {
    if constexpr (i < len) {
        for (diff_t<Iterator> j = i % 2; j < len - 1; j += 2) {
            if (iter_comp(data + (j + 1), data + j)) {
                iter_swap(data + j, data + (j + 1));
            }
        }
        OddEvenSort<len, Iterator, Comp, Proj, i + 1>(data, iter_comp);
    }
}

/**
 * @brief Sort data by odd-even sort algorithm. Sorting is stable.
 *
 * This overload is for non-trivially copyable items. Compare and swap are typically heavy for them, so
 * unrolling passes only bloats code.
 *
 * @tparam len
 *   @pre len >= 0
 * @param data
 * @param iter_comp
 */
template <int len, typename Iterator, typename Comp, typename Proj>
SAYHISORT_CONSTEXPR_SWAP auto OddEvenSort(Iterator data, IterComp<Comp, Proj> iter_comp)
    -> std::enable_if_t<!std::is_trivially_copyable_v<typename std::iterator_traits<Iterator>::value_type>> {
    for (int i = 0; i < len; ++i) {
        for (diff_t<Iterator> j = i % 2; j < len - 1; j += 2) {
            if (iter_comp(data + (j + 1), data + j)) {
                iter_swap(data + j, data + (j + 1));
            }
        }
    }
}

/**
 * @brief Sort leaf sequences divided by bottom-up merge sorting.
 *
 * @param data
 * @param seq_len
 *   @pre 5 <= seq_len <= 8; or seq_len == 4 and seq_div.Next() never returns true
 * @param seq_div
 * @param iter_comp
 */
template <typename Iterator, typename Comp, typename Proj>
SAYHISORT_CONSTEXPR_SWAP void SortLeaves(Iterator data, diff_t<Iterator> seq_len,
                                         SequenceDivider<diff_t<Iterator>> seq_div, IterComp<Comp, Proj> iter_comp) {
    SAYHISORT_PERF_TRACE("SortLeaves");
#if 0
    do {
        bool decr = seq_div.Next();
        diff_t<Iterator> len = seq_len - decr;
        if (len == 4) {
            OddEvenSort<4>(data, iter_comp);
        } else if (len == 5) {
            OddEvenSort<5>(data, iter_comp);
        } else if (len == 6) {
            OddEvenSort<6>(data, iter_comp);
        } else if (len == 7) {
            OddEvenSort<7>(data, iter_comp);
        } else if (len == 8) {
            OddEvenSort<8>(data, iter_comp);
        }
        data += len;
    } while (!seq_div.IsEnd());
#else
    // Apply optimization similar to threaded code technique https://en.wikipedia.org/wiki/Threaded_code
    // Though branch misprediction isn't a problem, it reduces the number of branch instructions without
    // duplicating template instantiation of OddEvenSort<n>.
    enum Dispatcher {
        Len4,
        Len5,
        Len6,
        Len7,
        Len8,
    };
    diff_t<Iterator> len = seq_len - seq_div.Next();
    Dispatcher dispatcher = static_cast<Dispatcher>(static_cast<int>(len - 4));
    while (true) {
        switch (dispatcher) {
            case Len4:
                OddEvenSort<4>(data, iter_comp);
                data += 4;
                if (seq_div.IsEnd()) {
                    return;
                }
                len = seq_len - seq_div.Next();
                if (len == 4) {
                    dispatcher = Len4;
                    break;
                }
                [[fallthrough]];
            case Len5:
                OddEvenSort<5>(data, iter_comp);
                data += 5;
                if (seq_div.IsEnd()) {
                    return;
                }
                len = seq_len - seq_div.Next();
                if (len == 4) {
                    dispatcher = Len4;
                    break;
                }
                if (len == 5) {
                    dispatcher = Len5;
                    break;
                }
                [[fallthrough]];
            case Len6:
                OddEvenSort<6>(data, iter_comp);
                data += 6;
                if (seq_div.IsEnd()) {
                    return;
                }
                len = seq_len - seq_div.Next();
                if (len == 5) {
                    dispatcher = Len5;
                    break;
                }
                if (len == 6) {
                    dispatcher = Len6;
                    break;
                }
                [[fallthrough]];
            case Len7:
                OddEvenSort<7>(data, iter_comp);
                data += 7;
                if (seq_div.IsEnd()) {
                    return;
                }
                len = seq_len - seq_div.Next();
                if (len == 6) {
                    dispatcher = Len6;
                    break;
                }
                if (len == 7) {
                    dispatcher = Len7;
                    break;
                }
                [[fallthrough]];
            case Len8:
                OddEvenSort<8>(data, iter_comp);
                data += 8;
                if (seq_div.IsEnd()) {
                    return;
                }
                len = seq_len - seq_div.Next();
                if (len == 7) {
                    dispatcher = Len7;
                    break;
                } else {
                    dispatcher = Len8;
                    break;
                }
        }
    }
#endif
}

/**
 * @brief Sort data with its length 0 to 8. Sorting is stable.
 *
 * @param data
 * @param len
 *   @pre 0 <= len <= 8
 * @param iter_comp
 */
template <typename Iterator, typename Comp, typename Proj>
SAYHISORT_CONSTEXPR_SWAP void Sort0To8(Iterator data, diff_t<Iterator> len, IterComp<Comp, Proj> iter_comp) {
    if (len <= 1) {
        return;
    }
    if (len <= 3) {
        if (iter_comp(data + 1, data)) {
            iter_swap(data, data + 1);
        }
        if (len == 2) {
            return;
        }
        if (iter_comp(data + 2, data + 1)) {
            iter_swap(data + 1, data + 2);
        }
        if (iter_comp(data + 1, data)) {
            iter_swap(data, data + 1);
        }
        return;
    }
    return SortLeaves(data, len, {len, diff_t<Iterator>{0}}, iter_comp);
}

/**
 * @brief Sort data by heapsort.
 *
 * @param data
 * @param len
 *   @pre len >= 2
 * @param iter_comp
 */
template <typename Iterator, typename Comp, typename Proj>
SAYHISORT_NOINLINE SAYHISORT_CONSTEXPR_SWAP void HeapSort(Iterator data, diff_t<Iterator> len,
                                                          IterComp<Comp, Proj> iter_comp) {
    auto left = [](diff_t<Iterator> i) -> diff_t<Iterator> { return i * 2 + 1; };
    auto right = [](diff_t<Iterator> i) -> diff_t<Iterator> { return i * 2 + 2; };
    auto parent = [](diff_t<Iterator> i) -> diff_t<Iterator> { return (i - 1) / 2; };

    diff_t<Iterator> start = parent(len - 1);
    while (true) {
        // shift down
        diff_t<Iterator> cur = start;
        while (cur < parent(len)) {  // right(cur) < len
            diff_t<Iterator> l = left(cur);
            diff_t<Iterator> r = right(cur);
            cur = iter_comp(data + l, data + r) ? r : l;
        }
        if (cur < len / 2) {  // left(cur) < len
            cur = left(cur);
        }
        while (iter_comp(data + cur, data + start)) {
            if (cur <= start) {
                return;  // bailout since invalid comparison operator given
            }
            cur = parent(cur);
        }
        while (cur > start) {
            iter_swap(data + cur, data + start);
            cur = parent(cur);
        }
        // create a heap
        if (start) {
            --start;
            continue;
        }
        // pop from a heap
        if (!--len) {
            break;
        }
        iter_swap(data, data + len);
    }
}

//
// Full sorting
//

/**
 * @brief Collect unique keys.
 *
 * @param first
 * @param last
 *   @pre last - first >= 2
 * @param num_desired_keys
 *   @pre num_desired_keys >= 2
 */
template <typename Iterator, typename Comp, typename Proj>
SAYHISORT_CONSTEXPR_SWAP diff_t<Iterator> CollectKeys(Iterator first, Iterator last, diff_t<Iterator> num_desired_keys,
                                                      IterComp<Comp, Proj> iter_comp) {
    SAYHISORT_PERF_TRACE("CollectKeys");
    Iterator keys = first;
    Iterator keys_last = first + 1;
    Iterator cur = first + 1;
    --num_desired_keys;

    do {
        Iterator inspos = BinarySearch<true>(keys, keys_last, cur, iter_comp);
        if (inspos == keys_last || iter_comp(cur, inspos)) {
            // Rotate keys forward so that insertion works in O(num_keys)
            if (cur - keys_last) {
                Rotate(keys, keys_last, cur);
                keys += cur - keys_last;
                inspos += cur - keys_last;
            }
            // Insert the new key
            for (Iterator tmp = cur; tmp > inspos; --tmp) {
                iter_swap(tmp, tmp - 1);
            }
            keys_last = cur + 1;
            --num_desired_keys;
        }
    } while (num_desired_keys && ++cur < last);

    if (keys - first) {
        Rotate(first, keys, keys_last);
    }
    return keys_last - keys;
}

template <typename Iterator, typename Comp, typename Proj>
SAYHISORT_CONSTEXPR_SWAP Iterator Sort(Iterator first, Iterator last, IterComp<Comp, Proj> iter_comp) {
    diff_t<Iterator> len = last - first;
    if (len <= 8) {
        Sort0To8(first, len, iter_comp);
        return last;
    }

    Iterator imit = first;
    diff_t<Iterator> num_keys = 0;
    if (len > 16) {
        // We show that `len - num_desired_keys > 8`.
        //
        // Since `len > 16`, `OverApproxSqrt(len) < sqrt(len) * 1.25` is assured. So we have
        //
        //   len - num_desired_keys = len - 2 * OverApproxSqrt(len) + 2
        //                          > len - 2 * sqrt(len) * 1.25 + 2
        //                          = (sqrt(len) - 2.5) * sqrt(len) + 2 .
        //
        // As `sqrt(len) > 4`, `len - num_desired_keys > 8` holds.
        diff_t<Iterator> num_desired_keys = 2 * OverApproxSqrt(len) - 2;
        num_keys = CollectKeys(first, last, num_desired_keys, iter_comp);
        if (num_keys < 8) {
            imit += num_keys;
            len -= num_keys;
            num_keys = 0;
        }
    }

    // `data_len > 8`, because
    //   * if `8 < len <= 16`: `num_keys = 0`, and
    //   * if `len > 16`:      `len - num_desired_keys > 8` whereas `num_keys <= num_desired_keys`.
    diff_t<Iterator> data_len = len - num_keys;
    MergeSortControl ctrl{num_keys, data_len};

    Iterator data = imit + num_keys;
    SortLeaves(data, ctrl.seq_len, {ctrl.data_len, ctrl.log2_num_seqs}, iter_comp);

    do {
        BlockingParam p = DetermineBlocking(ctrl);

        if (ctrl.forward) {
            if (ctrl.buf_len) {
                MergeOneLevel<true>(imit, imit + ctrl.imit_len, data, ctrl, p, iter_comp);
            } else {
                MergeOneLevel<false>(imit, imit + ctrl.imit_len, data, ctrl, p, iter_comp);
            }
        } else {
            // Layout: [ imit | data | buf ], which is [ buf | data | imit ] when reversed.
            MergeOneLevel<true>(ReversedIterator{imit + p.num_blocks - 2}, ReversedIterator{last},
                                ReversedIterator{last - ctrl.buf_len}, ctrl, p, iter_comp);
        }

        if (diff_t<Iterator> old_buf_len = ctrl.Next()) {
            Iterator buf = data - old_buf_len;
            if (!ctrl.forward) {
                Iterator back_buf = last;
                Iterator back_data = last - old_buf_len;
                do {
                    iter_swap(--back_data, --back_buf);
                } while (back_data != buf);
                ctrl.forward = true;
            }
            HeapSort(buf, old_buf_len, iter_comp);
        }
    } while (ctrl.log2_num_seqs);

    if (first != data) {
        MergeWithoutBuf<false>(first, data, last, iter_comp);
    }
    return last;
}

}  // namespace detail

#if __cpp_concepts >= 201707L && __cpp_lib_concepts >= 201907L && __cpp_lib_ranges >= 201911L

template <::std::random_access_iterator I, ::std::sentinel_for<I> S, typename Comp = ::std::ranges::less,
          typename Proj = ::std::identity>
    requires ::std::indirectly_swappable<I> && ::std::indirect_strict_weak_order<Comp, ::std::projected<I, Proj>>
SAYHISORT_CONSTEXPR_SWAP I sort(I first, S last, Comp comp = {}, Proj proj = {}) {
    // The sentinel may not be sized, so find the end iterator in the same way as `std::ranges::sort`.
    return detail::Sort(first, ::std::ranges::next(first, last), detail::IterComp{comp, proj});
}

template <::std::ranges::random_access_range R, typename Comp = ::std::ranges::less, typename Proj = ::std::identity>
    requires ::std::indirectly_swappable<::std::ranges::iterator_t<R>> &&
             ::std::indirect_strict_weak_order<Comp, ::std::projected<::std::ranges::iterator_t<R>, Proj>>
SAYHISORT_CONSTEXPR_SWAP ::std::ranges::borrowed_iterator_t<R> sort(R&& range, Comp comp = {}, Proj proj = {}) {
    auto first = ::std::ranges::begin(range);
    // The sentinel may not be sized (e.g. `std::views::take_while`), so find the end iterator in the same way as
    // `std::ranges::sort`.
    auto last = ::std::ranges::next(first, ::std::ranges::end(range));
    return detail::Sort(first, last, detail::IterComp{comp, proj});
}

#else

template <typename Iterator, typename Sentinel, typename Comp = ::std::less<>>
SAYHISORT_CONSTEXPR_SWAP Iterator sort(Iterator first, Sentinel last, Comp comp = {}) {
    return detail::Sort(first, first + (last - first), detail::IterComp{comp, detail::Identity{}});
}

#endif

}  // namespace sayhisort

#ifdef SAYHISORT_H_PERF_TRACE_STUB
#undef SAYHISORT_PERF_TRACE
#endif

#undef SAYHISORT_ALWAYS_INLINE
#undef SAYHISORT_NOINLINE

#endif  // SAYHISORT_H
