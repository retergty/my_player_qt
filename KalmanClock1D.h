#ifndef KALMANCLOCK1D_H
#define KALMANCLOCK1D_H

class KalmanClock1D
{
public:
    static constexpr double Q = 0.01;
    static constexpr double R = 1;
    void predict(double u);
    void update(double z);
    void reset(double x);
    double getState();
    KalmanClock1D() = default;
private:
    double x_{0};
    double P_{1};
};

#endif // KALMANCLOCK1D_H
