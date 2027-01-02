// Starkade's streaming core: moonlight-common-c behind the small interface in starkade_stream.h.
// GPL-3.0, like the library it is built with.
#include "starkade_stream.h"
#include "moonlight-common-c/src/Limelight.h"
#include <stdlib.h>
#include <string.h>

static sk_stream_events ev; // moonlight-common-c holds one connection per process

static const char *stage_name(int s) {
    switch (s) {
    case STAGE_NAME_RESOLUTION: return "resolving the PC";
    case STAGE_AUDIO_STREAM_INIT: return "setting up audio";
    case STAGE_RTSP_HANDSHAKE: return "negotiating the stream";
    case STAGE_CONTROL_STREAM_INIT: case STAGE_CONTROL_STREAM_START: return "connecting control";
    case STAGE_VIDEO_STREAM_INIT: case STAGE_VIDEO_STREAM_START: return "starting video";
    case STAGE_AUDIO_STREAM_START: return "starting audio";
    case STAGE_INPUT_STREAM_INIT: case STAGE_INPUT_STREAM_START: return "starting input";
    default: return LiGetStageName(s);
    }
}

static void on_stage(int s) { ev.stage(stage_name(s)); }
static void on_failed(int s, int code) { ev.failed(stage_name(s), code); }
static void on_rumble(unsigned short pad, unsigned short low, unsigned short high) { ev.rumble(pad, low, high); }
static void on_motion(uint16_t pad, uint8_t type, uint16_t rate) { ev.motion_wanted(pad, type, rate); }

static void on_terminated(int code) {
    sk_end r;
    switch (code) {
    case ML_ERROR_GRACEFUL_TERMINATION: r = SK_END_NORMAL; break;
    case ML_ERROR_NO_VIDEO_TRAFFIC: r = SK_END_NO_VIDEO_TRAFFIC; break;
    case ML_ERROR_NO_VIDEO_FRAME: r = SK_END_NO_VIDEO_FRAME; break;
    case ML_ERROR_UNEXPECTED_EARLY_TERMINATION: r = SK_END_EARLY; break;
    case ML_ERROR_PROTECTED_CONTENT: r = SK_END_PROTECTED; break;
    case ML_ERROR_FRAME_CONVERSION: r = SK_END_FRAME_CONVERSION; break;
    default: r = code == -1 || code > 0 ? SK_END_CONNECTION_LOST : SK_END_OTHER; // a socket error, or control timing out
    }
    ev.ended(r, code);
}

static void on_hdr(bool on) {
    SS_HDR_METADATA m;
    ev.hdr(on, on && LiGetHdrMetadata(&m) ? (const uint16_t *)&m : NULL);
}

static int video_setup(int format, int width, int height, int rate, void *context, int flags) {
    ev.video_format((format & VIDEO_FORMAT_MASK_H265) != 0, (format & VIDEO_FORMAT_MASK_10BIT) != 0);
    return 0;
}

static int video_frame(PDECODE_UNIT du) {
    uint8_t *data = malloc(du->fullLength), *p = data;
    if (!data) return DR_NEED_IDR;
    for (PLENTRY e = du->bufferList; e; e = e->next) { memcpy(p, e->data, e->length); p += e->length; }
    ev.frame(data, (int)(p - data), du->frameNumber, du->frameType == FRAME_TYPE_IDR, du->receiveTimeUs, du->rtpTimestamp);
    return DR_OK;
}

static int audio_setup(int configuration, const POPUS_MULTISTREAM_CONFIGURATION c, void *context, int flags) {
    return ev.audio_format(c->sampleRate, c->channelCount, c->streams, c->coupledStreams, c->samplesPerFrame, c->mapping) ? 0 : -1;
}
static void audio_play(char *data, int length) { ev.audio((const uint8_t *)data, length); }

static int start(const sk_stream_config *c, const sk_stream_events *events) {
    ev = *events;
    SERVER_INFORMATION server;
    LiInitializeServerInformation(&server);
    server.address = c->host; server.serverInfoAppVersion = c->app_version; server.serverInfoGfeVersion = "";
    server.rtspSessionUrl = c->rtsp_url; server.serverCodecModeSupport = c->server_codecs;

    STREAM_CONFIGURATION s;
    LiInitializeStreamConfiguration(&s);
    s.width = c->width; s.height = c->height & ~1; s.fps = c->fps;
    s.bitrate = c->bitrate_kbps < 150000 ? c->bitrate_kbps : 150000;
    s.packetSize = 1392; // moonlight caps it at 1024 when the PC is remote
    s.streamingRemotely = STREAM_CFG_AUTO;
    s.audioConfiguration = MAKE_AUDIO_CONFIGURATION(c->channels, c->channels == 8 ? 0x63F : c->channels == 6 ? 0x3F : 0x3);
    // 10-bit only when HDR was asked for and both sides can (the encoder's color space follows).
    bool ten_bit = c->hevc && c->hdr && (c->server_codecs & SCM_HEVC_MAIN10);
    s.supportedVideoFormats = VIDEO_FORMAT_H264 | (c->hevc ? VIDEO_FORMAT_H265 : 0) | (ten_bit ? VIDEO_FORMAT_H265_MAIN10 : 0);
    s.clientRefreshRateX100 = c->refresh_x100;
    s.colorSpace = ten_bit ? COLORSPACE_REC_2020 : COLORSPACE_REC_709;
    s.colorRange = COLOR_RANGE_LIMITED;
    s.encryptionFlags = ENCFLG_ALL;
    // Input is encrypted with the launch request's key; the IV is its key id, big-endian, then zeros.
    memcpy(s.remoteInputAesKey, c->key, 16);
    for (int i = 0; i < 4; i++) s.remoteInputAesIv[i] = (char)((uint32_t)c->key_id >> (24 - 8 * i));

    CONNECTION_LISTENER_CALLBACKS l;
    LiInitializeConnectionCallbacks(&l);
    l.stageStarting = on_stage; l.stageFailed = on_failed; l.connectionTerminated = on_terminated;
    l.rumble = on_rumble; l.setHdrMode = on_hdr; l.setMotionEventState = on_motion;
    DECODER_RENDERER_CALLBACKS v;
    LiInitializeVideoCallbacks(&v);
    v.setup = video_setup; v.submitDecodeUnit = video_frame; v.capabilities = CAPABILITY_DIRECT_SUBMIT; // the app queues its own decoding
    AUDIO_RENDERER_CALLBACKS a;
    LiInitializeAudioCallbacks(&a);
    a.init = audio_setup; a.decodeAndPlaySample = audio_play; a.capabilities = CAPABILITY_DIRECT_SUBMIT;
    return LiStartConnection(&server, &s, &l, &v, &a, NULL, 0, NULL, 0);
}

static bool round_trip(uint32_t *ms, uint32_t *variance) { return LiGetEstimatedRttInfo(ms, variance); }
static void mouse_move(int16_t dx, int16_t dy) { LiSendMouseMoveEvent(dx, dy); }
static void mouse_position(int16_t x, int16_t y, int16_t w, int16_t h) { LiSendMousePositionEvent(x, y, w, h); }
static void mouse_left(bool down) { LiSendMouseButtonEvent(down ? BUTTON_ACTION_PRESS : BUTTON_ACTION_RELEASE, BUTTON_LEFT); }
static void pad_arrived(uint8_t pad, uint16_t mask, uint8_t type, uint32_t buttons, bool rumble, bool motion) {
    LiSendControllerArrivalEvent(pad, mask, type, buttons,
                                 LI_CCAP_ANALOG_TRIGGERS | (rumble ? LI_CCAP_RUMBLE : 0) | (motion ? LI_CCAP_ACCEL | LI_CCAP_GYRO : 0));
}
static void pad_state(uint8_t pad, uint16_t mask, uint32_t buttons, uint8_t lt, uint8_t rt, int16_t lx, int16_t ly, int16_t rx, int16_t ry) {
    LiSendMultiControllerEvent(pad, mask, (int)buttons, lt, rt, lx, ly, rx, ry);
}
static void pad_motion(uint8_t pad, uint8_t sensor, float x, float y, float z) { LiSendControllerMotionEvent(pad, sensor, x, y, z); }
// The high bit marks a virtual-key code, as Moonlight's own apps send it.
static void key(uint8_t windows_key, bool down) { LiSendKeyboardEvent((short)(0x8000 | windows_key), down ? KEY_ACTION_DOWN : KEY_ACTION_UP, 0); }

__attribute__((visibility("default"))) const sk_stream_api *starkade_stream(void) {
    static const sk_stream_api api = {
        SK_STREAM_VERSION, start, LiInterruptConnection, LiStopConnection, LiGetMicroseconds, round_trip, LiRequestIdrFrame,
        mouse_move, mouse_position, mouse_left, pad_arrived, pad_state, pad_motion, key,
    };
    return &api;
}
