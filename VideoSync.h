#ifndef VIDEOSYNC_H
#define VIDEOSYNC_H

#include <QThread>
#include <QDebug>
#include "SpscQueue.h"
#include "AudioOutputALSA.h"
#include "VideoWidget.h"
#include "KalmanClock2D.h"

extern "C"
{
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/imgutils.h>
#include <libavutil/time.h>
}

class VedioSync
{
public:
    VedioSync() = default;
    int init(FrameQueue* vedio_q,VideoWidget* vedio_widght,AudioOutputALSA* audio_output);
    void run();

private:
    FrameQueue* vedio_q_{nullptr};
    VideoWidget* vedio_widget_{nullptr};
    AudioOutputALSA* audio_output_{nullptr};
    KalmanClock2D clock_;
    std::atomic<bool> should_exit_;
    bool first_frame_{true};
};

#endif // VIDEOSYNC_H
