#include "VideoSync.h"
#include <thread>
#include <iostream>
#include <chrono>
using namespace std::chrono_literals;

int VedioSync::init(FrameQueue* vedio_q,VideoWidget* vedio_widght,AudioOutputALSA* audio_output)
{
    vedio_q_ = vedio_q;
    vedio_widget_ = vedio_widght;
    audio_output_ = audio_output;

    return 0;
}
void VedioSync::run()
{
    auto start_time = std::chrono::steady_clock::now();
    auto last_time = start_time;
    while (!should_exit_) {
        while (vedio_q_->size() < 5) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }

        Frame frame = vedio_q_->pop_no_wait();

        // 检查是否取到了有效帧 (处理 abort 情况)
        if (!frame.frame) {
            if (should_exit_) break;
            std::this_thread::sleep_for(10ms);
            continue;
        }
        if(first_frame_)
        {
            first_frame_ = false;
            start_time = std::chrono::steady_clock::now();
            last_time = start_time;
            clock_.reset(0,1);
        }

        // 2. 获取基准时间 (音频时钟)
        double audio_clock = audio_output_->getAudioClock();
        auto now_time = std::chrono::steady_clock::now();
        double video_pts = frame.pts;
        // 3. 计算时间差
        //double diff = video_pts -(now_time - start_time).count()/1e9;
        clock_.predict((now_time - last_time).count()/1e9);
        clock_.update(audio_clock);
        last_time = now_time;
        double diff = video_pts - clock_.getState();

        if (diff > 0.01) {
            int64_t wait_us = (int64_t)((diff-0.01) * 1000000);
            if (wait_us > 1000000) wait_us = 1000000;
            av_usleep(wait_us);

            vedio_widget_->display(std::move(frame));
        }
        else if (diff < -0.05) {
            qDebug() << "Drop frame! Late by:" << diff;
            qDebug() << "clock " <<  clock_.getState();
            qDebug() << "audio_clock" << audio_clock;

            if(frame.frame->key_frame)
            {
                // key frame, display
                vedio_widget_->display(std::move(frame));
            }
            continue;
        }
        else {
            vedio_widget_->display(std::move(frame));
        }
    }

    return;
}
