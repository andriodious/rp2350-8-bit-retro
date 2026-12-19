// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdatomic.h>

// Only the emulator core changes these. Reuse the audio core's existing
// turbo drain and fade, without changing the user's mute or gain settings.
extern atomic_bool turbo_audio;
static bool accelerated;
static uint32_t mute_start_us, mute_duration_us;
static inline void plugin_audio_request(uint16_t ms,uint32_t now){
    mute_start_us=now;
    mute_duration_us=(uint32_t)ms*1000u;
    atomic_store(&turbo_audio,accelerated || mute_duration_us!=0);
}
static inline void plugin_audio_poll(bool running,uint32_t now){
    if(mute_duration_us && (!running || (uint32_t)(now-mute_start_us)>=mute_duration_us))
        plugin_audio_request(0,now);
}
static inline void plugin_audio_turbo(bool on){
    accelerated=on;
    atomic_store(&turbo_audio,on || mute_duration_us!=0);
}
