#include "AudioOutputALSA.h"
#include <iostream>

int AudioOutputALSA::init(FrameQueue* queue, int sampleRate, int channels)
{
    frame_queue_ = queue;

    if(snd_pcm_open(&handle_, "default", SND_PCM_STREAM_PLAYBACK, 0) < 0)
    {
        std::cout << "snd_pcm_open fail " << __LINE__ <<  std::endl;
        return -1;
    }


    snd_pcm_hw_params_t* hw_parm{nullptr};

    if(snd_pcm_hw_params_malloc(&hw_parm) < 0)
    {
        std::cout << "snd_pcm_hw_params_malloc " << __LINE__ <<  std::endl;
        return -1;
    }

    if(snd_pcm_hw_params_any(handle_,hw_parm) < 0)
    {
        std::cout << "snd_pcm_hw_params_any " << __LINE__ <<  std::endl;
        return -1;
    }

    if(snd_pcm_hw_params_set_access(handle_,hw_parm,SND_PCM_ACCESS_RW_INTERLEAVED) < 0)
    {
        std::cout << "snd_pcm_hw_params_set_access " << __LINE__ <<  std::endl;
        return -1;
    }

    if(snd_pcm_hw_params_set_format(handle_,hw_parm,SND_PCM_FORMAT_S16_LE) < 0)
    {
        std::cout << "snd_pcm_hw_params_set_format " << __LINE__ <<  std::endl;
        return -1;
    }

    if(snd_pcm_hw_params_set_channels(handle_,hw_parm,channels) < 0)
    {
        std::cout << "snd_pcm_hw_params_set_channels " << __LINE__ <<  std::endl;
        return -1;
    }

    int dir=0;
    unsigned int rate = sampleRate;
    if(snd_pcm_hw_params_set_rate_near(handle_,hw_parm,&rate,&dir) < 0)
    {
        std::cout << "snd_pcm_hw_params_set_rate_near " << __LINE__ <<  std::endl;
        return -1;
    }

    if(dir != 0)
    {
        std::cout << "rate dismatched : expected: " << sampleRate << " actual: " << rate << std::endl;
        return -1;
    }

    snd_pcm_uframes_t buffer_size = rate * 0.1;
    if(snd_pcm_hw_params_set_buffer_size_near(handle_,hw_parm,&buffer_size) < 0)
    {
        std::cout << "snd_pcm_hw_params_set_buffer_size " << __LINE__ <<  std::endl;
        return -1;
    }

    snd_pcm_uframes_t period_size = buffer_size * 0.2;
    if(snd_pcm_hw_params_set_period_size_near(handle_,hw_parm,&period_size,&dir) < 0)
    {
        std::cout << "snd_pcm_hw_params_set_period_size_near " << __LINE__ <<  std::endl;
        return -1;
    }

    if(snd_pcm_hw_params(handle_,hw_parm) < 0)
    {
        std::cout << "snd_pcm_hw_params " << __LINE__ <<  std::endl;
        return -1;
    }

    snd_pcm_hw_params_free(hw_parm);

    std::cout << "ALSA hardware Buffer size :" << buffer_size << " period size: "  << period_size << std::endl;

    buffer_size_ = buffer_size;
    period_size_ = period_size;
    channels_ = channels;
    sample_rate_ = rate;
    return 0;
}

int AudioOutputALSA::run()
{
    size_t array_len = period_size_ * 2 * channels_;
    std::unique_ptr<uint8_t[]> empty_array{new uint8_t[array_len]};

    memset(empty_array.get(), 0, array_len);

    snd_pcm_sframes_t frames_written_total = 0;
    snd_pcm_sframes_t frames_total = 0;
    while(!should_exit_)
    {
        current_frame_ = frame_queue_->pop_no_wait();
        if(!current_frame_.frame)
        {
            std::cout << "Underrun! Filling silence..." << std::endl;
            snd_pcm_writei(handle_, empty_array.get(), period_size_);
            continue;
        }

        frames_written_total = 0;
        frames_total = current_frame_.frame->nb_samples;
        while(frames_written_total < frames_total)
        {
            snd_pcm_uframes_t frames_to_write = frames_total - frames_written_total;
            uint8_t* write_pos = current_frame_.frame->data[0] + frames_written_total * 2 * channels_;
            snd_pcm_sframes_t frames_written = snd_pcm_writei(handle_,write_pos,frames_to_write);
            if (frames_written < 0)
            {
                if (frames_written == -EPIPE)
                {
                    // (Underrun) 发生了！
                    std::cout << "ALSA Underrun! Recovering..." << std::endl;
                    snd_pcm_prepare(handle_);
                }
                else if (frames_written == -ESTRPIPE)
                {
                    // snd_pcm_resume(handle_); // 某些硬件不支持
                    snd_pcm_prepare(handle_);
                }
                else
                {
                    std::cout << "ALSA Write Error: " << snd_strerror(frames_written) << std::endl;
                    break;
                }
            }
            else if (frames_written > 0)
            {
                frames_written_total += frames_written;
            }
        }

        // pts是当前这个帧的开始播放时间，这样减去的话会音频超前。
        // 需要计算的是结束时间
        double current_time = current_frame_.pts;
        snd_pcm_sframes_t remain_samples;
        if(snd_pcm_delay(handle_,&remain_samples) >= 0)
        {
            current_time -= (remain_samples - current_frame_.frame->nb_samples) / (double)sample_rate_;
        }

        current_pts_.store(current_time, std::memory_order_release);
    }

    return 0;
}
double AudioOutputALSA::getAudioClock()
{
    double audio_clock = current_pts_.load(std::memory_order_acquire);

    return audio_clock;
}
