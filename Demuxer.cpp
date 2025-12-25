#include "Demuxer.h"
#include <iostream>

int Demuxer::init(const std::string& filename,PacketQueue* video_queue,PacketQueue* audio_queue)
{
    filename_ = filename;
    viqueue_ptr_ = video_queue;
    auqueue_ptr_ = audio_queue;

    int ret = 0;
    int err;
    memset(st_index_, -1, sizeof(st_index_));

    fomctx_ = avformat_alloc_context();
    if (!fomctx_) {
        av_log(NULL, AV_LOG_FATAL, "Could not allocate context.\n");
        ret = AVERROR(ENOMEM);
    }
    char err_buf[1024]{0};
    err = avformat_open_input(&fomctx_,filename_.data(),nullptr,nullptr);
    if (err < 0) {
        std::cout << "Demuxer::init() in  " << __LINE__ << std::endl;
        av_strerror(err, err_buf, 1024);
        std::cout << "Error: " << err_buf << std::endl;
        ret = -1;
    }

    err = avformat_find_stream_info(fomctx_, nullptr);

    if (err < 0) {
        av_log(NULL, AV_LOG_WARNING,
               "%s: could not find codec parameters\n", filename_.data());
        ret = -1;
    }

    st_index_[AVMEDIA_TYPE_AUDIO] =
        av_find_best_stream(fomctx_, AVMEDIA_TYPE_AUDIO,
                            st_index_[AVMEDIA_TYPE_AUDIO],
                            st_index_[AVMEDIA_TYPE_AUDIO],
                            NULL, 0);

    st_index_[AVMEDIA_TYPE_VIDEO] =
        av_find_best_stream(fomctx_, AVMEDIA_TYPE_VIDEO,
                            st_index_[AVMEDIA_TYPE_VIDEO],
                            st_index_[AVMEDIA_TYPE_VIDEO],
                            NULL, 0);

    packet_ = av_packet_alloc();

    return ret;
}

AVCodecParameters * Demuxer::getAudioCodecPar()
{
    if(st_index_[AVMEDIA_TYPE_AUDIO] == -1)
    {
        return nullptr;
    }
    return fomctx_->streams[st_index_[AVMEDIA_TYPE_AUDIO]]->codecpar;
}

AVCodecParameters* Demuxer::getVideoCodecPar()
{
    if(st_index_[AVMEDIA_TYPE_VIDEO] == -1)
    {
        return nullptr;
    }
    return fomctx_->streams[st_index_[AVMEDIA_TYPE_VIDEO]]->codecpar;
}

AVStream* Demuxer::getVideoStream()
{
    if(st_index_[AVMEDIA_TYPE_VIDEO] == -1)
    {
        return nullptr;
    }
    return fomctx_->streams[st_index_[AVMEDIA_TYPE_VIDEO]];
}
AVStream* Demuxer::getAudioStream()
{
    if(st_index_[AVMEDIA_TYPE_AUDIO] == -1)
    {
        return nullptr;
    }
    return fomctx_->streams[st_index_[AVMEDIA_TYPE_AUDIO]];
}

int Demuxer::PacketQueuePut(PacketQueue *q, AVPacket *pkt)
{
    AVPacket *pkt1;
    int ret;

    pkt1 = av_packet_alloc();

    if(!pkt1)
    {
        av_packet_unref(pkt);
        return -1;
    }

    av_packet_move_ref(pkt1, pkt);

    q->push(PacketPtr(pkt1));

    return 0;
}
int Demuxer::PacketQueuePutNullPacket(PacketQueue *q, int stream_index)
{
    AVPacket *pkt = av_packet_alloc();
    if(!pkt) return -1;

    pkt->stream_index = stream_index;
    pkt->data = nullptr;
    pkt->size = 0;

    return PacketQueuePut(q,pkt);
}

void Demuxer::run()
{
    int ret = 0;
    while(!should_exit)
    {
        ret = av_read_frame(fomctx_, packet_);
        if(ret < 0)
        {
            if (ret == AVERROR_EOF || avio_feof(fomctx_->pb))
            {
                if (st_index_[AVMEDIA_TYPE_VIDEO] >= 0)
                    PacketQueuePutNullPacket(viqueue_ptr_, st_index_[AVMEDIA_TYPE_VIDEO]);
                if (st_index_[AVMEDIA_TYPE_AUDIO] >= 0)
                    PacketQueuePutNullPacket(auqueue_ptr_, st_index_[AVMEDIA_TYPE_AUDIO]);
                break;
            }
        }

        if (packet_->stream_index == st_index_[AVMEDIA_TYPE_AUDIO]) {
            PacketQueuePut(auqueue_ptr_, packet_);
        } else if (packet_->stream_index == st_index_[AVMEDIA_TYPE_VIDEO]) {
            PacketQueuePut(viqueue_ptr_, packet_);
        } else {
            av_packet_unref(packet_);
        }
    }
    return;
}

Demuxer::~Demuxer()
{
    if(fomctx_)
    {
        avformat_close_input(&fomctx_);
    }
    if(packet_)
    {
        av_packet_free(&packet_);
    }
}
void Demuxer::stop()
{
    should_exit.store(true);
}
