#ifndef AUDIOOUTPUT_H
#define AUDIOOUTPUT_H

#include <QObject>
#include <QAudioSink>
#include <QMediaDevices>
#include <QIODevice>
#include <QDebug>
#include <QFile>
#include "SpscQueue.h" // 你的帧队列头文件

class AudioOutput : public QIODevice
{
    Q_OBJECT

public:
    explicit AudioOutput(QObject *parent = nullptr);
    ~AudioOutput() override;

    // 1. 初始化：设置采样率、声道等 (必须与 AudioDecoder 输出一致)
    bool init(FrameQueue* queue, int sampleRate, int channels);

    // 2. 控制播放
    void play();
    void stop();
    void setVolume(double volume); // 0.0 - 1.0

    // 3. 【核心】获取当前音频时钟 (秒)
    // 视频同步线程会疯狂调用这个函数
    double getAudioClock();

protected:
    // 4. 【核心】Qt 声卡回调：索要数据
    // data: 目标缓冲区地址
    // maxlen: 声卡想要多少字节
    qint64 readData(char *data, qint64 maxlen) override;

    // 我们是只读设备，不需要 writeData
    qint64 writeData(const char *data, qint64 len) override { return 0; }
    qint64 bytesAvailable() const override;
    bool isSequential() const override;
private:
    FrameQueue* frame_queue_{nullptr};
    QAudioSink* audio_sink_{nullptr};
    QAudioFormat format_;

    // 缓存当前正在播放的那一帧
    // 因为声卡可能一次只要半帧数据，我们需要把剩下半帧存着下次给
    Frame current_frame_;

    // 这一帧我们已经读了多少字节
    int current_frame_offset_{0};

    // 当前数据的总大小 (linesize)
    int current_frame_data_size_{0};

    std::atomic_uint64_t current_pts_us{0};
};
#endif // AUDIOOUTPUT_H
