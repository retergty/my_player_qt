#ifndef KALMANCLOCK2D_H
#define KALMANCLOCK2D_H
#include <Eigen/Core>
class KalmanClock2D
{
public:
    static constexpr double Qx = 0.01;
    static constexpr double Qv = 0.001;
    static constexpr double R = 0.1;
    void predict(double u);
    void update(double z);
    void reset(double x, double v);
    double getState();
    KalmanClock2D() = default;
private:
    Eigen::Vector<double,2> x_{0,1};
    Eigen::Matrix<double,2,2> P_;
};

#endif // KALMANCLOCK2D_H
