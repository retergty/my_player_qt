#ifndef VIDEOWIDGETNV12_H
#define VIDEOWIDGETNV12_H

#include <QtOpenGLWidgets/QtOpenGLWidgets>
#include <mutex>
#include "SpscQueue.h"
#include <QOpenGLTexture>
#include <QOpenGLFunctions>
#include <QOpenGLShaderProgram>

class VideoWidgetNV12 : public QOpenGLWidget, protected QOpenGLFunctions
{
    Q_OBJECT
public:
    explicit VideoWidgetNV12(QWidget *parent = nullptr);
    ~VideoWidgetNV12() override;

    // 供外部（同步线程）调用
    // 使用 std::move 接收 Frame的所有权，确保数据在渲染期间有效
    void display(Frame frame);
protected:
    // OpenGL 标准流程
    void initializeGL() override;
    void resizeGL(int w, int h) override;
    void paintGL() override;

private:
    std::mutex mtx_;
    Frame current_frame_;

    QOpenGLShaderProgram * program_{nullptr};

    // Y, U, V 纹理 ID
    GLuint textureIds[3] = {0, 0, 0};

    // 顶点缓冲对象 (VBO) - 存储矩形顶点
    GLuint vboId = 0;

    QOpenGLVertexArrayObject m_vao; // 【新增】VAO 对象
    QOpenGLBuffer m_vbo;            // (可选) 建议也用 Qt 的类封装 VBO，比裸写 glGenBuffers 方便
};

#endif // VIDEOWIDGETNV12_H
