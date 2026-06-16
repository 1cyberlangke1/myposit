// 多字 Posit（512/1024/2048）随机化四则运算测试
#include "myposit.hpp"
#include <cstdio>
#include <cmath>
#include <random>

static int failed = 0;

template <size_t NB, size_t ES>
static void test_random(unsigned int seed, int rounds) {
  using P = myposit::posit<NB, ES>;
  std::printf("  -- posit<%zu,%zu> %d rounds seed=%d\n", NB, ES, rounds, seed);
  std::mt19937 rng(seed);
  std::uniform_real_distribution<double> dist(-1e6, 1e6);

  for (int i = 0; i < rounds; ++i) {
    double da, db;
    do { da = dist(rng); } while (std::fabs(da) < 0.001);
    do { db = dist(rng); } while (std::fabs(db) < 0.001);

    P a = P::from_double(da);
    P b = P::from_double(db);

    auto check = [&](const char* op, double got, double exp) {
      double denom = (std::fabs(exp) > 1.0) ? std::fabs(exp) : 1.0;
      if (std::fabs(got - exp) / denom >= 0.05) {
        std::printf("  FAIL: %s (%.6g %s %.6g = %.6g, expected %.6g)\n",
          op, a.to_double(), op, b.to_double(), got, exp);
        ++failed;
      }
    };

    check("+", (a + b).to_double(), da + db);
    check("-", (a - b).to_double(), da - db);
    check("*", (a * b).to_double(), da * db);
    check("/", (a / b).to_double(), da / db);
  }
}

int main()
{
    std::printf("=== test_multiword (randomized) ===\n");
    std::mt19937 rd_rng((std::random_device())());
    unsigned int seed = (unsigned int)rd_rng();
    test_random<512, 3>(seed, 500);
    test_random<1024, 4>(seed, 500);
    test_random<2048, 5>(seed, 500);
    if (failed)
        std::printf("FAILED: %d checks\n", failed);
    else
        std::printf("ALL PASSED\n");
    return failed ? 1 : 0;
}
