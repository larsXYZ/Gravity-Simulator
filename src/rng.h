#pragma once
#include <atomic>
#include <cstdint>
#include <random>

namespace simrng
{
    inline std::atomic<uint32_t> seed_value{0};
    inline std::atomic<bool> seeded{false};
    inline std::atomic<uint64_t> version{1};
    inline std::atomic<uint32_t> thread_counter{0};

    inline void seed(uint32_t s)
    {
        seed_value.store(s);
        seeded.store(true);
        version.fetch_add(1);
    }

    inline uint32_t current_seed() { return seed_value.load(); }
    inline bool is_seeded() { return seeded.load(); }

    // One engine per thread. When a seed is set, each thread gets a
    // deterministic stream (seed + thread_index * Knuth multiplier);
    // reseeding bumps the version so existing engines pick it up lazily.
    // Note: fully bit-reproducible runs also need a single worker thread
    // (OMP_NUM_THREADS=1), since parallel scheduling varies otherwise.
    inline std::default_random_engine& engine()
    {
        thread_local std::default_random_engine eng;
        thread_local uint32_t idx = UINT32_MAX;
        thread_local uint64_t seen_version = 0;

        const uint64_t v = version.load();
        if (seen_version != v)
        {
            if (idx == UINT32_MAX)
                idx = thread_counter.fetch_add(1);
            if (seeded.load())
                eng.seed(seed_value.load() + idx * 2654435761u);
            else
                eng.seed(std::random_device{}());
            seen_version = v;
        }
        return eng;
    }
}
