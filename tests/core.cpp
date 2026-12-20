#include "../src/privacy.hpp"
#include <cassert>
#include <iostream>
#include <random>

using namespace sl;

void ordinary(Gate &g, Tick from, Tick to)
{
    for (Tick t = from; t <= to; t += 25)
        g.report(Focus::ordinary, t);
}

int main()
{
    Gate g;
    assert(!g.ticket(0));
    ordinary(g, 0, 725);
    assert(!g.ticket(749));
    g.report(Focus::ordinary, 750);
    auto first = g.ticket(750);
    assert(first);
    assert(!g.ticket(900));
    g.report(Focus::ordinary, 900);
    assert(!g.ticket(900));
    ordinary(g, 925, 1650);
    assert(g.ticket(1650) && g.ticket(1650) != first);
    g.report(Focus::password, 1651);
    assert(!g.ticket(1651));
    ordinary(g, 1700, 2400);
    assert(!g.ticket(2400));
    g.report(Focus::unknown, 2401);
    ordinary(g, 2425, 3175);
    assert(g.ticket(3175));
    g.lock();
    ordinary(g, 3200, 4000);
    assert(!g.ticket(4000));
    g.release();
    assert(g.ticket(4000));
    g.report(Focus::password, 4001);
    g.lock();
    g.release();
    assert(!g.ticket(4001));

    for (size_t rate : {44100, 48000, 96000}) {
        AudioDelay sound(rate, 2);
        const size_t n = rate / 100;
        std::vector<float> l(n), r(n);
        float *stereo[]{l.data(), r.data()};
        for (int i = 0; i < 100; ++i) {
            std::fill(l.begin(), l.end(), 0.75f);
            std::fill(r.begin(), r.end(), -0.25f);
            sound.run(stereo, n, i < 35 ? 1 : i < 45 ? 0 : 2, i * 10);
            const bool live = (i >= 20 && i < 35) || i >= 65;
            for (size_t j = 0; j < n; ++j) {
                assert(l[j] == (live ? 0.75f : 0.f));
                assert(r[j] == (live ? -0.25f : 0.f));
            }
        }
        sound.run(stereo, n, 2, 1500);
        assert(l[0] == 0.f && r[0] == 0.f);
    }
    VideoDelay video;
    video.resize(1920, 1080);
    for (int i = 0; i <= 200; i += 10) {
        int slot = video.advance(1, i);
        assert(slot >= 0);
        video.captured(slot, i);
        assert(video.display(i) == (i < 200 ? -1 : 0));
    }
    video.advance(2, 210);
    assert(video.display(210) < 0);
    video.resize(0, 0);
    assert(video.advance(1, 0) < 0);
    video.resize(16384, 16384);
    assert(video.advance(1, 0) < 0);

    std::mt19937 random(42);
    for (unsigned width : {640, 1920, 3840, 7680}) {
        video.resize(width, width * 9 / 16);
        std::array<Tick, 64> captured{};
        std::array<uint64_t, 64> epochs{};
        uint64_t epoch = 1;
        Tick time = 0;
        for (int i = 0; i < 25000; ++i) {
            time += 1 + random() % 50;
            if (random() % 101 == 0)
                ++epoch;
            auto ticket = random() % 53 ? epoch : 0;
            int next = video.advance(ticket, time);
            if (next >= 0 && random() % 15) {
                captured[next] = time;
                epochs[next] = ticket;
                video.captured(next, time);
            }
            int output = video.display(time);
            if (output >= 0) {
                assert(ticket && epochs[output] == ticket);
                assert(time - captured[output] >= delay);
            }
        }
    }
    std::cout << "PASS: focus, lock, stale detector, audio and 100000 video steps\n";
}
