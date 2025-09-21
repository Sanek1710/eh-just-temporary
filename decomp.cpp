

#include <cmath>
#include <cstdio>
#include <iostream>
#include <utility>

constexpr double pi = 3.14159265358979323846;

auto O(double x) {
  auto sn = sin(pi * x / 2);
  return sn * sn;
}

auto D(double x) { return pi * sin(pi * x) / 2; }

auto T(double x) { return pi * pi * cos(pi * x) / 2; }

auto eval(double x) {
  // val -> 0.5
  // val' -> sqrt(2) / 2

  double sn = sin(pi * x / 2);
  double cs = cos(pi * x / 2);

  double res = sn * sn;
  double dres = cs * sn * pi;

  return std::make_pair(res, dres);
}

double N = 1001323 * 2000003.;

auto f(double x) {
  double X = N / x;
  auto o = O(X);
  auto d = D(X);
  auto t = T(X);
  auto old_x = x;
  bool first = true;
  // while (fabs(t) > 0.001) {
  while (fabs(t) > 0.001 || first || old_x != x) {
    old_x = x;
    x += (d + pi / 2) / t;
    X = N / x;
    o = O(X);
    d = D(X);
    t = T(X);
    printf("%6.3f: %6.3f %6.3f \n", x, O(x), D(x));
    first = false;
  }
  return x;
}

int main(int argc, char* argv[]) {
  std::cout << "Hello"
            << "\n";

  const double m = 0.5;
  const double diff = O(m + 0.1) - O(m - 0.1);
  printf("%6.3f: %6.3f \n", m, diff);

  double x = 16;

  auto step = [](double& x) -> double {
    x = f(x);
    printf("%6.3f: %6.3f %6.3f \n", x, O(N / x), D(N / x));
    double df = O(N / (x + 0.1)) - O(N / (x - 0.1));
    printf("%6.3f: %6.3f \n\n", x, df);
    return df;
  };

  double l = sqrt(N) - 2;
  double ld = step(l);

  double r = N - 2;
  double rd = step(r);

  double n = (l + r) / 2;
  double nd = step(n);

  while (l < r) {
    double n = (l + r) / 2;
    double nd = step(n);
    if (nd > diff) {
      l = n;
      ld = nd;
    } else if (nd < diff) {
      r = n;
      rd = nd;
    }
  }

  // printf("%6.3f: %6.3f %6.3f \n", x, O(N/x), D(N/x));
  // x = f(16);
  // printf("%6.3f: %6.3f %6.3f \n", x, O(N/x), D(N/x));

  // printf("[%6.3f - %6.3f] %6.3f\n", O(0.4), O(0.6), O(0.6)-O(0.4));
  // printf("[%6.3f - %6.3f] %6.3f\n", O(N/x - 0.1), O(N/x + 0.1), O(N/(x +
  // 0.1))- O(N/(x - 0.1)));
  // // printf("[%6.3f - %6.3f] \n", O(0.4), O(0.6));

  return 0;
}