#ifndef AUDIOOUTPUTALSA_H
#define AUDIOOUTPUTALSA_H

#include "SpscQueue.h" // 你的帧队列头文件
#include <alsa/asoundlib.h>
#include <atomic>
#include <mutex>

class AudioOutputALSA
{
public:
    AudioOutputALSA() = default;
    int init(FrameQueue* queue, int sampleRate, int channels);
    int run();
    double getAudioClock();
    void stop() {should_exit_=true;};
private:
    FrameQueue* frame_queue_{nullptr};
    std::atomic<bool> should_exit_{false};
    snd_pcm_t* handle_;
    Frame current_frame_;
    snd_pcm_uframes_t buffer_size_{0};
    snd_pcm_uframes_t period_size_{0};
    int channels_{0};
    std::atomic<double> current_pts_{0};
    int sample_rate_;
};

#endif // AUDIOOUTPUTALSA_H
