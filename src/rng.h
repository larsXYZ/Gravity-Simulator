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

    // The interface draws from its own numbers. Tools create bodies for their
    // previews in every drawn frame, which must not change how a seeded
    // simulation plays out. So do compositions and the dust of impacts, which are not to change it either.
    enum class Stream { Simulation, Interface, Composition, Ejecta };
    inline thread_local Stream current_stream = Stream::Simulation;

    // Uses a stream until the end of the scope.
    class StreamScope
    {
        Stream before;
    public:
        explicit StreamScope(Stream stream) : before(current_stream) { current_stream = stream; }
        ~StreamScope() { current_stream = before; }
        StreamScope(const StreamScope&) = delete;
        StreamScope& operator=(const StreamScope&) = delete;
    };

    // One engine per thread and stream. When a seed is set, each thread gets a
    // deterministic sequence (seed + thread_index * Knuth multiplier);
    // reseeding bumps the version so existing engines pick it up lazily.
    inline std::default_random_engine& engine()
    {
        thread_local std::default_random_engine engines[4];
        thread_local uint32_t idx = UINT32_MAX;
        thread_local uint64_t seen_version = 0;

        const uint64_t v = version.load();
        if (seen_version != v)
        {
            if (idx == UINT32_MAX)
                idx = thread_counter.fetch_add(1);
            if (seeded.load())
            {
                engines[0].seed(seed_value.load() + idx * 2654435761u);
                engines[1].seed(~(seed_value.load() + idx * 2654435761u));
                engines[2].seed((seed_value.load() + idx * 2654435761u) ^ 0x9e3779b9u);
                engines[3].seed((seed_value.load() + idx * 2654435761u) ^ 0x7f4a7c15u);
            }
            else
                for (auto& e : engines)
                    e.seed(std::random_device{}());
            seen_version = v;
        }
        return engines[static_cast<int>(current_stream)];
    }
}
