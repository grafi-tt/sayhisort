# SayhiSort

Fast, in-place and stable sort, which works in no_std without allocation. It's block merge sort implementation, inspired by [GrailSort](https://github.com/Mrrl/GrailSort).

It provides the following functions, which have the same semantics as `slice::sort` and `slice::sort_by`.

```rust
pub fn sort<T: Ord>(v: &mut [T]);
pub fn sort_by<T, F: FnMut(&T, &T) -> Ordering>(v: &mut [T], compare: F);
```

The crate is `#![no_std]` and never allocates memory. In contrast, `slice::sort` is unavailable without the `alloc` crate, since it requires a heap allocator for its working buffer, and `core` only provides the unstable `slice::sort_unstable`.

For targets where the binary size matters, such as microcontrollers, the `mini` feature makes the code about half as large at some cost of speed. It's intended to be used with `opt-level = "s"` or `"z"` for the whole project.

```toml
[dependencies]
sayhisort = { version = "0.1.0", features = ["mini"] }

# Applies to the whole project. A per-package override for `sayhisort` has little effect,
# since its generic sort functions are compiled in the crate that calls them.
[profile.release]
opt-level = "s"
```

See [GitHub repository](https://github.com/grafi-tt/sayhisort) for benchmark results and algorithm detail, as well as C++ implementation.
