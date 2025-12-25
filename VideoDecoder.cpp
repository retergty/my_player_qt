#include "VideoDecoder.h"
#include <iostream>
#include <thread>

// 在 VideoDecoder.cpp 顶部或其他合适位置
enum AVPixelFormat VideoDecoder::get_hw_format(AVCodecContext *ctx, const enum AVPixelFormat *pix_fmts)
{
    const enum AVPixelFormat *p;

    // 1. 获取我们要使用的硬件类型
    // 我们在 init 里创建了 hw_device_ctx，它存储在 ctx->hw_device_ctx 中
    // 我们需要解析它到底是什么类型 (比如 DXVA2)
    AVHWDeviceType type = AV_HWDEVICE_TYPE_NONE;
    if (ctx->hw_device_ctx) {
        AVHWDeviceContext *device_ctx = (AVHWDeviceContext*)ctx->hw_device_ctx->data;
        type = device_ctx->type;
    } else {
        // 如果没有硬件上下文，说明 init 失败了或者没走硬解，直接回退软件
        std::cout << "No HW device context found, fallback to software." << std::endl;
        return avcodec_default_get_format(ctx, pix_fmts);
    }

    // 2. 遍历 FFmpeg 提供的候选格式列表
    for (p = pix_fmts; *p != -1; p++) {

        // 3. 检查这个格式是否属于我们初始化的硬件类型
        for (int i = 0;; i++) {
            // 获取解码器的第 i 个硬件配置
            const AVCodecHWConfig *config = avcodec_get_hw_config(ctx->codec, i);
            if (!config) break; // 找完了

            // 核心判断：
            // A. 格式必须匹配当前遍历到的 p
            // B. 硬件设备类型必须匹配我们 init 里的 type (比如 AV_HWDEVICE_TYPE_DXVA2)
            // C. 必须支持通过 device_ctx 传递 (AV_CODEC_HW_CONFIG_METHOD_HW_DEVICE_CTX)
            if (config->pix_fmt == *p &&
                config->device_type == type &&
                (config->methods & AV_CODEC_HW_CONFIG_METHOD_HW_DEVICE_CTX))
            {
                // 找到了！这就是我们要的那个“对”的格式
                // 比如我们 init 了 DXVA2，这里就会准确返回 AV_PIX_FMT_DXVA2_VLD
                // 而会自动跳过 CUDA 或 VDPAU
                return *p;
            }
        }
    }

    // 4. 如果遍历完都没找到匹配的，回退到软件解码
    std::cerr << "Failed to get supported HW surface format, fallback to software." << std::endl;
    return avcodec_default_get_format(ctx, pix_fmts);
}

int VideoDecoder::init(PacketQueue* packet_q,FrameQueue* frame_q, AVStream* vedio_stream,AVCodecParameters* codec_parm)
{
    packet_q_ = packet_q;
    frame_q_ = frame_q;
    stream_ = vedio_stream;

    int ret = 0;

    avctx_ = avcodec_alloc_context3(NULL);
    frame_ = av_frame_alloc();
    filter_frame_ = av_frame_alloc();

    if (!avctx_)
        return AVERROR(ENOMEM);

    ret = avcodec_parameters_to_context(avctx_, codec_parm);

    if(ret < 0)
        return ret;

    codec_ = avcodec_find_decoder(avctx_->codec_id);

    if (!codec_)
    {
        av_log(NULL, AV_LOG_WARNING,
               "No decoder could be found for codec %s\n", avcodec_get_name(avctx_->codec_id));
        ret = AVERROR(EINVAL);
        return ret;
    }
    std::cout << "coderc " << codec_->name << std::endl;

    enum AVHWDeviceType type = AV_HWDEVICE_TYPE_CUDA;

    // 检查解码器是否支持该硬件
    bool hw_supported = false;
    for (int i = 0;; i++) {
        const AVCodecHWConfig *config = avcodec_get_hw_config(codec_, i);
        if (!config) break;
        if (config->methods & AV_CODEC_HW_CONFIG_METHOD_HW_DEVICE_CTX &&
            config->device_type == type) {
            hw_supported = true;
            hw_pix_fmt_ = config->pix_fmt; // 记录对应的像素格式 (如 AV_PIX_FMT_DXVA2_VLD)
            break;
        }
    }
    hw_supported = false;
    if (hw_supported) {
        std::cout << "hardware support" << std::endl;
        // 创建硬件设备上下文
        ret = av_hwdevice_ctx_create(&hw_device_ctx_, type, nullptr, nullptr, 0);
        if (ret < 0) {
            std::cerr << "Failed to create HW device context" << std::endl;
            // 失败了不返回错误，而是继续尝试用软解
        } else {
            // 将硬件上下文绑定到解码器上下文
            avctx_->hw_device_ctx = av_buffer_ref(hw_device_ctx_);

            // 设置格式协商回调
            avctx_->get_format = get_hw_format;

            std::cout << "Hardware Decoding Enabled: " << av_hwdevice_get_type_name(type) << std::endl;
        }
    } else {
        std::cout << "Decoder does not support this HW type, fallback to Software." << std::endl;
    }

    avctx_->thread_count = 0;

    ret = avcodec_open2(avctx_, codec_, nullptr);
    if(ret < 0)
        std::cout << "init fail in " << __LINE__ << std::endl;

    return 0;
}
int VideoDecoder::run()
{
    while (!should_exit_)
    {
        // 循环调用 decodePacket
        // 这里的逻辑是：
        // 1. 尝试从解码器收帧 (Receive)
        // 2. 如果收不到 (EAGAIN)，就去队列拿包喂给解码器 (Send)
        // 3. 只要队列满了，push 就会阻塞，线程自动休眠

        int ret = decodePacket();

        if (ret < 0 && ret != AVERROR(EAGAIN)) {
            // 出错或 EOF，稍微休息一下防止死循环空转
            // 实际项目中可能需要处理 EOF 逻辑
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
    }
    return 0;
}

int VideoDecoder::decodePacket()
{
    int ret = 0;

    ret = avcodec_receive_frame(avctx_, frame_);

    if (ret == 0)
    {
        AVFrame* final_frame = nullptr;

        // 判断这一帧是不是硬件格式
        if (frame_->format == hw_pix_fmt_) {
            // 这是一个硬件帧 (在显存里)，不能直接渲染(除非你有复杂的互操作逻辑)
            // 我们需要把它"下载"回 CPU 内存 (System Memory)

            AVFrame* sw_frame = av_frame_alloc();

            // 核心函数：把显存数据拷贝到内存
            ret = av_hwframe_transfer_data(sw_frame, frame_, 0);
            if (ret < 0) {
                std::cerr << "Error transferring the data to system memory" << std::endl;
                av_frame_free(&sw_frame);
                return ret;
            }

            // 此时 sw_frame 是 YUV420P (NV12 或 YUV420P)
            // 拷贝 PTS 等信息
            sw_frame->pts = frame_->pts;
            sw_frame->pkt_dts = frame_->pkt_dts;
            sw_frame->pkt_duration = frame_->pkt_duration;
            sw_frame->best_effort_timestamp = frame_->best_effort_timestamp;

            final_frame = sw_frame; // 接下来的逻辑用 sw_frame
        }
        else {
            AVFrame* sw_frame = av_frame_alloc();
            av_frame_move_ref(sw_frame, frame_);
            final_frame = sw_frame;
        }

        // 1. 计算 PTS (转换为秒)
        double pts_seconds = 0.0;
        if (final_frame->best_effort_timestamp != AV_NOPTS_VALUE) {
            pts_seconds = final_frame->best_effort_timestamp * av_q2d(stream_->time_base);
        }

        double duration_seconds = 0.0;
        if (final_frame->pkt_duration > 0) {
            duration_seconds = final_frame->pkt_duration * av_q2d(stream_->time_base);
        }

        Frame frame_item;

        AVFrame* new_frame = av_frame_alloc();
        av_frame_move_ref(new_frame, final_frame);

        frame_item.frame.reset(new_frame);
        frame_item.pts = pts_seconds;
        frame_item.duration = duration_seconds;
        frame_item.width = new_frame->width;
        frame_item.height = new_frame->height;
        frame_item.format = new_frame->format;

        frame_q_->push(std::move(frame_item));

        return 0; // 成功产出
    }

    if (ret == AVERROR(EAGAIN)) {

        packet_ = packet_q_->pop();

        if (!packet_) {
            return -1;
        }

        // 发送给解码器
        ret = avcodec_send_packet(avctx_, packet_.get());

        packet_.reset();

        if (ret < 0) {
            std::cerr << "Video send packet error: " << ret << std::endl;
            return ret;
        }

        return AVERROR(EAGAIN);
    }
    return ret; // 其他错误或 EOF
}

VideoDecoder::~VideoDecoder()
{
    if (avctx_) avcodec_free_context(&avctx_);
    if (frame_) av_frame_free(&frame_);
}
