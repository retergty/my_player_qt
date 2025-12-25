#ifndef DEMUXER_H
#define DEMUXER_H

#include "SpscQueue.h"
#include <atomic>

extern "C"
{
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/imgutils.h>
}

class Demuxer
{
public:
    Demuxer() = default;
    int init(const std::string& filename,PacketQueue* video_queue,PacketQueue* audio_queue);
    AVCodecParameters * getAudioCodecPar();
    AVCodecParameters* getVideoCodecPar();
    AVStream* getVideoStream();
    AVStream* getAudioStream();

    static int PacketQueuePut(PacketQueue *q, AVPacket *pkt);
    static int PacketQueuePutNullPacket(PacketQueue *q, int stream_index);
    void run();
    ~Demuxer();
    void stop();
private:
    std::atomic<bool> should_exit{false};
    PacketQueue* viqueue_ptr_{nullptr};
    PacketQueue* auqueue_ptr_{nullptr};
    AVFormatContext* fomctx_{nullptr};
    AVPacket *packet_{nullptr};
    std::string filename_;
    int st_index_[AVMEDIA_TYPE_NB];
};

#endif // DEMUXER_H
