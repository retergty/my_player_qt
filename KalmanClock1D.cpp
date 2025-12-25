#include "KalmanClock1D.h"


void KalmanClock1D::predict(double u)
{
    // state update
    x_ = x_ + u;

    // covariance update
    P_ += Q;
}
void KalmanClock1D::update(double z)
{
    double K = P_ / (P_ + R);
    x_ = x_ + K*(z - x_);
    P_ = (1-K)*P_;

}
void KalmanClock1D::reset(double x)
{
    x_ = x;
    P_ = 1;
}
double KalmanClock1D::getState()
{
    return x_;
}
