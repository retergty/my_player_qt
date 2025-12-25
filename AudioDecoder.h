#ifndef AUDIODECODER_H
#define AUDIODECODER_H

extern "C"
{
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/imgutils.h>
#include <libavfilter/avfilter.h>
#include <libavfilter/buffersrc.h>
#include <libavfilter/buffersink.h>
#include <libavutil/avutil.h>
#include <libavutil/bprint.h>
#include <libavutil/channel_layout.h>
#include <libavutil/opt.h>
}
#include "SpscQueue.h"
#include "Types.h"
#include <atomic>
#include <QFile>

static inline
    int64_t get_valid_channel_layout(int64_t channel_layout, int channels)
{
    if (channel_layout && av_get_channel_layout_nb_channels(channel_layout) == channels)
        return channel_layout;
    else
        return 0;
}

class AudioDecoder
{
public:
    AudioDecoder() {};
    int init(PacketQueue* packet_q,FrameQueue* frame_q, AVStream* audio_stream,AVCodecParameters* codec_parm);
    int configureAudioFilter();
    ~AudioDecoder();
    int decodePacket();
    void run();
    void stop() {should_exit_=true;};
private:
    std::atomic<bool> should_exit_{false};

    PacketQueue* packet_q_{nullptr};
    FrameQueue* frame_q_{nullptr};
    AVStream* audio_stream_{nullptr};
    AVFrame* frame_{nullptr};
    AVFrame* filter_frame_{nullptr};
    PacketPtr packet_{nullptr};

    AVCodec *codec_{nullptr};
    AVCodecContext *avctx_{nullptr};

    AVFilterContext *in_filter{nullptr};   // the first filter in the audio chain
    AVFilterContext *out_filter{nullptr};  // the last filter in the audio chain
    AVFilterGraph* graph_{nullptr};

    int64_t next_pts_{AV_NOPTS_VALUE};
    AVRational next_pts_tb_{};

    AudioParams audio_src;
    AudioParams audio_filter_src;
    AudioParams audio_tgt;
};

#endif // AUDIODECODER_H
