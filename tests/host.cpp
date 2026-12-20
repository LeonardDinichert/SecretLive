// A deterministic test double for the OBS functions used by the plugin.
// Calls the real registered filter callbacks. No desktop or devices accessed.
#ifdef LOAD_BUNDLE
#include <obs-module.h>
#include <graphics/vec4.h>
#include <ApplicationServices/ApplicationServices.h>
#include <dlfcn.h>
#include <array>
#include <chrono>
#include <thread>
#else
#define SECRETLIVE_TEST_CLOCK
#include "../src/plugin.cpp"
#endif
#include <cassert>
#include <cmath>
#include <fstream>
#include <iostream>
#include <string>

#ifndef LOAD_BUNDLE
namespace sl
{
Tick clock_ms = 0;
Tick now() noexcept
{
    return clock_ms;
}
void monitor(Gate &, const std::atomic<bool> &stopFlag)
{
    while (!stopFlag.load())
        std::this_thread::yield();
}
} // namespace sl

#endif
struct gs_texture {
    unsigned char level;
};
struct gs_texture_render {
    gs_texture tex;
};
static gs_texrender_t *current;
static unsigned char input, output;
static obs_source_info v, a;
static int resources;
void obs_register_source_s(const obs_source_info *i, size_t size)
{
    assert(size == sizeof(*i));
    (i->filter_audio ? a : v) = *i;
}
obs_hotkey_id obs_hotkey_register_source(obs_source_t *, const char *, const char *, obs_hotkey_func,
                                         void *)
{
    return 1;
}
audio_t *obs_get_audio()
{
    return nullptr;
}
size_t audio_output_get_channels(const audio_t *)
{
    return 2;
}
uint32_t audio_output_get_sample_rate(const audio_t *)
{
    return 48000;
}
obs_properties_t *obs_properties_create()
{
    return nullptr;
}
obs_property_t *obs_properties_get(obs_properties_t *, const char *)
{
    return nullptr;
}
obs_property_t *obs_properties_add_text(obs_properties_t *, const char *, const char *, obs_text_type)
{
    return nullptr;
}
obs_property_t *obs_properties_add_button(obs_properties_t *, const char *, const char *,
                                          obs_property_clicked_t)
{
    return nullptr;
}
void obs_property_set_description(obs_property_t *, const char *)
{
}
void obs_enter_graphics()
{
}
void obs_leave_graphics()
{
}
obs_source_t *obs_filter_get_target(const obs_source_t *s)
{
    return const_cast<obs_source_t *>(s);
}
obs_source_t *obs_filter_get_parent(const obs_source_t *s)
{
    return obs_filter_get_target(s);
}
uint32_t obs_source_get_base_width(obs_source_t *)
{
    return 160;
}
uint32_t obs_source_get_base_height(obs_source_t *)
{
    return 90;
}
uint32_t obs_source_get_output_flags(const obs_source_t *)
{
    return OBS_SOURCE_ASYNC_VIDEO;
}
void obs_source_default_render(obs_source_t *)
{
    current->tex.level = input;
}
void obs_source_video_render(obs_source_t *s)
{
    obs_source_default_render(s);
}
gs_texrender_t *gs_texrender_create(gs_color_format, gs_zstencil_format)
{
    ++resources;
    return new gs_texture_render{};
}
void gs_texrender_destroy(gs_texrender_t *t)
{
    --resources;
    delete t;
}
bool gs_texrender_begin(gs_texrender_t *t, uint32_t, uint32_t)
{
    current = t;
    return true;
}
void gs_texrender_reset(gs_texrender_t *)
{
}
void gs_texrender_end(gs_texrender_t *)
{
    current = nullptr;
}
gs_texture_t *gs_texrender_get_texture(const gs_texrender_t *t)
{
    return const_cast<gs_texture_t *>(&t->tex);
}
void gs_blend_state_pop()
{
}
void gs_blend_state_push()
{
}
void gs_blend_function(gs_blend_type, gs_blend_type)
{
}
void gs_clear(uint32_t, const vec4 *, float, uint8_t)
{
}
void gs_ortho(float, float, float, float, float, float)
{
}
gs_effect_t *obs_get_base_effect(obs_base_effect)
{
    return nullptr;
}
gs_eparam_t *gs_effect_get_param_by_name(const gs_effect_t *, const char *)
{
    return nullptr;
}
void gs_effect_set_texture_srgb(gs_eparam_t *, gs_texture_t *)
{
}
void gs_effect_set_vec4(gs_eparam_t *, const vec4 *color)
{
    assert(color->x == 0 && color->w == 1);
}
bool gs_framebuffer_srgb_enabled()
{
    return true;
}
void gs_enable_framebuffer_srgb(bool)
{
}
bool gs_effect_loop(gs_effect_t *, const char *)
{
    static bool active;
    return active = !active;
}
void gs_draw_sprite(gs_texture_t *tex, uint32_t, uint32_t, uint32_t)
{
    output = tex ? tex->level : 0;
}

#ifdef LOAD_BUNDLE
int main(int argc, char **argv)
{
    assert(argc == 2);
    void *bundle = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
    if (!bundle) {
        std::cerr << dlerror() << std::endl;
        return 1;
    }
    auto load = reinterpret_cast<bool (*)()>(dlsym(bundle, "obs_module_load"));
    auto unload = reinterpret_cast<void (*)()>(dlsym(bundle, "obs_module_unload"));
    assert(load && unload && load());
    assert(a.filter_audio && v.video_render);
    if (!AXIsProcessTrusted()) {
        auto *source = reinterpret_cast<obs_source_t *>(&v);
        void *camera = v.create(nullptr, source);
        void *mic = a.create(nullptr, source);
        assert(camera && mic);
        for (int i = 0; i < 60; ++i) {
            input = output = 255;
            v.video_tick(camera, .02f);
            v.video_render(camera, nullptr);
            assert(!output);
            float samples[480]{1.f};
            obs_audio_data block{};
            block.frames = 480;
            block.data[0] = reinterpret_cast<uint8_t *>(samples);
            a.filter_audio(mic, &block);
            assert(!samples[0]);
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
        v.destroy(camera);
        a.destroy(mic);
        std::cout << "PASS: macOS Accessibility denied, both outputs cut for 60 probes\n";
    }
    unload();
    dlclose(bundle);
    std::cout << "PASS: macOS plugin loaded, both filters registered and unloaded with test host\n";
}
#else
int main(int argc, char **argv)
{
    assert(argc == 3);
    const std::string mode = argv[1];
    const bool video = mode != "audio", audio = mode != "video";
    std::ofstream pixels(std::string(argv[2]) + ".gray", std::ios::binary);
    std::ofstream samples(std::string(argv[2]) + ".pcm", std::ios::binary);
    assert(obs_module_load());
    auto *source = reinterpret_cast<obs_source_t *>(&v);
    void *camera = video ? v.create(nullptr, source) : nullptr;
    void *mic = audio ? a.create(nullptr, source) : nullptr;
    assert((!video || camera) && (!audio || mic));
    for (int t = 0; t < 6000; t += 10) {
        sl::clock_ms = t;
        // Simulated detector takes 120 ms to notice focus. The first sensitive
        // picture and sound arrive at exactly 2 s. Then simulate a lost probe.
        if (t < 4350 || t >= 4700)
            gate.report(t >= 2120 && t < 2700 ? Focus::password : Focus::ordinary, t);
        const bool secret = t >= 2000 && t < 2700;
        if (t % 20 == 0) {
            input = secret ? 255 : 90;
            output = input;
            if (video) {
                v.video_tick(camera, .02f);
                v.video_render(camera, nullptr);
                auto first = output;
                v.video_render(camera, nullptr);
                assert(output == first);
                assert(output != 255);
            }
            std::array<unsigned char, 160 * 90> frame;
            frame.fill(output);
            pixels.write(reinterpret_cast<const char *>(frame.data()), frame.size());
        }
        float left[480], right[480];
        for (int i = 0; i < 480; ++i)
            left[i] = right[i] = float((secret ? .8 : .2) * std::sin(i * 6.28318530718 / 48));
        obs_audio_data packet{};
        packet.frames = 480;
        packet.data[0] = reinterpret_cast<uint8_t *>(left);
        packet.data[1] = reinterpret_cast<uint8_t *>(right);
        if (audio) {
            assert(a.filter_audio(mic, &packet) == &packet);
            for (int i = 0; i < 480; ++i)
                assert(left[i] == right[i] && std::abs(left[i]) < .3);
        }
        samples.write(reinterpret_cast<const char *>(left), sizeof(left));
    }
    if (video)
        v.destroy(camera);
    if (audio)
        a.destroy(mic);
    obs_module_unload();
    assert(!resources && pixels && samples);
    std::cout << "PASS: " << mode << " callbacks and teardown\n";
}

#endif
