#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <vector>

namespace sl
{
using Tick = int64_t;
#ifdef SECRETLIVE_TEST_CLOCK
Tick now() noexcept;
#else
inline Tick now() noexcept
{
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}
#endif
constexpr Tick delay = 200;
constexpr Tick lease = 150;
constexpr Tick hold = 750;
enum class Focus { unknown, password, ordinary };

// The detector is the sole writer of the lease. Media callbacks never wait
// for another thread or call into the desktop accessibility services.
class Gate
{
    std::atomic<Tick> until{0};
    std::atomic<Focus> last{Focus::unknown};
    std::atomic<bool> locked{false};
    std::atomic<uint64_t> generation{1};
    Tick ready = 0;
    Tick previous = 0;
    bool confirming = false;

  public:
    void report(Focus focus, Tick time) noexcept
    {
        const bool continuous = confirming && time >= previous && time - previous < lease;
        previous = time;
        last.store(focus);
        if (focus != Focus::ordinary || !continuous) {
            if (until.exchange(0))
                ++generation;
            confirming = focus == Focus::ordinary;
            ready = time + hold;
            return;
        }
        if (time >= ready)
            until.store(time + lease);
    }

    void lock() noexcept
    {
        locked.store(true);
        ++generation;
    }
    void release() noexcept
    {
        ++generation;
        locked.store(false);
    }

    // A nonzero ticket is valid only for this uninterrupted open interval.
    uint64_t ticket(Tick time) const noexcept
    {
        const auto g = generation.load();
        return !locked.load() && time < until.load() && g == generation.load() ? g : 0;
    }

    const char *status(Tick time) const noexcept
    {
        if (locked.load())
            return "Locked manually. Return to automatic mode to resume.";
        if (ticket(time))
            return "Automatic mode. Passing delayed media.";
        if (last.load() == Focus::password)
            return "Cut. A secure field is focused.";
        if (last.load() == Focus::unknown)
            return "Cut. Check accessibility permissions or change focus.";
        return "Cut. Waiting for a stable focus signal.";
    }
};

// Invalidate a queue even if the source was inactive for the whole cut.
struct Continuity {
    uint64_t epoch = 0;
    Tick previous = 0;
    bool advance(uint64_t ticket, Tick time) noexcept
    {
        const bool keep = ticket && ticket == epoch && time >= previous && time - previous < lease;
        previous = time;
        epoch = ticket;
        return keep;
    }
};

class AudioDelay
{
    Continuity continuity;
    size_t position = 0, filled = 0;
    const size_t length, channels;
    std::vector<float> ring;
    Tick start = 0;
    std::vector<Tick> arrivals;

  public:
    AudioDelay(size_t rate, size_t count)
        : length((rate * delay + 999) / 1000), channels(count), ring(length * count), arrivals(length)
    {
    }

    void run(float *const *planes, size_t frames, uint64_t ticket, Tick time) noexcept
    {
        if (!continuity.advance(ticket, time)) {
            if (filled)
                std::fill(ring.begin(), ring.end(), 0.f);
            filled = position = 0;
            start = time;
        }
        if (!ticket || !length) {
            silence(planes, frames);
            return;
        }
        for (size_t ch = 0; ch < channels; ++ch) {
            float *plane = planes[ch];
            float *line = ring.data() + ch * length;
            size_t index = position;
            for (size_t i = 0; i < frames; ++i) {
                float sample = plane ? plane[i] : 0.f;
                // Reject bursts that would defeat the wall-clock guard.
                // Leave one block of scheduling slack for normal audio jitter.
                if (plane) {
                    const bool mature = time - start >= delay && filled + i >= length && i < length &&
                                        time - arrivals[index] >= lease;
                    plane[i] = mature ? line[index] : 0.f;
                }
                line[index] = sample;
                if (++index == length)
                    index = 0;
            }
        }
        for (size_t i = 0, index = position; i < frames; ++i) {
            arrivals[index] = time;
            if (++index == length)
                index = 0;
        }
        position = (position + frames) % length;
        filled = std::min(length, filled + frames);
    }

    void silence(float *const *planes, size_t frames) const noexcept
    {
        for (size_t ch = 0; ch < channels; ++ch)
            if (planes[ch])
                std::fill_n(planes[ch], frames, 0.f);
    }
};

// Indices into a pool of GPU textures. Once full, drop incoming frames
// instead of shortening the delay. An invalid slot is never presented.
class VideoDelay
{
    static constexpr size_t max_frames = 64;
    std::array<Tick, max_frames> times{};
    size_t head = 0, count = 0, capacity = 0;
    Continuity continuity;

  public:
    static constexpr int none = -1;

    void resize(uint32_t w, uint32_t h) noexcept
    {
        head = count = 0;
        constexpr size_t pixels = 192 * 1024 * 1024 / 4;
        capacity = w && h ? std::min(max_frames, pixels / w / h) : 0;
        if (capacity < 2)
            capacity = 0;
    }

    int advance(uint64_t ticket, Tick time) noexcept
    {
        if (!continuity.advance(ticket, time))
            head = count = 0;
        if (!ticket || !capacity)
            return none;
        while (count > 1 && time - times[(head + 1) % capacity] >= delay) {
            head = (head + 1) % capacity;
            --count;
        }
        if (count == capacity || (count && time - times[(head + count - 1) % capacity] <
                                               delay / static_cast<Tick>(capacity - 1)))
            return none;
        return static_cast<int>((head + count) % capacity);
    }

    void captured(int slot, Tick time) noexcept
    {
        times[slot] = time;
        ++count;
    }

    int display(Tick time) const noexcept
    {
        if (!count || time - times[head] < delay || time - times[head] > delay * 2)
            return none;
        return static_cast<int>(head);
    }
};
} // namespace sl
