#ifndef SPSCQUEUE_H
#define SPSCQUEUE_H
#include <queue>
#include <mutex>
#include <memory>
#include <condition_variable>
#include <chrono>

extern "C"
{
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/imgutils.h>
}

class FFmpegFrameDeleter
{
public:
    void operator()(AVFrame* frame)
    {
        if(frame != nullptr)
        {
            av_frame_free(&frame);
        }

    }
};

class FFmpegPacketDeleter
{
public:
    void operator()(AVPacket* packet)
    {
        if(packet != nullptr)
        {
            av_packet_free(&packet);
        }
    }
};

struct Frame
{
    std::unique_ptr<AVFrame,FFmpegFrameDeleter> frame{nullptr};
    int serial{0};
    double pts{0};        /* presentation timestamp for the frame */
    double duration{0};      /* estimated duration of the frame */
    int64_t pos{0};          /* byte position of the frame in the input file */
    int width{0};
    int height{0};
    int format{0};
    AVRational sar{0,1};
    int uploaded{0};
    int flip_v{0};
};

using PacketPtr = std::unique_ptr<AVPacket,FFmpegPacketDeleter>;

class PacketQueue
{
public:
    PacketQueue(const int capacity) : capacity_(capacity) {};

    int push(PacketPtr packetPtr)
    {
        //check space
        std::unique_lock<std::mutex> lock(mtx_);

        while(queue_.size() >= capacity_ && !abort_)
        {
            cv_.wait(lock);
        }

        if(abort_) return -1;

        queue_.push(std::move(packetPtr));

        cv_.notify_all();

        return 0;
    }

    PacketPtr pop()
    {
        //check empty
        std::unique_lock<std::mutex> lock(mtx_);

        while(queue_.empty() && !abort_)
        {
            cv_.wait(lock);
        }

        if(abort_) return nullptr;

        PacketPtr p = std::move(queue_.front());
        queue_.pop();

        cv_.notify_all();

        return std::move(p);
    }

    void abort()
    {
        std::unique_lock<std::mutex> lock(mtx_);
        abort_ = true;
        cv_.notify_all();
    }

    void flush()
    {
        std::unique_lock<std::mutex> lock(mtx_);

        std::queue<PacketPtr> empty;
        swap(queue_,empty);

        cv_.notify_all();
    }

    int size()
    {
        std::unique_lock<std::mutex> lock(mtx_);
        return queue_.size();
    }

private:
    std::mutex mtx_;
    std::condition_variable cv_;

    int capacity_;
    bool abort_{false};
    std::queue<PacketPtr> queue_;
};

class FrameQueue
{
public:
    FrameQueue(const int capacity) : capacity_(capacity) {};

    int push(Frame frame)
    {
        //check space
        std::unique_lock<std::mutex> lock(mtx_);

        while(queue_.size() >= capacity_ && !abort_)
        {
            cv_.wait(lock);
        }

        if(abort_) return -1;

        queue_.push(std::move(frame));

        cv_.notify_all();

        return 0;
    }

    Frame pop()
    {
        //check empty
        std::unique_lock<std::mutex> lock(mtx_);

        while(queue_.empty() && !abort_)
        {
            cv_.wait(lock);
        }

        if(abort_) return Frame();

        Frame p = std::move(queue_.front());
        queue_.pop();

        cv_.notify_all();

        return std::move(p);
    }
    Frame pop(const std::chrono::milliseconds& time_to_wait_ms)
    {
        //check empty
        std::unique_lock<std::mutex> lock(mtx_);

        std::chrono::time_point<std::chrono::steady_clock> dead_line = std::chrono::steady_clock::now() + time_to_wait_ms;

        while(queue_.empty() && !abort_)
        {
            if(cv_.wait_until(lock, dead_line) == std::cv_status::timeout)
                return Frame();
        }

        if(abort_) return Frame();

        Frame p = std::move(queue_.front());
        queue_.pop();

        cv_.notify_all();

        return std::move(p);
    }

    Frame pop_no_wait()
    {
        //check empty
        std::unique_lock<std::mutex> lock(mtx_);

        if(queue_.empty() || abort_)
        {
            return Frame();
        }

        Frame p = std::move(queue_.front());
        queue_.pop();

        cv_.notify_all();

        return std::move(p);
    }
    void abort()
    {
        std::unique_lock<std::mutex> lock(mtx_);
        abort_ = true;
        cv_.notify_all();
    }

    void flush()
    {
        std::unique_lock<std::mutex> lock(mtx_);

        std::queue<Frame> empty;
        swap(queue_,empty);

        cv_.notify_all();
    }
    int size()
    {
        std::unique_lock<std::mutex> lock(mtx_);
        return queue_.size();
    }
private:
    std::mutex mtx_;
    std::condition_variable cv_;

    int capacity_;
    bool abort_{false};
    std::queue<Frame> queue_;
};

#endif // SPSCQUEUE_H
