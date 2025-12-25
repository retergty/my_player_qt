#include "AudioDecoder.h"
#include "Config.h"
#include <iostream>

int AudioDecoder::init(PacketQueue* packet_q,FrameQueue* frame_q, AVStream* audio_stream,AVCodecParameters* codec_parm)
{
    packet_q_ = packet_q;
    frame_q_ = frame_q;
    audio_stream_ = audio_stream;

    int ret = 0;

    avctx_ = avcodec_alloc_context3(NULL);
    frame_ = av_frame_alloc();
    filter_frame_ = av_frame_alloc();

    if (!avctx_)
        return AVERROR(ENOMEM);

    ret = avcodec_parameters_to_context(avctx_, codec_parm);

    if(ret < 0)
        return ret;

    codec_ = avcodec_find_decoder(avctx_->codec_id);
    avctx_->pkt_timebase = audio_stream_->time_base;

    if (!codec_)
    {
        av_log(NULL, AV_LOG_WARNING,
               "No decoder could be found for codec %s\n", avcodec_get_name(avctx_->codec_id));
        ret = AVERROR(EINVAL);
        return ret;
    }
    std::cout << "coderc " << codec_->name << std::endl;
    ret = avcodec_open2(avctx_, codec_, nullptr);
    if(ret < 0)
        std::cout << "init fail in " << __LINE__ << std::endl;

    audio_filter_src.freq           = avctx_->sample_rate;
    audio_filter_src.channel_layout = get_valid_channel_layout(avctx_->channel_layout, avctx_->channels);
    audio_filter_src.channels = avctx_->channels;
    audio_filter_src.fmt = avctx_->sample_fmt;

    audio_tgt.freq = AUDIO_SAMPLE_RATE;
    audio_tgt.channel_layout = AUDIO_CHANNELS_LAYOUT;
    audio_tgt.channels = AUDIO_CHANNELS;
    audio_tgt.fmt = AUDIO_FFMPEG_FMT;

    if ((configureAudioFilter()) < 0)
        std::cout << "init fail in " << __LINE__ << std::endl;

    next_pts_ = audio_stream_->start_time;
    next_pts_tb_ = audio_stream_->time_base;

    return 0;
}
int AudioDecoder::configureAudioFilter()
{
    AVFilterContext *filt_asrc = NULL, *filt_asink = NULL;

    int ret = 0;

    avfilter_graph_free(&graph_);
    if(!(graph_ = avfilter_graph_alloc()))
        return AVERROR(ENOMEM);
    graph_->nb_threads = filter_nbthreads;

    char asrc_args[256];

    int offset = snprintf(asrc_args, sizeof(asrc_args),
                          "sample_rate=%d:sample_fmt=%s:channels=%d:time_base=%d/%d",
                          audio_filter_src.freq, av_get_sample_fmt_name(audio_filter_src.fmt),
                          audio_filter_src.channels,
                          1, audio_filter_src.freq);
    std::cout << asrc_args << std::endl;
    if (audio_filter_src.channel_layout)
        snprintf(asrc_args + offset, sizeof(asrc_args) - offset,
                 ":channel_layout=0x%" PRIx64, audio_filter_src.channel_layout);

    ret = avfilter_graph_create_filter(&filt_asrc,
                                       avfilter_get_by_name("abuffer"), "ffplay_abuffer",
                                       asrc_args, NULL, graph_);

    if(ret < 0)
        std::cout << "configureAudioFilter fail in " << __LINE__ << std::endl;

    ret = avfilter_graph_create_filter(&filt_asink,
                                       avfilter_get_by_name("abuffersink"), "ffplay_abuffersink",
                                       nullptr, NULL, graph_);

    if(ret < 0)
        std::cout << "configureAudioFilter fail in " << __LINE__ << std::endl;

    // 强制输出格式：AV_SAMPLE_FMT_S16 (Packed, 不是 Planar!)
    static const enum AVSampleFormat out_sample_fmts[] = { AV_SAMPLE_FMT_S16, AV_SAMPLE_FMT_NONE };

    // 强制输出采样率：44100 (和 AudioOutput 一致)
    // 注意：这里必须是一个以 -1 结尾的数组
    static const int out_sample_rates[] = { 44100, -1 };

    // 强制输出声道布局：Stereo (双声道)
    static const int64_t out_channel_layouts[] = { AV_CH_LAYOUT_STEREO, -1 };

    ret = av_opt_set_int_list(filt_asink, "sample_fmts", out_sample_fmts, -1, AV_OPT_SEARCH_CHILDREN);
    if (ret < 0) return ret;

    ret = av_opt_set_int_list(filt_asink, "channel_layouts", out_channel_layouts, -1, AV_OPT_SEARCH_CHILDREN);
    if (ret < 0) return ret;

    ret = av_opt_set_int_list(filt_asink, "sample_rates", out_sample_rates, -1, AV_OPT_SEARCH_CHILDREN);
    if (ret < 0) return ret;

    if ((avfilter_link(filt_asrc, 0, filt_asink, 0)) < 0)
        std::cout << "configureAudioFilter fail in " << __LINE__ << std::endl;

    if((avfilter_graph_config(graph_, NULL)) < 0)
        std::cout << "configureAudioFilter fail in " << __LINE__ << std::endl;

    in_filter = filt_asrc;
    out_filter = filt_asink;

    return ret;
}
AudioDecoder::~AudioDecoder()
{
    if(!avctx_)
    {
        avcodec_free_context(&avctx_);
    }
    av_frame_free(&frame_);
    av_frame_free(&filter_frame_);
    avfilter_graph_free(&graph_);

    // // 关闭文件
    // if (debug_file_.isOpen()) {
    //     debug_file_.close();
    // }
}
int AudioDecoder::decodePacket()
{
    int ret = AVERROR(EAGAIN);

    for(;;)
    {
        do {
            ret = avcodec_receive_frame(avctx_, frame_);
            if (ret >= 0) {
                AVRational tb = (AVRational){1, frame_->sample_rate};
                if (frame_->pts != AV_NOPTS_VALUE)
                {
                    frame_->pts = av_rescale_q(frame_->pts, avctx_->pkt_timebase, tb);
                }
                else if (next_pts_ != AV_NOPTS_VALUE)
                {
                    frame_->pts = av_rescale_q(next_pts_, next_pts_tb_, tb);
                }
                if (frame_->pts != AV_NOPTS_VALUE) {
                    next_pts_ = frame_->pts + frame_->nb_samples;
                    next_pts_tb_ = tb;
                }
            }
            if (ret == AVERROR_EOF) {
                avcodec_flush_buffers(avctx_);
                return 0;
            }
            if (ret >= 0)
                return 1;
        } while (ret != AVERROR(EAGAIN));

        packet_ = packet_q_->pop();

        if (!packet_) {
            return -1; // 或者其他错误码，通知 run 循环退出
        }
        avcodec_send_packet(avctx_, packet_.get());
        packet_.reset(nullptr);
    }
}
void AudioDecoder::run()
{
    int got_frame = 0;
    int ret = 0;
    int64_t dec_channel_layout;
    AVRational tb;

    do
    {
        if ((got_frame = decodePacket()) < 0)
            std::cout << "configureAudioFilter fail in " << __LINE__ << std::endl;

        if(got_frame)
        {
            if (frame_->sample_rate    != audio_filter_src.freq ||
                frame_->channels       != audio_filter_src.channels ||
                frame_->format         != audio_filter_src.fmt ||
                frame_->channel_layout != audio_filter_src.channel_layout){

                // 更新源参数记录
                audio_filter_src.freq           = frame_->sample_rate;
                audio_filter_src.channels       = frame_->channels;
                audio_filter_src.fmt            = (AVSampleFormat)frame_->format;
                audio_filter_src.channel_layout = frame_->channel_layout;

                // 重建滤镜
                if (configureAudioFilter() < 0) {
                    std::cout << "Reconfigure audio filter failed" << std::endl;
                    continue; // 跳过这帧
                }
            }

            tb = (AVRational){1, frame_->sample_rate};
            dec_channel_layout = get_valid_channel_layout(frame_->channel_layout, frame_->channels);

            //std::cout << frame_->sample_rate << " "<< frame_->channel_layout << " " << frame_->format << " " << frame_->linesize[0] << std::endl;
            if (av_buffersrc_add_frame(in_filter, frame_) < 0)
                std::cout << "configureAudioFilter fail in " << __LINE__ << std::endl;

            while ((ret = av_buffersink_get_frame_flags(out_filter, filter_frame_, 0)) >= 0) {
                tb = av_buffersink_get_time_base(out_filter);
                Frame af;
                af.frame.reset(av_frame_alloc());
                af.pts = (filter_frame_->pts == AV_NOPTS_VALUE) ? NAN : filter_frame_->pts * av_q2d(tb);;
                af.pos = filter_frame_->pkt_pos;

                //std::cout << filter_frame_->sample_rate << " " << " "<< filter_frame_->channel_layout << " " << filter_frame_->format  << " " << filter_frame_->linesize[0] << std::endl;

                av_frame_move_ref(af.frame.get(), filter_frame_);
                frame_q_->push(std::move(af));
            }
        }
    } while(ret >= 0 || ret == AVERROR(EAGAIN) || ret == AVERROR_EOF);
    return;
}
