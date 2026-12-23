/*
 * MT5880 (Hisense LED42L288) audio HAL for Android 4.4 (AUDIO_DEVICE_API_VERSION_2_0)
 *
 * The stock MT5396 HAL is a tinyalsa HAL for an external MTK codec plus voice
 * modem PCMs. On MT5880 the ALSA card ("mtk", card 0) is snd-mtk.ko, a virtual
 * PCM bridged to mtk_mod's AUD agent:
 *   /dev/snd/pcmC0D0p  playback, 48 kHz stereo S16_LE, 1024 x 4 periods
 *   /dev/snd/pcmC0D0c  capture,  48 kHz stereo S16_LE, 1056 x 2 periods
 * The card only exposes OSS-style controls (Master/Synth/Line/Mic/CD Volume),
 * no DL1/DL2/HF/HS/MUX controls, so routing is a no-op here and volume is left
 * to AudioFlinger's software mixer.
 */

#define LOG_TAG "audio_hw_mt5880"
/* #define LOG_NDEBUG 0 */

#include <errno.h>
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/time.h>
#include <sys/system_properties.h>

#include <cutils/log.h>
#include <cutils/bitops.h>
#include <hardware/hardware.h>
#include <hardware/audio.h>
#include <system/audio.h>
#include <tinyalsa/asoundlib.h>

#define PCM_CARD        0
#define PCM_DEVICE_OUT  0
#define PCM_DEVICE_IN   0

#define OUT_SAMPLING_RATE 48000
#define IN_SAMPLING_RATE  48000
#define OUT_PERIOD_SIZE   1024
#define OUT_PERIOD_COUNT  4
#define IN_PERIOD_SIZE    1056
#define IN_PERIOD_COUNT   2

static const struct pcm_config pcm_config_out = {
    .channels = 2,
    .rate = OUT_SAMPLING_RATE,
    .period_size = OUT_PERIOD_SIZE,
    .period_count = OUT_PERIOD_COUNT,
    .format = PCM_FORMAT_S16_LE,
    .start_threshold = 0,
    .stop_threshold = 0,
    .silence_threshold = 0,
    .avail_min = 0,
};

static const struct pcm_config pcm_config_in = {
    .channels = 2,
    .rate = IN_SAMPLING_RATE,
    .period_size = IN_PERIOD_SIZE,
    .period_count = IN_PERIOD_COUNT,
    .format = PCM_FORMAT_S16_LE,
    .start_threshold = 0,
    .stop_threshold = 0,
    .silence_threshold = 0,
    .avail_min = 0,
};

struct audio_device {
    struct audio_hw_device hw_device;

    pthread_mutex_t lock;
    audio_devices_t out_device;
    audio_devices_t in_device;
    int mic_mute;
    bool screen_off;
};

struct stream_out {
    struct audio_stream_out stream;

    pthread_mutex_t lock;
    struct audio_device *dev;
    struct pcm *pcm;
    struct pcm_config pcm_config;
    bool standby;
    uint64_t written;
    audio_devices_t device;
};

struct stream_in {
    struct audio_stream_in stream;

    pthread_mutex_t lock;
    struct audio_device *dev;
    struct pcm *pcm;
    struct pcm_config pcm_config;
    bool standby;
    audio_channel_mask_t channel_mask;
    uint32_t channels;
    audio_devices_t device;
    int16_t *tmp_buf;
    size_t tmp_buf_bytes;
};

/* Minimal "key=value;key=value" parser, avoids a libcutils dependency. */
static bool get_kv(const char *kv_pairs, const char *key, char *out, size_t out_sz)
{
    size_t key_len;

    if (!kv_pairs || !key || !out || out_sz == 0)
        return false;
    key_len = strlen(key);

    const char *p = kv_pairs;
    while (*p) {
        const char *end = strchr(p, ';');
        size_t len = end ? (size_t)(end - p) : strlen(p);

        if (len > key_len && strncmp(p, key, key_len) == 0 && p[key_len] == '=') {
            size_t vlen = len - key_len - 1;
            if (vlen >= out_sz)
                vlen = out_sz - 1;
            memcpy(out, p + key_len + 1, vlen);
            out[vlen] = '\0';
            return true;
        }
        if (!end)
            break;
        p = end + 1;
    }
    return false;
}

/*
 * NOTE: when multiple mutexes have to be acquired, always take the
 * audio_device mutex first, followed by the stream_out/stream_in mutex.
 */

/* ---------------------------------------------------------------------- */
/* Output stream                                                          */
/* ---------------------------------------------------------------------- */

static uint32_t out_get_sample_rate(const struct audio_stream *stream)
{
    return pcm_config_out.rate;
}

static int out_set_sample_rate(struct audio_stream *stream, uint32_t rate)
{
    return -ENOSYS;
}

static size_t out_get_buffer_size(const struct audio_stream *stream)
{
    return pcm_config_out.period_size * audio_stream_frame_size(stream);
}

static audio_channel_mask_t out_get_channels(const struct audio_stream *stream)
{
    return AUDIO_CHANNEL_OUT_STEREO;
}

static audio_format_t out_get_format(const struct audio_stream *stream)
{
    return AUDIO_FORMAT_PCM_16_BIT;
}

static int out_set_format(struct audio_stream *stream, audio_format_t format)
{
    return -ENOSYS;
}

static audio_devices_t out_get_device(const struct audio_stream *stream)
{
    const struct stream_out *out = (const struct stream_out *)stream;
    return out->device;
}

static int out_set_device(struct audio_stream *stream, audio_devices_t device)
{
    struct stream_out *out = (struct stream_out *)stream;
    out->device = device;
    return 0;
}

static void do_out_standby(struct stream_out *out)
{
    if (!out->standby) {
        if (out->pcm) {
            pcm_close(out->pcm);
            out->pcm = NULL;
        }
        out->standby = true;
    }
}

static int out_standby(struct audio_stream *stream)
{
    struct stream_out *out = (struct stream_out *)stream;

    pthread_mutex_lock(&out->dev->lock);
    pthread_mutex_lock(&out->lock);
    do_out_standby(out);
    pthread_mutex_unlock(&out->lock);
    pthread_mutex_unlock(&out->dev->lock);
    return 0;
}

static int out_dump(const struct audio_stream *stream, int fd)
{
    return 0;
}

static int out_set_parameters(struct audio_stream *stream, const char *kv_pairs)
{
    struct stream_out *out = (struct stream_out *)stream;
    struct audio_device *adev = out->dev;
    char value[32];

    if (get_kv(kv_pairs, AUDIO_PARAMETER_STREAM_ROUTING, value, sizeof(value))) {
        audio_devices_t device = (audio_devices_t)atoi(value);
        pthread_mutex_lock(&adev->lock);
        if (device != 0 && device != adev->out_device) {
            adev->out_device = device;
            out->device = device;
        }
        pthread_mutex_unlock(&adev->lock);
    }
    return 0;
}

static char *out_get_parameters(const struct audio_stream *stream, const char *keys)
{
    return strdup("");
}

static uint32_t out_get_latency(const struct audio_stream_out *stream)
{
    return (pcm_config_out.period_size * pcm_config_out.period_count * 1000) /
           pcm_config_out.rate;
}

static int out_set_volume(struct audio_stream_out *stream, float left, float right)
{
    return -ENOSYS;
}

/* snd-mtk delegates the mix and capture FIFOs to the vendor audio DSP.
 * A registered PCM node alone does not mean the DSP is running. */
static bool dsp_ready(void)
{
    char state[PROP_VALUE_MAX];
    return __system_property_get("sys.mt5880.dtv", state) > 0 &&
           !strcmp(state, "ready");
}

static int start_output_stream(struct stream_out *out)
{

    out->pcm_config = pcm_config_out;
    out->pcm = pcm_open(PCM_CARD, PCM_DEVICE_OUT, PCM_OUT, &out->pcm_config);
    if (!out->pcm || !pcm_is_ready(out->pcm)) {
        ALOGE("pcm_open(out) failed: %s", out->pcm ? pcm_get_error(out->pcm) : "null");
        if (out->pcm) {
            pcm_close(out->pcm);
            out->pcm = NULL;
        }
        return -ENODEV;
    }
    /* Prime one period with silence. The next period reaches the two-period
     * start threshold without exposing old samples when resuming playback. */
    static const int16_t silence[OUT_PERIOD_SIZE * 2] = {0};
    if (pcm_write(out->pcm, silence, sizeof(silence)) != 0) {
        ALOGE("PCM prime failed: %s", pcm_get_error(out->pcm));
        pcm_close(out->pcm);
        out->pcm = NULL;
        return -EIO;
    }
    ALOGI("output stream opened (card %d, rate %u, period %u x %u)",
          PCM_CARD, out->pcm_config.rate, out->pcm_config.period_size,
          out->pcm_config.period_count);
    return 0;
}

static ssize_t out_write(struct audio_stream_out *stream, const void *buffer,
                         size_t bytes)
{
    struct stream_out *out = (struct stream_out *)stream;
    struct audio_device *adev = out->dev;
    size_t frame_size = audio_stream_frame_size(&stream->common);
    int ret;

    if (!bytes) return 0;
    if (!buffer || bytes % frame_size) return -EINVAL;
    pthread_mutex_lock(&adev->lock);
    pthread_mutex_lock(&out->lock);
    if (!dsp_ready()) {
        do_out_standby(out);
        ret = -ENODEV;
    } else if (out->standby) {
        ret = start_output_stream(out);
        if (ret == 0)
            out->standby = false;
    } else {
        ret = 0;
    }
    pthread_mutex_unlock(&adev->lock);

    if (ret == 0 && bytes > 0) {
        ret = pcm_write(out->pcm, buffer, bytes);
        if (ret == 0) {
            out->written += bytes / frame_size;
        } else {
            ALOGE("pcm_write failed (%d): %s", ret, pcm_get_error(out->pcm));
            if (ret == -EPIPE)
                pcm_stop(out->pcm);
        }
    }
    if (ret && out->pcm) {
        pcm_close(out->pcm);
        out->pcm = NULL;
        out->standby = true;
    }
    pthread_mutex_unlock(&out->lock);

    if (ret != 0) {
        /* Avoid a busy loop if the PCM could not be opened or written. */
        usleep(10000);
        return ret < 0 ? ret : -EIO;
    }
    return (ssize_t)bytes;
}

static int out_get_render_position(const struct audio_stream_out *stream,
                                   uint32_t *dsp_frames)
{
    return -EINVAL;
}

static int out_get_next_write_timestamp(const struct audio_stream_out *stream,
                                        int64_t *timestamp)
{
    return -EINVAL;
}

static int out_set_callback(struct audio_stream_out *stream,
                            stream_callback_t callback, void *cookie)
{
    return -ENOSYS;
}

static int out_pause(struct audio_stream_out *stream)
{
    return -ENOSYS;
}

static int out_resume(struct audio_stream_out *stream)
{
    return -ENOSYS;
}

static int out_drain(struct audio_stream_out *stream, audio_drain_type_t type)
{
    return -ENOSYS;
}

static int out_flush(struct audio_stream_out *stream)
{
    return -ENOSYS;
}

static int out_get_presentation_position(const struct audio_stream_out *stream,
                                         uint64_t *frames, struct timespec *timestamp)
{
    struct stream_out *out = (struct stream_out *)stream;
    unsigned int avail;
    int ret = -ENOSYS;

    pthread_mutex_lock(&out->lock);
    if (out->pcm && !out->standby &&
        pcm_get_htimestamp(out->pcm, &avail, timestamp) == 0) {
        size_t kernel_buffer_size =
            out->pcm_config.period_size * out->pcm_config.period_count;
        int64_t signed_frames =
            (int64_t)out->written - (int64_t)kernel_buffer_size + avail;
        if (signed_frames >= 0) {
            *frames = (uint64_t)signed_frames;
            ret = 0;
        }
    }
    pthread_mutex_unlock(&out->lock);
    return ret;
}

static int out_add_audio_effect(const struct audio_stream *stream, effect_handle_t effect)
{
    return 0;
}

static int out_remove_audio_effect(const struct audio_stream *stream, effect_handle_t effect)
{
    return 0;
}

/* ---------------------------------------------------------------------- */
/* Input stream                                                           */
/* ---------------------------------------------------------------------- */

static uint32_t in_get_sample_rate(const struct audio_stream *stream)
{
    return pcm_config_in.rate;
}

static int in_set_sample_rate(struct audio_stream *stream, uint32_t rate)
{
    return -ENOSYS;
}

static size_t in_get_buffer_size(const struct audio_stream *stream)
{
    const struct stream_in *in = (const struct stream_in *)stream;
    return pcm_config_in.period_size * in->channels * audio_bytes_per_sample(AUDIO_FORMAT_PCM_16_BIT);
}

static audio_channel_mask_t in_get_channels(const struct audio_stream *stream)
{
    const struct stream_in *in = (const struct stream_in *)stream;
    return in->channel_mask;
}

static audio_format_t in_get_format(const struct audio_stream *stream)
{
    return AUDIO_FORMAT_PCM_16_BIT;
}

static int in_set_format(struct audio_stream *stream, audio_format_t format)
{
    return -ENOSYS;
}

static audio_devices_t in_get_device(const struct audio_stream *stream)
{
    const struct stream_in *in = (const struct stream_in *)stream;
    return in->device;
}

static int in_set_device(struct audio_stream *stream, audio_devices_t device)
{
    struct stream_in *in = (struct stream_in *)stream;
    in->device = device;
    return 0;
}

static void do_in_standby(struct stream_in *in)
{
    if (!in->standby) {
        if (in->pcm) {
            pcm_close(in->pcm);
            in->pcm = NULL;
        }
        in->standby = true;
    }
}

static int in_standby(struct audio_stream *stream)
{
    struct stream_in *in = (struct stream_in *)stream;

    pthread_mutex_lock(&in->dev->lock);
    pthread_mutex_lock(&in->lock);
    do_in_standby(in);
    pthread_mutex_unlock(&in->lock);
    pthread_mutex_unlock(&in->dev->lock);
    return 0;
}

static int in_dump(const struct audio_stream *stream, int fd)
{
    return 0;
}

static int in_set_parameters(struct audio_stream *stream, const char *kv_pairs)
{
    struct stream_in *in = (struct stream_in *)stream;
    struct audio_device *adev = in->dev;
    char value[32];

    if (get_kv(kv_pairs, AUDIO_PARAMETER_STREAM_ROUTING, value, sizeof(value))) {
        audio_devices_t device = (audio_devices_t)(atoi(value) & ~AUDIO_DEVICE_BIT_IN);
        pthread_mutex_lock(&adev->lock);
        if (device != 0 && device != adev->in_device) {
            adev->in_device = device;
            in->device = device;
        }
        pthread_mutex_unlock(&adev->lock);
    }
    return 0;
}

static char *in_get_parameters(const struct audio_stream *stream, const char *keys)
{
    return strdup("");
}

static int in_set_gain(struct audio_stream_in *stream, float gain)
{
    return 0;
}

static int start_input_stream(struct stream_in *in)
{

    in->pcm_config = pcm_config_in;
    in->pcm = pcm_open(PCM_CARD, PCM_DEVICE_IN, PCM_IN, &in->pcm_config);
    if (!in->pcm || !pcm_is_ready(in->pcm)) {
        ALOGE("pcm_open(in) failed: %s", in->pcm ? pcm_get_error(in->pcm) : "null");
        if (in->pcm) {
            pcm_close(in->pcm);
            in->pcm = NULL;
        }
        return -ENODEV;
    }
    ALOGI("input stream opened (card %d, rate %u, period %u x %u, %u ch)",
          PCM_CARD, in->pcm_config.rate, in->pcm_config.period_size,
          in->pcm_config.period_count, in->channels);
    return 0;
}

static ssize_t in_read(struct audio_stream_in *stream, void *buffer, size_t bytes)
{
    struct stream_in *in = (struct stream_in *)stream;
    struct audio_device *adev = in->dev;
    size_t frame_size = audio_stream_frame_size(&stream->common);
    int ret = 0;

    if (!bytes) return 0;
    if (!buffer || bytes % frame_size) return -EINVAL;
    pthread_mutex_lock(&adev->lock);
    pthread_mutex_lock(&in->lock);
    if (!dsp_ready()) {
        do_in_standby(in);
        ret = -ENODEV;
    } else if (in->standby) {
        ret = start_input_stream(in);
        if (ret == 0)
            in->standby = false;
    }
    pthread_mutex_unlock(&adev->lock);

    if (ret == 0 && bytes > 0) {
        if (in->channels == 2) {
            ret = pcm_read(in->pcm, buffer, bytes);
        } else {
            /* PCM is stereo; keep the left channel. */
            size_t frames = bytes / frame_size;
            size_t done = 0;
            int16_t *dst = (int16_t *)buffer;
            while (done < frames) {
                size_t chunk = frames - done;
                if (chunk * 4 > in->tmp_buf_bytes)
                    chunk = in->tmp_buf_bytes / 4;
                ret = pcm_read(in->pcm, in->tmp_buf, chunk * 4);
                if (ret != 0)
                    break;
                for (size_t i = 0; i < chunk; i++)
                    dst[i] = in->tmp_buf[i * 2];
                dst += chunk;
                done += chunk;
            }
        }
        if (ret == 0 && __atomic_load_n(&adev->mic_mute, __ATOMIC_RELAXED))
            memset(buffer, 0, bytes);
    }
    if (ret && in->pcm) {
        pcm_close(in->pcm);
        in->pcm = NULL;
        in->standby = true;
    }
    pthread_mutex_unlock(&in->lock);

    if (ret != 0) {
        usleep(10000);
        return ret;
    }
    return (ssize_t)bytes;
}

static uint32_t in_get_input_frames_lost(struct audio_stream_in *stream)
{
    return 0;
}

static int in_add_audio_effect(const struct audio_stream *stream, effect_handle_t effect)
{
    return 0;
}

static int in_remove_audio_effect(const struct audio_stream *stream, effect_handle_t effect)
{
    return 0;
}

/* ---------------------------------------------------------------------- */
/* Audio device                                                           */
/* ---------------------------------------------------------------------- */

static int adev_open_output_stream(struct audio_hw_device *dev,
                                   audio_io_handle_t handle,
                                   audio_devices_t devices,
                                   audio_output_flags_t flags,
                                   struct audio_config *config,
                                   struct audio_stream_out **stream_out)
{
    struct audio_device *adev = (struct audio_device *)dev;
    struct stream_out *out;

    if (!config || !stream_out) return -EINVAL;
    *stream_out = NULL;
    if (flags & (AUDIO_OUTPUT_FLAG_DIRECT | AUDIO_OUTPUT_FLAG_COMPRESS_OFFLOAD))
        return -EINVAL;

    out = (struct stream_out *)calloc(1, sizeof(struct stream_out));
    if (!out)
        return -ENOMEM;

    out->stream.common.get_sample_rate = out_get_sample_rate;
    out->stream.common.set_sample_rate = out_set_sample_rate;
    out->stream.common.get_buffer_size = out_get_buffer_size;
    out->stream.common.get_channels = out_get_channels;
    out->stream.common.get_format = out_get_format;
    out->stream.common.set_format = out_set_format;
    out->stream.common.standby = out_standby;
    out->stream.common.dump = out_dump;
    out->stream.common.get_device = out_get_device;
    out->stream.common.set_device = out_set_device;
    out->stream.common.set_parameters = out_set_parameters;
    out->stream.common.get_parameters = out_get_parameters;
    out->stream.common.add_audio_effect = out_add_audio_effect;
    out->stream.common.remove_audio_effect = out_remove_audio_effect;
    out->stream.get_latency = out_get_latency;
    out->stream.set_volume = out_set_volume;
    out->stream.write = out_write;
    out->stream.get_render_position = out_get_render_position;
    out->stream.get_next_write_timestamp = out_get_next_write_timestamp;
    out->stream.set_callback = out_set_callback;
    out->stream.pause = out_pause;
    out->stream.resume = out_resume;
    out->stream.drain = out_drain;
    out->stream.flush = out_flush;
    out->stream.get_presentation_position = out_get_presentation_position;

    out->dev = adev;
    out->device = devices ? devices : AUDIO_DEVICE_OUT_SPEAKER;
    out->standby = true;
    out->pcm_config = pcm_config_out;
    pthread_mutex_init(&out->lock, NULL);

    config->format = AUDIO_FORMAT_PCM_16_BIT;
    config->channel_mask = AUDIO_CHANNEL_OUT_STEREO;
    config->sample_rate = OUT_SAMPLING_RATE;

    *stream_out = &out->stream;
    return 0;
}

static void adev_close_output_stream(struct audio_hw_device *dev,
                                     struct audio_stream_out *stream)
{
    struct stream_out *out = (struct stream_out *)stream;

    out_standby(&stream->common);
    pthread_mutex_destroy(&out->lock);
    free(out);
}

static int adev_open_input_stream(struct audio_hw_device *dev,
                                  audio_io_handle_t handle,
                                  audio_devices_t devices,
                                  struct audio_config *config,
                                  struct audio_stream_in **stream_in)
{
    struct audio_device *adev = (struct audio_device *)dev;
    struct stream_in *in;

    if (!config || !stream_in) return -EINVAL;
    *stream_in = NULL;
    if ((config->channel_mask && config->channel_mask != AUDIO_CHANNEL_IN_MONO &&
         config->channel_mask != AUDIO_CHANNEL_IN_STEREO) ||
        (config->sample_rate && config->sample_rate != IN_SAMPLING_RATE) ||
        (config->format && config->format != AUDIO_FORMAT_PCM_16_BIT)) {
        config->sample_rate = IN_SAMPLING_RATE;
        config->format = AUDIO_FORMAT_PCM_16_BIT;
        config->channel_mask = AUDIO_CHANNEL_IN_MONO;
        return -EINVAL;
    }
    in = (struct stream_in *)calloc(1, sizeof(struct stream_in));
    if (!in)
        return -ENOMEM;

    in->stream.common.get_sample_rate = in_get_sample_rate;
    in->stream.common.set_sample_rate = in_set_sample_rate;
    in->stream.common.get_buffer_size = in_get_buffer_size;
    in->stream.common.get_channels = in_get_channels;
    in->stream.common.get_format = in_get_format;
    in->stream.common.set_format = in_set_format;
    in->stream.common.standby = in_standby;
    in->stream.common.dump = in_dump;
    in->stream.common.get_device = in_get_device;
    in->stream.common.set_device = in_set_device;
    in->stream.common.set_parameters = in_set_parameters;
    in->stream.common.get_parameters = in_get_parameters;
    in->stream.common.add_audio_effect = in_add_audio_effect;
    in->stream.common.remove_audio_effect = in_remove_audio_effect;
    in->stream.set_gain = in_set_gain;
    in->stream.read = in_read;
    in->stream.get_input_frames_lost = in_get_input_frames_lost;

    in->dev = adev;
    in->device = devices ? devices : AUDIO_DEVICE_IN_BUILTIN_MIC;
    in->standby = true;
    in->pcm_config = pcm_config_in;
    in->channel_mask = (config->channel_mask == AUDIO_CHANNEL_IN_STEREO)
                           ? AUDIO_CHANNEL_IN_STEREO
                           : AUDIO_CHANNEL_IN_MONO;
    in->channels = popcount(in->channel_mask);
    pthread_mutex_init(&in->lock, NULL);

    in->tmp_buf_bytes = pcm_config_in.period_size * pcm_config_in.channels *
                        audio_bytes_per_sample(AUDIO_FORMAT_PCM_16_BIT);
    in->tmp_buf = (int16_t *)malloc(in->tmp_buf_bytes);
    if (!in->tmp_buf) {
        pthread_mutex_destroy(&in->lock);
        free(in);
        return -ENOMEM;
    }

    config->format = AUDIO_FORMAT_PCM_16_BIT;
    config->channel_mask = in->channel_mask;
    config->sample_rate = IN_SAMPLING_RATE;

    *stream_in = &in->stream;
    return 0;
}

static void adev_close_input_stream(struct audio_hw_device *dev,
                                    struct audio_stream_in *stream)
{
    struct stream_in *in = (struct stream_in *)stream;

    in_standby(&stream->common);
    free(in->tmp_buf);
    pthread_mutex_destroy(&in->lock);
    free(in);
}

static int adev_init_check(const struct audio_hw_device *dev)
{
    return 0;
}

static int adev_set_voice_volume(struct audio_hw_device *dev, float volume)
{
    return -ENOSYS;
}

static int adev_set_master_volume(struct audio_hw_device *dev, float volume)
{
    return -ENOSYS;
}

static int adev_set_mode(struct audio_hw_device *dev, audio_mode_t mode)
{
    return 0;
}

static int adev_set_mic_mute(struct audio_hw_device *dev, bool state)
{
    struct audio_device *adev = (struct audio_device *)dev;
    __atomic_store_n(&adev->mic_mute, state, __ATOMIC_RELAXED);
    return 0;
}

static int adev_get_mic_mute(const struct audio_hw_device *dev, bool *state)
{
    const struct audio_device *adev = (const struct audio_device *)dev;
    *state = __atomic_load_n(&adev->mic_mute, __ATOMIC_RELAXED);
    return 0;
}

static int adev_set_parameters(struct audio_hw_device *dev, const char *kv_pairs)
{
    struct audio_device *adev = (struct audio_device *)dev;
    char value[32];

    if (get_kv(kv_pairs, AUDIO_PARAMETER_KEY_SCREEN_STATE, value, sizeof(value))) {
        pthread_mutex_lock(&adev->lock);
        adev->screen_off = strcmp(value, AUDIO_PARAMETER_VALUE_ON) != 0;
        pthread_mutex_unlock(&adev->lock);
    }
    return 0;
}

static char *adev_get_parameters(const struct audio_hw_device *dev, const char *keys)
{
    return strdup("");
}

static size_t adev_get_input_buffer_size(const struct audio_hw_device *dev,
                                         const struct audio_config *config)
{
    size_t channels = popcount(config->channel_mask);
    size_t bytes_per_sample = audio_bytes_per_sample(config->format);

    if (bytes_per_sample == 0)
        bytes_per_sample = 2;
    if (channels == 0)
        channels = 1;
    return (size_t)pcm_config_in.period_size * channels * bytes_per_sample;
}

static int adev_dump(const audio_hw_device_t *device, int fd)
{
    return 0;
}

static int adev_close(hw_device_t *device)
{
    struct audio_device *adev = (struct audio_device *)device;

    pthread_mutex_destroy(&adev->lock);
    free(adev);
    return 0;
}

static int adev_open(const hw_module_t *module, const char *name,
                     hw_device_t **device)
{
    struct audio_device *adev;

    if (strcmp(name, AUDIO_HARDWARE_INTERFACE) != 0)
        return -EINVAL;

    adev = (struct audio_device *)calloc(1, sizeof(struct audio_device));
    if (!adev)
        return -ENOMEM;

    adev->hw_device.common.tag = HARDWARE_DEVICE_TAG;
    adev->hw_device.common.version = AUDIO_DEVICE_API_VERSION_2_0;
    adev->hw_device.common.module = (struct hw_module_t *)module;
    adev->hw_device.common.close = adev_close;

    adev->hw_device.init_check = adev_init_check;
    adev->hw_device.set_voice_volume = adev_set_voice_volume;
    adev->hw_device.set_master_volume = adev_set_master_volume;
    adev->hw_device.get_master_volume = NULL;
    adev->hw_device.set_mode = adev_set_mode;
    adev->hw_device.set_mic_mute = adev_set_mic_mute;
    adev->hw_device.get_mic_mute = adev_get_mic_mute;
    adev->hw_device.set_parameters = adev_set_parameters;
    adev->hw_device.get_parameters = adev_get_parameters;
    adev->hw_device.get_input_buffer_size = adev_get_input_buffer_size;
    adev->hw_device.open_output_stream = adev_open_output_stream;
    adev->hw_device.close_output_stream = adev_close_output_stream;
    adev->hw_device.open_input_stream = adev_open_input_stream;
    adev->hw_device.close_input_stream = adev_close_input_stream;
    adev->hw_device.dump = adev_dump;
    adev->hw_device.set_master_mute = NULL;
    adev->hw_device.get_master_mute = NULL;

    pthread_mutex_init(&adev->lock, NULL);
    adev->out_device = AUDIO_DEVICE_OUT_SPEAKER;
    adev->in_device = AUDIO_DEVICE_IN_BUILTIN_MIC;

    *device = &adev->hw_device.common;
    return 0;
}

static struct hw_module_methods_t hal_module_methods = {
    .open = adev_open,
};

struct audio_module HAL_MODULE_INFO_SYM = {
    .common = {
        .tag = HARDWARE_MODULE_TAG,
        .module_api_version = AUDIO_MODULE_API_VERSION_0_1,
        .hal_api_version = HARDWARE_HAL_API_VERSION,
        .id = AUDIO_HARDWARE_MODULE_ID,
        .name = "MT5880 audio HW HAL",
        .author = "Hisense/AOSP",
        .methods = &hal_module_methods,
    },
};
