#include "VideoWidget.h"
#include <QDebug>

// ==========================================================
// 顶点着色器 (Vertex Shader)
// 作用：告诉 GPU 画在屏幕的哪里（画满整个窗口）
// ==========================================================
static const char *vertexShaderSource = R"(
    attribute vec4 vertexIn;    // 顶点坐标
    attribute vec2 textureIn;   // 纹理坐标
    varying vec2 textureOut;    // 传给片段着色器的坐标
    void main(void) {
        gl_Position = vertexIn;
        textureOut = textureIn;
    }
)";
// ==========================================================
// 片段着色器 (Fragment Shader)
// 作用：每个像素如何计算颜色 (YUV -> RGB 公式)
// ==========================================================
static const char *fragmentShaderSource = R"(
    varying vec2 textureOut;
    uniform sampler2D tex_y; // Y 纹理
    uniform sampler2D tex_u; // U 纹理
    uniform sampler2D tex_v; // V 纹理
    void main(void) {
        vec3 yuv;
        vec3 rgb;
        // 读取纹理数据
        yuv.x = texture2D(tex_y, textureOut).r;
        yuv.y = texture2D(tex_u, textureOut).r - 0.5;
        yuv.z = texture2D(tex_v, textureOut).r - 0.5;

        // BT.601 转换公式 (标准视频)
        rgb = mat3( 1,       1,         1,
                    0,       -0.39465,  2.03211,
                    1.13983, -0.58060,  0) * yuv;

        gl_FragColor = vec4(rgb, 1);
    }
)";
VideoWidget::VideoWidget(QWidget *parent) : QOpenGLWidget(parent)
{
}
VideoWidget::~VideoWidget()
{
    makeCurrent(); // 析构时必须切换上下文
    if (textureIds[0]) glDeleteTextures(3, textureIds);
    if (vboId) glDeleteBuffers(1, &vboId);
    delete program_;
    doneCurrent();
}
void VideoWidget::initializeGL()
{
    initializeOpenGLFunctions();

    // 编译并链接 Shader
    program_ = new QOpenGLShaderProgram(this);
    program_->addShaderFromSourceCode(QOpenGLShader::Vertex, vertexShaderSource);
    program_->addShaderFromSourceCode(QOpenGLShader::Fragment, fragmentShaderSource);
    program_->link();

    // 准备顶点数据 (全屏矩形)
    // 格式: x, y (顶点) + u, v (纹理)
    static const GLfloat vertices[] = {
        // 顶点坐标(全屏)   // 纹理坐标(翻转Y轴以适应视频方向)
        -1.0f, -1.0f,      0.0f, 1.0f,  // 左下
        1.0f, -1.0f,      1.0f, 1.0f,  // 右下
        -1.0f,  1.0f,      0.0f, 0.0f,  // 左上
        1.0f,  1.0f,      1.0f, 0.0f   // 右上
    };

    // 创建并绑定 VAO (开始录制状态)
    m_vao.create();
    m_vao.bind();

    // 创建 VBO (显存)
    glGenBuffers(1, &vboId);
    glBindBuffer(GL_ARRAY_BUFFER, vboId);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);

    // 设置属性
    int vertexLoc = program_->attributeLocation("vertexIn");
    int textureLoc = program_->attributeLocation("textureIn");

    program_->bind();
    program_->enableAttributeArray(vertexLoc);
    program_->enableAttributeArray(textureLoc);

    // 步长是 4个float (2个顶点 + 2个纹理)
    program_->setAttributeBuffer(vertexLoc, GL_FLOAT, 0, 2, 4 * sizeof(GLfloat));
    program_->setAttributeBuffer(textureLoc, GL_FLOAT, 2 * sizeof(GLfloat), 2, 4 * sizeof(GLfloat));
    program_->release();

    m_vao.release();

    // 生成 3 个纹理对象
    glGenTextures(3, textureIds);
    for(int i=0; i<3; i++) {
        glBindTexture(GL_TEXTURE_2D, textureIds[i]);
        // 设置纹理过滤 (线性插值)
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        // 设置纹理环绕 (防止边缘伪影)
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }
}
void VideoWidget::resizeGL(int w, int h)
{
    glViewport(0, 0, w, h);
}
void VideoWidget::paintGL()
{
    // 1. 锁定数据
    std::unique_lock<std::mutex> lock(mtx_);

    if (!current_frame_.frame) {
        // 如果没有帧，刷黑背景
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        return;
    }

    AVFrame* frame = current_frame_.frame.get();

    program_->bind();

    // 2. 上传 Y 平面
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, textureIds[0]);
    // 【重要】处理字节对齐。如果 linesize != width，这里需要特殊处理
    // 简单起见，我们设为 1 字节对齐，防止崩溃。
    // 如果画面歪斜，需要用 GL_UNPACK_ROW_LENGTH (需要 OpenGL 3.3+)
    glPixelStorei(GL_UNPACK_ROW_LENGTH, frame->linesize[0]);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_LUMINANCE,
                 frame->linesize[0], // 为了防止歪斜，这里暂时用 linesize 作为宽，显示时可能会有一点黑边
                 frame->height, 0, GL_LUMINANCE, GL_UNSIGNED_BYTE, frame->data[0]);

    // 3. 上传 U 平面
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, textureIds[1]);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, frame->linesize[1]);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_LUMINANCE,
                 frame->linesize[1],
                 frame->height / 2, 0, GL_LUMINANCE, GL_UNSIGNED_BYTE, frame->data[1]);

    // 4. 上传 V 平面
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, textureIds[2]);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, frame->linesize[2]);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_LUMINANCE,
                 frame->linesize[2],
                 frame->height / 2, 0, GL_LUMINANCE, GL_UNSIGNED_BYTE, frame->data[2]);

    // 5. 设置 Uniform
    program_->setUniformValue("tex_y", 0);
    program_->setUniformValue("tex_u", 1);
    program_->setUniformValue("tex_v", 2);

    {
        QOpenGLVertexArrayObject::Binder vaoBinder(&m_vao); // 构造函数bind，析构函数release
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    }

    program_->release();
}
// 这个函数在同步线程被调用
void VideoWidget::display(Frame frame)
{
    {
        std::unique_lock<std::mutex> lock(mtx_);
        // 移动赋值：VideoWidget 接管 AVFrame 的所有权
        // 旧的 frame 会在这里被自动析构
        current_frame_ = std::move(frame);
    }

    // 触发 GUI 线程重绘 (异步)
    update();
}
