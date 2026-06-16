// 测试：比较运算符
// 黑盒测试，只测公开接口

#include "myposit.hpp"
#include <cstdio>

static int failed = 0;

#define CHECK(cond, msg) do { \
    if (!(cond)) { \
        std::printf("  FAIL: %s\n", msg); \
        ++failed; \
    } \
} while(0)

// 相等性：同值必等，不同值必不等
static void test_equality()
{
    using P = myposit::posit32;

    CHECK( P::zero() == P::zero(),   "zero == zero" );
    CHECK( P::inf()  == P::inf(),    "inf == inf" );
    CHECK( P::maxpos() == P::maxpos(), "maxpos == maxpos" );
    CHECK( P::minpos() == P::minpos(), "minpos == minpos" );

    CHECK(!(P::zero() == P::inf()),  "zero != inf" );
    CHECK(!(P::minpos() == P::zero()), "minpos != zero" );
}

// 排序（有符号）：inf < -maxpos < -minpos < zero < minpos < maxpos
static void test_ordering()
{
    using P = myposit::posit32;

    CHECK( P::zero()   < P::minpos(),  "zero < minpos" );
    CHECK( P::minpos() < P::maxpos(),  "minpos < maxpos" );
    CHECK( P::inf()    < P::zero(),    "inf < zero" );
    CHECK( P::inf()    < P::minpos(),  "inf < minpos" );

    CHECK( P::maxpos() > P::minpos(),  "maxpos > minpos" );
    CHECK( P::minpos() > P::zero(),    "minpos > zero" );
    CHECK( P::zero()   > P::inf(),     "zero > inf" );

    CHECK( P::zero()  <= P::minpos(),  "zero <= minpos" );
    CHECK( P::inf()   >= P::inf(),     "inf >= inf" );
}

// 16 位 posit 同样满足排序性质
static void test_posit16_comparison()
{
    using P = myposit::posit16;

    CHECK( P::zero() < P::minpos(),  "p16 zero < minpos" );
    CHECK( P::inf()  < P::zero(),    "p16 inf < zero" );
    CHECK( P::minpos() < P::maxpos(), "p16 minpos < maxpos" );
}

// 不同位宽各自满足 zero < minpos < maxpos
static void test_multisize()
{
    using P8  = myposit::posit8;
    using P16 = myposit::posit16;
    using P32 = myposit::posit32;

    CHECK( P8::zero()  < P8::minpos(),  "p8 zero < minpos" );
    CHECK( P8::maxpos() > P8::zero(),  "p8 maxpos > zero" );
    CHECK( P16::zero() < P16::minpos(), "p16 zero < minpos" );
    CHECK( P32::maxpos() > P32::zero(), "p32 maxpos > zero" );
}

int main()
{
    std::printf("=== test_comparison ===\n");

    test_equality();
    test_ordering();
    test_posit16_comparison();
    test_multisize();

    if (failed)
        std::printf("FAILED: %d checks\n", failed);
    else
        std::printf("ALL PASSED\n");

    return failed ? 1 : 0;
}
