#ifndef VIDEODECODER_H
#define VIDEODECODER_H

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
#include <libavutil/hwcontext.h>
#include <libavutil/pixdesc.h>
}
#include "SpscQueue.h"
#include <atomic>


class VideoDecoder
{
public:
    VideoDecoder(){};
    int init(PacketQueue* packet_q,FrameQueue* frame_q, AVStream* vedio_stream,AVCodecParameters* codec_parm);
    ~VideoDecoder();
    int decodePacket();
    int run();
private:
    std::atomic<bool> should_exit_{false};

    PacketQueue* packet_q_{nullptr};
    FrameQueue* frame_q_{nullptr};
    AVStream* stream_{nullptr};
    AVFrame* frame_{nullptr};
    AVFrame* filter_frame_{nullptr};
    PacketPtr packet_{nullptr};

    AVCodec *codec_{nullptr};
    AVCodecContext *avctx_{nullptr};

    int64_t next_pts_{AV_NOPTS_VALUE};
    AVRational next_pts_tb_{};

    AVBufferRef* hw_device_ctx_ = nullptr;
    enum AVPixelFormat hw_pix_fmt_ = AV_PIX_FMT_NONE;

    // 【新增】静态回调函数 (必须是静态的)
    static enum AVPixelFormat get_hw_format(AVCodecContext *ctx, const enum AVPixelFormat *pix_fmts);
};

#endif // VIDEODECODER_H
