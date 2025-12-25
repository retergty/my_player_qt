#include "AudioOutput.h"
#include <iostream>
#include <thread>

using namespace std::chrono_literals;

AudioOutput::AudioOutput(QObject *parent)
    : QIODevice(parent)
{
}

AudioOutput::~AudioOutput()
{
    if (audio_sink_) audio_sink_->stop();
    close();
}
// AudioOutput.cpp
qint64 AudioOutput::bytesAvailable() const
{
    qint64 bytes = QIODevice::bytesAvailable();
    if (frame_queue_) {
        // 假设每帧 20ms 数据 (44100 * 2byte * 2channel * 0.02 ~= 3500)
        bytes += frame_queue_->size() * 3528;
        //qDebug() << "frame queue size " << frame_queue_->size();
    }

    // 【保活策略】
    // 如果队列真的空了，我们依然返回一个“最小读取单元”（例如 1 帧的大小）。
    // 这样 QAudioSink 会认为有数据，进而调用 readData。
    // 然后我们在 readData 里填 0 (静音)，从而防止 Sink 进入 Idle 停止状态。
    if (bytes == 0) {
        // 返回一个足够大的值让 Sink 乐意来读
        return 4096;
    }

    return bytes;
}
bool AudioOutput::init(FrameQueue* queue, int sampleRate, int channels)
{
    frame_queue_ = queue;

    // 1. 设置格式 (必须 match 解码器 Filter 输出!)
    // 通常是 S16LE (Int16), 44100Hz, Stereo
    format_.setSampleRate(sampleRate);
    format_.setChannelCount(channels);
    format_.setSampleFormat(QAudioFormat::Int16);

    QAudioDevice info = QMediaDevices::defaultAudioOutput();
    if (!info.isFormatSupported(format_)) {
        qWarning() << "Audio format not supported!";
        return false;
    }

    // 2. 创建 Sink
    if (audio_sink_) delete audio_sink_;
    audio_sink_ = new QAudioSink(info, format_, this);

    // 【新增调试代码】连接状态改变信号
    connect(audio_sink_, &QAudioSink::stateChanged, this, [](QAudio::State state){
        qDebug() << "Audio Sink State Changed:" << state;
        if (state == QAudio::IdleState) {
            qDebug() << "Audio is Idle (No data or finished)";
        } else if (state == QAudio::StoppedState) {
            qDebug() << "Audio Stopped (Error or manual stop)";
        } else if (state == QAudio::ActiveState) {
            qDebug() << "Audio is Playing (Active)";
        }
    });

    // AudioOutput.cpp -> init()
    if (!open(QIODevice::ReadOnly)) {
        qWarning() << "Failed to open AudioOutput QIODevice!";
        return false;
    }

    return true;
}
bool AudioOutput::isSequential() const
{
    return true;
}
void AudioOutput::play()
{
    if (audio_sink_) {
        // start(this) 会触发 Qt 不断回调 readData
        audio_sink_->start(this);
    }
}

void AudioOutput::stop()
{
    if (audio_sink_) audio_sink_->stop();
    close();
    // 清理缓存的帧
    current_frame_ = Frame();
    current_frame_data_size_ = 0;
    current_frame_offset_ = 0;
}

void AudioOutput::setVolume(double volume)
{
    if (audio_sink_) audio_sink_->setVolume(volume);
}

// =========================================================
// 【核心逻辑】声卡要饭函数
// =========================================================
qint64 AudioOutput::readData(char *data, qint64 maxlen)
{
    qint64 total_read = 0; // 已经填入 data 的字节数
    const int ALIGNMENT = 4;
    // 循环填充，直到填满 maxlen，或者队列空了
    while (total_read < maxlen)
    {
        // 1. 如果当前帧已经播完了 (或者还没开始)
        if (!current_frame_.frame || current_frame_offset_ >= current_frame_data_size_)
        {
            // 尝试从队列取新的一帧
            // 注意：这里用非阻塞 pop 或者带超时的 pop 比较好
            // 如果你的 pop 是死等，可能会卡住音频线程 (导致 UI 无响应或爆音)
            // 这里假设你的 pop 是阻塞的，但队列有 abort 机制
            current_frame_ = frame_queue_->pop_no_wait();
            // 如果取出来是空的 (队列 abort 或 flush)
            if (!current_frame_.frame) {
                // 填入静音数据 (0)，保持流不断，防止爆音
                qDebug() << "Underrun! Filling silence...";
                memset(data + total_read, 0, maxlen - total_read);
                return maxlen; // 假装填满了
            }

            // 重置偏移量
            current_frame_offset_ = 0;

            current_frame_data_size_ = current_frame_.frame->nb_samples * 2 * 2;

            // 【关键】更新音频时钟
            // 拿到新的一帧，说明声音播放到了这一帧的时间

            current_pts_us.store(current_frame_.pts * 1e9,std::memory_order_release);
        }

        // 2. 计算当前帧还剩多少数据没搬
        int bytes_left_in_frame = current_frame_data_size_ - current_frame_offset_;

        // 3. 计算这次能搬多少 (取 min)
        // 要么搬完这一帧，要么填满 maxlen
        int bytes_to_copy = std::min((int)(maxlen - total_read), bytes_left_in_frame);

        bytes_to_copy = bytes_to_copy - (bytes_to_copy % ALIGNMENT);
        // 3. 如果对齐后变成 0 了 (说明 maxlen 给的空间太小，连一个采样都放不下)，直接 break
        if (bytes_to_copy == 0) {
            break;
        }
        // 4. 搬运内存
        // data + total_read: 目标地址 (接着上次搬的位置)
        // frame->data[0] + offset: 源地址 (接着上次读的位置)
        uint8_t* src = current_frame_.frame->data[0] + current_frame_offset_;
        memcpy(data + total_read, src, bytes_to_copy);

        // 5. 更新游标
        total_read += bytes_to_copy;
        current_frame_offset_ += bytes_to_copy;

        // 进阶：在这里也可以微调 audio_clock_，加上已读字节对应的时间偏移
    }
    return total_read;
}

double AudioOutput::getAudioClock()
{
    double current_pts = current_pts_us.load(std::memory_order_acquire) * 1e-9;
    return current_pts;
}
