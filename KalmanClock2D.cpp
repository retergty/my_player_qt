#include "KalmanClock2D.h"

void KalmanClock2D::reset(double x, double v)
{
    x_(0) = x;
    x_(1) = v;
    return;
}


void KalmanClock2D::predict(double u)
{
    Eigen::Matrix2d F{{1,u},{0,1}};
    // forward predict
    x_ = (F * x_).eval();

    // P_k = F * P_{k-1} * F^T + Q
    Eigen::Matrix2d Q{{Qx,0},{0,Qv}};

    P_ = F * P_ * F.transpose() + Q;

}

void KalmanClock2D::update(double z)
{
    //backward update
    Eigen::Matrix<double,1,2> H;
    H(0,0) = 1;
    H(0,1) = 0;
    Eigen::Vector2d K = P_*H.transpose() / (P_(0,0) + R);

    x_ += K*(z - H * x_);

    // convariance
    P_ = (Eigen::Matrix2d::Identity() - K*H) * P_;
    return;
}
double KalmanClock2D::getState()
{
    return x_(0);
}
