#include <obs-module.h>
#include <graphics/vec4.h>
#include "detector.hpp"
#include <memory>
#include <mutex>
#include <thread>

OBS_DECLARE_MODULE()

namespace
{
using namespace sl;
Gate gate;
std::mutex lifecycle;
size_t users = 0;
std::atomic<bool> stop{true};
std::thread worker;

void halt()
{
    stop.store(true);
    if (worker.joinable())
        worker.join();
    gate.report(Focus::unknown, now());
}

struct Watch {
    Watch()
    {
        std::lock_guard<std::mutex> guard(lifecycle);
        if (!users) {
            stop.store(false);
            worker = std::thread([] {
                try {
                    monitor(gate, stop);
                } catch (...) {
                }
                gate.report(Focus::unknown, now());
            });
        }
        ++users;
    }
    ~Watch()
    {
        std::lock_guard<std::mutex> guard(lifecycle);
        if (!--users)
            halt();
    }
};

void panic(void *, obs_hotkey_id, obs_hotkey_t *, bool pressed)
{
    if (pressed)
        gate.lock();
}

void resume(void *, obs_hotkey_id, obs_hotkey_t *, bool pressed)
{
    if (pressed)
        gate.release();
}

void controls(obs_source_t *context)
{
    obs_hotkey_register_source(context, "secretlive.lock", "SecretLive: Cut all protected sources", panic,
                               nullptr);
    obs_hotkey_register_source(context, "secretlive.auto", "SecretLive: Return to automatic mode", resume,
                               nullptr);
}

bool refresh(obs_properties_t *props, obs_property_t *, void *)
{
    obs_property_set_description(obs_properties_get(props, "status"), gate.status(now()));
    return true;
}

obs_properties_t *properties(void *)
{
    auto *p = obs_properties_create();
    obs_properties_add_text(p, "help",
                            "Protects this source only. Use both filters for picture and sound. "
                            "Delay 200 ms. Controls below apply to all SecretLive filters.",
                            OBS_TEXT_INFO);
    obs_properties_add_text(p, "status", gate.status(now()), OBS_TEXT_INFO);
    obs_properties_add_button(p, "refresh", "Check current status", refresh);
    obs_properties_add_button(p, "lock", "Cut all protected sources",
                              [](obs_properties_t *p, obs_property_t *b, void *data) {
                                  gate.lock();
                                  return refresh(p, b, data);
                              });
    obs_properties_add_button(p, "auto", "Return to automatic mode",
                              [](obs_properties_t *p, obs_property_t *b, void *data) {
                                  gate.release();
                                  return refresh(p, b, data);
                              });
    return p;
}

struct Sound {
    Watch watch;
    const size_t channels;
    const uint32_t rate;
    AudioDelay buffer;
    Sound()
        : channels(audio_output_get_channels(obs_get_audio())),
          rate(audio_output_get_sample_rate(obs_get_audio())), buffer(rate, channels)
    {
    }
};

obs_audio_data *filterAudio(void *data, obs_audio_data *audio)
{
    auto &s = *static_cast<Sound *>(data);
    auto *output = obs_get_audio();
    const size_t count = audio_output_get_channels(output);
    float *planes[MAX_AV_PLANES]{};
    for (size_t i = 0; i < count && i < MAX_AV_PLANES; ++i)
        planes[i] = reinterpret_cast<float *>(audio->data[i]);

    if (s.channels != count || !count || count > MAX_AV_PLANES ||
        audio_output_get_sample_rate(output) != s.rate) {
        for (auto *p : planes)
            if (p)
                std::fill_n(p, audio->frames, 0.f);
        return audio;
    }
    auto time = now();
    auto ticket = gate.ticket(time);
    s.buffer.run(planes, audio->frames, ticket, time);
    if (ticket != gate.ticket(now()))
        s.buffer.silence(planes, audio->frames);
    return audio;
}

struct Picture {
    Watch watch;
    obs_source_t *context;
    VideoDelay queue;
    std::array<gs_texrender_t *, 64> pool{};
    uint32_t width = 0, height = 0;
    bool rendered = false;
    uint64_t epoch = 0;

    explicit Picture(obs_source_t *source) : context(source) {}
    ~Picture()
    {
        obs_enter_graphics();
        clear();
        obs_leave_graphics();
    }
    void clear()
    {
        for (auto &item : pool) {
            if (item)
                gs_texrender_destroy(item);
            item = nullptr;
        }
    }

    bool capture(int slot, obs_source_t *target, obs_source_t *parent)
    {
        auto &surface = pool[slot];
        if (!surface)
            surface = gs_texrender_create(GS_RGBA, GS_ZS_NONE);
        if (!surface)
            return false;
        gs_texrender_reset(surface);
        if (!gs_texrender_begin(surface, width, height))
            return false;
        vec4 transparent;
        vec4_zero(&transparent);
        gs_clear(GS_CLEAR_COLOR, &transparent, 0.f, 0);
        gs_ortho(0.f, float(width), 0.f, float(height), -100.f, 100.f);
        gs_blend_state_push();
        gs_blend_function(GS_BLEND_ONE, GS_BLEND_ZERO);
        auto flags = obs_source_get_output_flags(target);
        if (parent == target && !(flags & (OBS_SOURCE_CUSTOM_DRAW | OBS_SOURCE_ASYNC)))
            obs_source_default_render(target);
        else
            obs_source_video_render(target);
        gs_blend_state_pop();
        gs_texrender_end(surface);
        return gs_texrender_get_texture(surface) != nullptr;
    }

    void cover() const
    {
        auto *solid = obs_get_base_effect(OBS_EFFECT_SOLID);
        vec4 black;
        vec4_set(&black, 0, 0, 0, 1);
        gs_effect_set_vec4(gs_effect_get_param_by_name(solid, "color"), &black);
        while (gs_effect_loop(solid, "Solid"))
            gs_draw_sprite(nullptr, 0, width, height);
    }

    void render()
    {
        auto *target = obs_filter_get_target(context);
        auto *parent = obs_filter_get_parent(context);
        if (!target || !parent)
            return;
        uint32_t w = obs_source_get_base_width(target), h = obs_source_get_base_height(target);
        if (width != w || height != h) {
            clear();
            width = w;
            height = h;
            queue.resize(w, h);
            rendered = false;
        }
        if (!w || !h)
            return;
        auto time = now();
        auto ticket = gate.ticket(time);
        if (!rendered || ticket != epoch) {
            epoch = ticket;
            rendered = true;
            int next = queue.advance(ticket, time);
            if (next != VideoDelay::none && capture(next, target, parent))
                queue.captured(next, now());
        }
        int slot = queue.display(time);
        if (!ticket || ticket != gate.ticket(now()) || slot == VideoDelay::none)
            return cover();
        auto *tex = gs_texrender_get_texture(pool[slot]);
        if (!tex)
            return cover();
        auto *effect = obs_get_base_effect(OBS_EFFECT_DEFAULT);
        const bool srgb = gs_framebuffer_srgb_enabled();
        gs_enable_framebuffer_srgb(true);
        gs_effect_set_texture_srgb(gs_effect_get_param_by_name(effect, "image"), tex);
        while (gs_effect_loop(effect, "Draw"))
            gs_draw_sprite(tex, 0, w, h);
        gs_enable_framebuffer_srgb(srgb);
    }
};

obs_source_info picture{}, sound{};
} // namespace

bool obs_module_load()
{
    picture.id = "secretlive_video";
    picture.type = OBS_SOURCE_TYPE_FILTER;
    picture.output_flags = OBS_SOURCE_VIDEO;
    picture.get_name = [](void *) { return "SecretLive - Video"; };
    picture.create = [](obs_data_t *, obs_source_t *context) -> void * {
        try {
            auto item = std::make_unique<Picture>(context);
            controls(context);
            return item.release();
        } catch (...) {
            return nullptr;
        }
    };
    picture.destroy = [](void *data) { delete static_cast<Picture *>(data); };
    picture.get_properties = properties;
    picture.video_tick = [](void *data, float) { static_cast<Picture *>(data)->rendered = false; };
    picture.video_render = [](void *data, gs_effect_t *) { static_cast<Picture *>(data)->render(); };

    sound.id = "secretlive_audio";
    sound.type = OBS_SOURCE_TYPE_FILTER;
    sound.output_flags = OBS_SOURCE_AUDIO;
    sound.get_name = [](void *) { return "SecretLive - Audio"; };
    sound.create = [](obs_data_t *, obs_source_t *context) -> void * {
        try {
            auto item = std::make_unique<Sound>();
            controls(context);
            return item.release();
        } catch (...) {
            return nullptr;
        }
    };
    sound.destroy = [](void *data) { delete static_cast<Sound *>(data); };
    sound.get_properties = properties;
    sound.filter_audio = filterAudio;
    obs_register_source(&picture);
    obs_register_source(&sound);
    return true;
}

void obs_module_unload()
{
    std::lock_guard<std::mutex> guard(lifecycle);
    halt();
}

const char *obs_module_description()
{
    return "SecretLive: hide selected video and silence selected audio during password entry.";
}
