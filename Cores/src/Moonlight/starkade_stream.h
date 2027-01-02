// The whole interface between Starkade and its streaming core (Moonlight.framework, loaded with dlopen when a stream
// starts). Plain C values only: nothing of moonlight-common-c's own types or functions shows through.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define SK_STREAM_VERSION 2

typedef enum { // why a live stream ended; anything else is the PC's own code
    SK_END_NORMAL = 0, SK_END_NO_VIDEO_TRAFFIC, SK_END_NO_VIDEO_FRAME, SK_END_EARLY, SK_END_PROTECTED, SK_END_FRAME_CONVERSION,
    SK_END_CONNECTION_LOST, SK_END_OTHER,
} sk_end;

typedef struct {
    const char *host, *app_version, *rtsp_url;
    int server_codecs, width, height, fps, refresh_x100, bitrate_kbps, channels;
    bool hevc, hdr;
    uint8_t key[16];
    int32_t key_id;
} sk_stream_config;

// Called on the core's threads. There is one stream at a time, so none carries a context.
typedef struct {
    void (*stage)(const char *name);
    void (*failed)(const char *stage, int code);
    void (*ended)(sk_end reason, int code);
    void (*video_format)(bool hevc, bool ten_bit);
    // One whole frame, Annex B. `data` is the receiver's to free(). `received_us` is on now_us's clock.
    void (*frame)(uint8_t *data, int length, int number, bool keyframe, uint64_t received_us, uint32_t rtp_time);
    bool (*audio_format)(int rate, int channels, int streams, int coupled, int samples, const uint8_t mapping[8]);
    void (*audio)(const uint8_t *packet, int length); // one Opus packet; NULL for a lost one
    void (*hdr)(bool on, const uint16_t *metadata); // 13 values, or NULL
    void (*rumble)(uint16_t pad, uint16_t low, uint16_t high);
    void (*motion_wanted)(uint16_t pad, uint8_t sensor, uint16_t rate);
} sk_stream_events;

typedef struct {
    int version;
    int (*start)(const sk_stream_config *config, const sk_stream_events *events); // blocks while connecting; 0 is connected
    void (*interrupt)(void); // makes a start in progress give up; safe at any time
    void (*stop)(void);      // after a successful start; not from a callback
    uint64_t (*now_us)(void);
    bool (*round_trip)(uint32_t *ms, uint32_t *variance);
    void (*request_keyframe)(void);
    void (*mouse_move)(int16_t dx, int16_t dy);
    void (*mouse_position)(int16_t x, int16_t y, int16_t width, int16_t height);
    void (*mouse_left)(bool down);
    void (*pad_arrived)(uint8_t pad, uint16_t mask, uint8_t type, uint32_t buttons, bool rumble, bool motion);
    void (*pad_state)(uint8_t pad, uint16_t mask, uint32_t buttons, uint8_t left_trigger, uint8_t right_trigger,
                      int16_t left_x, int16_t left_y, int16_t right_x, int16_t right_y);
    void (*pad_motion)(uint8_t pad, uint8_t sensor, float x, float y, float z);
    void (*key)(uint8_t windows_key, bool down); // a Windows virtual-key code
} sk_stream_api;

// The framework's only exported symbol.
const sk_stream_api *starkade_stream(void);
typedef const sk_stream_api *(*sk_stream_entry)(void);
