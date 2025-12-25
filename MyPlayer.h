#ifndef MYPLAYER_H
#define MYPLAYER_H

extern "C"
{
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/imgutils.h>
}

#include "SpscQueue.h"
#include "Demuxer.h"
#include "AudioDecoder.h"
#include "VideoDecoder.h"
#include "AudioOutputALSA.h"
#include "VideoSync.h"
#include <thread>
class MyPlayer : public QObject
{
    Q_OBJECT
public:
    MyPlayer();
    ~MyPlayer();
    int open(const std::string& filename, AudioOutputALSA* audio_output_p, VideoWidget* video_widget_p);
    int start();
    FrameQueue* getVideoFrameQueue()
    {
        return video_frame_q_.get();
    }
    FrameQueue* getAudioFrameQueue()
    {
        return audio_frame_q_.get();
    }
private:
    std::shared_ptr<PacketQueue> video_packet_q_;
    std::shared_ptr<PacketQueue> audio_packet_q_;
    std::shared_ptr<FrameQueue> video_frame_q_;
    std::shared_ptr<FrameQueue> audio_frame_q_;

    std::unique_ptr<Demuxer> demuxer_p_{nullptr};
    std::unique_ptr<AudioDecoder> audio_decoder_p_{nullptr};
    std::unique_ptr<VideoDecoder> video_decoder_p_{nullptr};
    std::unique_ptr<VedioSync> video_sync_p_{nullptr};

    std::thread demuxer_thread_;
    std::thread audio_decoder_thread_;
    std::thread video_decoder_thread_;
    std::thread vedio_sync_thread_;
    std::thread audio_output_thread_;

    AudioOutputALSA* audio_output_p_{nullptr};
    VideoWidget* video_widget_p_{nullptr};

    bool is_open_{false};
    bool is_start_{false};
};

#endif // MYPLAYER_H
