#ifndef CONFIG_H
#define CONFIG_H

extern "C"
{
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/avutil.h>
#include <libavutil/channel_layout.h>
#include <libavutil/samplefmt.h>
#include <libavfilter/avfilter.h>
}

constexpr int filter_nbthreads = 0;
constexpr int AUDIO_SAMPLE_RATE = 44100;
constexpr int AUDIO_CHANNELS = 2;
constexpr AVSampleFormat AUDIO_FFMPEG_FMT = AV_SAMPLE_FMT_S16;
constexpr int64_t AUDIO_CHANNELS_LAYOUT = AV_CH_LAYOUT_STEREO;
constexpr int PacketBufferWaterMark = 10;
constexpr int FrameBufferWaterMark = 5;
#endif // CONFIG_H
