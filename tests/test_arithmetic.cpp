// 测试：Posit 四则运算
// 黑盒测试，仅测公开接口

#include "myposit.hpp"
#include <cstdio>
#include <cmath>
#include <bit>
#include <array>
#include <cstring>

static int failed = 0;

#define CHECK(cond, msg) do { \
    if (!(cond)) { \
        std::printf("  FAIL: %s\n", msg); \
        ++failed; \
    } \
} while(0)

#define CHECK_CLOSE(a, b, rel, msg) do { \
    double va_ = (a); double vb_ = (b); \
    double diff_ = (va_ > vb_) ? (va_ - vb_) : (vb_ - va_); \
    double max_ = (va_ > vb_) ? va_ : vb_; \
    if (max_ < 0) max_ = -max_; \
    double rel_ = (max_ > 1e-300) ? diff_ / max_ : diff_; \
    if (rel_ > (rel)) { \
        std::printf("  FAIL: %s (%.10g op %.10g → %.10g, rel=%.2g)\n", msg, va_, vb_, diff_, rel_); \
        ++failed; \
    } \
} while(0)

// ════════════════════════════════════════════════════════════════
// 特殊值
// ════════════════════════════════════════════════════════════════

static void test_special()
{
    using p32 = myposit::posit32;

    // NaR
    auto nar = p32::inf();
    CHECK((nar + nar).isinf(),  "NaR + NaR → NaR");
    CHECK((nar - nar).isinf(),  "NaR - NaR → NaR");
    CHECK((nar * nar).isinf(),  "NaR * NaR → NaR");
    CHECK((nar / nar).isinf(),  "NaR / NaR → NaR");
    CHECK((nar + p32::zero()).isinf(), "NaR + 0 → NaR");
    CHECK((p32::zero() + nar).isinf(), "0 + NaR → NaR");
    CHECK((nar * p32::zero()).isinf(), "NaR * 0 → NaR");

    // Zero
    auto z = p32::zero();
    auto p1 = p32::from_double(1.0);
    CHECK((z + p1).to_double() == 1.0, "0 + 1 → 1");
    CHECK((p1 + z).to_double() == 1.0, "1 + 0 → 1");
    CHECK((z - p1).to_double() == -1.0, "0 - 1 → -1");
    CHECK((p1 - z).to_double() == 1.0, "1 - 0 → 1");
    CHECK((z * p1).iszero(), "0 * 1 → 0");
    CHECK((p1 * z).iszero(), "1 * 0 → 0");
    CHECK((z / p1).iszero(), "0 / 1 → 0");
}

// ════════════════════════════════════════════════════════════════
// 基本运算（通过 double 往返验证）
// ════════════════════════════════════════════════════════════════

static void test_basic_ops()
{
    using p32 = myposit::posit32;

    // 加减
    auto a = p32::from_double(1.5);
    auto b = p32::from_double(2.5);
    CHECK_CLOSE((a + b).to_double(), 4.0, 1e-6, "1.5 + 2.5 = 4.0");
    CHECK_CLOSE((b - a).to_double(), 1.0, 1e-6, "2.5 - 1.5 = 1.0");
    CHECK_CLOSE((a - b).to_double(), -1.0, 1e-6, "1.5 - 2.5 = -1.0");
    CHECK_CLOSE((a - a).to_double(), 0.0, 1e-15, "a - a = 0");

    // 乘法
    CHECK_CLOSE((a * b).to_double(), 3.75, 1e-6, "1.5 * 2.5 = 3.75");
    CHECK_CLOSE((a * a).to_double(), 2.25, 1e-6, "1.5 * 1.5 = 2.25");

    // 除法
    CHECK_CLOSE((b / a).to_double(), 1.6667, 1e-3, "2.5 / 1.5 ≈ 1.6667");
    CHECK_CLOSE((a / b).to_double(), 0.6, 1e-6, "1.5 / 2.5 = 0.6");

    // 负数
    auto na = -a;
    CHECK_CLOSE(na.to_double(), -1.5, 1e-15, "-(1.5) = -1.5");
    CHECK_CLOSE((na + b).to_double(), 1.0, 1e-6, "-1.5 + 2.5 = 1.0");
    CHECK_CLOSE((na * b).to_double(), -3.75, 1e-6, "-1.5 * 2.5 = -3.75");
    CHECK_CLOSE((a / na).to_double(), -1.0, 1e-15, "1.5 / -1.5 = -1.0");
    CHECK_CLOSE((-a).to_double(), -1.5, 1e-15, "unary -(1.5)");
    CHECK_CLOSE((-(-a)).to_double(), 1.5, 1e-15, "-(-1.5) = 1.5");
}

// ════════════════════════════════════════════════════════════════
// 幂次值
// ════════════════════════════════════════════════════════════════

static void test_powers()
{
    using p32 = myposit::posit32;

    for (int ea = -10; ea <= 10; ++ea) {
        for (int eb = -10; eb <= 10; ++eb) {
            double da = std::exp2(double(ea));
            double db = std::exp2(double(eb));
            auto pa = p32::from_double(da);
            auto pb = p32::from_double(db);

            // 加
            CHECK_CLOSE((pa + pb).to_double(), da + db, 1e-5, "pow2 add");
            // 减
            CHECK_CLOSE((pa - pb).to_double(), da - db, 1e-5, "pow2 sub");
            // 乘
            CHECK_CLOSE((pa * pb).to_double(), da * db, 1e-5, "pow2 mul");
            if (db != 0.0) {
                // 除
                CHECK_CLOSE((pa / pb).to_double(), da / db, 1e-5, "pow2 div");
            }
        }
    }
}

// ════════════════════════════════════════════════════════════════
// 复合赋值
// ════════════════════════════════════════════════════════════════

static void test_compound()
{
    using p32 = myposit::posit32;
    auto a = p32::from_double(3.0);
    auto b = p32::from_double(4.0);

    a += b;
    CHECK_CLOSE(a.to_double(), 7.0, 1e-6, "3 += 4 → 7");

    a = p32::from_double(10.0);
    a -= p32::from_double(3.0);
    CHECK_CLOSE(a.to_double(), 7.0, 1e-6, "10 -= 3 → 7");

    a = p32::from_double(3.0);
    a *= p32::from_double(4.0);
    CHECK_CLOSE(a.to_double(), 12.0, 1e-6, "3 *= 4 → 12");

    a = p32::from_double(12.0);
    a /= p32::from_double(3.0);
    CHECK_CLOSE(a.to_double(), 4.0, 1e-6, "12 /= 3 → 4");
}

// ════════════════════════════════════════════════════════════════
// 不同 posit 大小
// ════════════════════════════════════════════════════════════════

static void test_sizes()
{
    // posit8
    using p8 = myposit::posit8;
    auto a = p8::from_double(2.0);
    auto b = p8::from_double(3.0);
    CHECK_CLOSE((a + b).to_double(), 5.0, 1e-4, "p8 2+3");
    CHECK_CLOSE((a * b).to_double(), 6.0, 1e-4, "p8 2*3");
    CHECK_CLOSE((b / a).to_double(), 1.5, 1e-4, "p8 3/2");

    // posit16
    using p16 = myposit::posit16;
    auto c = p16::from_double(1.5);
    auto d = p16::from_double(0.5);
    CHECK_CLOSE((c + d).to_double(), 2.0, 1e-4, "p16 1.5+0.5");
    CHECK_CLOSE((c * d).to_double(), 0.75, 1e-4, "p16 1.5*0.5");

    // posit64
    using p64 = myposit::posit64;
    auto e = p64::from_double(1.0e10);
    auto f = p64::from_double(2.0e-10);
    CHECK_CLOSE((e + f).to_double(), 1.0e10, 1e-10, "p64 1e10+2e-10");
    CHECK_CLOSE((e * f).to_double(), 2.0, 1e-6, "p64 1e10*2e-10");
}

// ════════════════════════════════════════════════════════════════
// 边界值
// ════════════════════════════════════════════════════════════════

static void test_edge()
{
    using p32 = myposit::posit32;

    // 自运算
    auto one = p32::from_double(1.0);
    CHECK_CLOSE((one + one).to_double(), 2.0, 1e-15, "1+1=2");
    CHECK_CLOSE((one - one).to_double(), 0.0, 1e-15, "1-1=0");
    CHECK_CLOSE((one * one).to_double(), 1.0, 1e-15, "1*1=1");
    CHECK_CLOSE((one / one).to_double(), 1.0, 1e-15, "1/1=1");

    // 加法交换律
    auto two = p32::from_double(2.0);
    CHECK_CLOSE((one + two).to_double(), (two + one).to_double(), 1e-15, "commute +");

    // 乘法交换律
    CHECK_CLOSE((one * two).to_double(), (two * one).to_double(), 1e-15, "commute *");

    // minpos
    auto minp = p32::minpos();
    CHECK(!(minp * p32::from_double(2.0)).iszero(), "minpos * 2 ≠ 0");
    CHECK_CLOSE((minp / minp).to_double(), 1.0, 1e-6, "minpos/minpos=1");

    // NaR 除
    auto nar = p32::inf();
    CHECK((nar / p32::zero()).isinf(), "NaR/0=NaR");
    CHECK((p32::zero() / p32::zero()).isinf(), "0/0=NaR");

    // 除零
    CHECK((one / p32::zero()).isinf(), "1/0=NaR");
}

// ════════════════════════════════════════════════════════════════
// 主函数
// ════════════════════════════════════════════════════════════════

int main()
{
    std::printf("=== test_arithmetic ===\n");

    test_special();
    test_basic_ops();
    test_powers();
    test_compound();
    test_sizes();
    test_edge();

    if (failed)
        std::printf("FAILED: %d checks\n", failed);
    else
        std::printf("ALL PASSED\n");

    return failed ? 1 : 0;
}
