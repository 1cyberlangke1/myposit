// 测试：特殊值构造与判定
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

// zero 的 iszero、signbit、isinf 均为 false
static void test_zero()
{
    auto z = myposit::posit32::zero();
    CHECK( z.iszero(),            "posit32 zero iszero" );
    CHECK(!z.signbit(),           "posit32 zero signbit" );
    CHECK(!z.isinf(),             "posit32 zero isinf" );

    auto z16 = myposit::posit16::zero();
    CHECK( z16.iszero(),          "posit16 zero iszero" );

    auto z8 = myposit::posit8::zero();
    CHECK( z8.iszero(),           "posit8 zero iszero" );

    // 多字
    using p130 = myposit::posit<130, 3>;
    auto z130 = p130::zero();
    CHECK( z130.iszero(),         "posit<130,3> zero iszero" );
}

// inf 的 isinf、signbit 均为 true
static void test_inf()
{
    auto i = myposit::posit32::inf();
    CHECK( i.isinf(),             "posit32 inf isinf" );
    CHECK( i.signbit(),           "posit32 inf signbit" );

    auto i16 = myposit::posit16::inf();
    CHECK( i16.isinf(),           "posit16 inf isinf" );
    CHECK( i16.signbit(),         "posit16 inf signbit" );

    using p130 = myposit::posit<130, 3>;
    auto i130 = p130::inf();
    CHECK( i130.isinf(),          "posit<130,3> inf isinf" );
    CHECK( i130.signbit(),        "posit<130,3> inf signbit" );
}

// maxpos 为正，最大有限值
static void test_maxpos()
{
    auto mx = myposit::posit32::maxpos();
    CHECK(!mx.signbit(),          "posit32 maxpos signbit" );
    CHECK(!mx.isinf(),            "posit32 maxpos isinf" );
    CHECK(!mx.iszero(),           "posit32 maxpos iszero" );
    CHECK( mx > myposit::posit32::zero(), "posit32 maxpos > zero" );

    using p130 = myposit::posit<130, 3>;
    auto mx130 = p130::maxpos();
    CHECK(!mx130.signbit(),       "posit<130,3> maxpos signbit" );
    CHECK( mx130 > p130::zero(),  "posit<130,3> maxpos > zero" );
}

// minpos 为正，最小正数
static void test_minpos()
{
    auto mn = myposit::posit32::minpos();
    CHECK(!mn.signbit(),          "posit32 minpos signbit" );
    CHECK(!mn.isinf(),            "posit32 minpos isinf" );
    CHECK(!mn.iszero(),           "posit32 minpos iszero" );
    CHECK( mn > myposit::posit32::zero(), "posit32 minpos > zero" );
    CHECK( myposit::posit32::maxpos() > mn, "posit32 maxpos > minpos" );

    using p130 = myposit::posit<130, 3>;
    auto mn130 = p130::minpos();
    CHECK( mn130 > p130::zero(),  "posit<130,3> minpos > zero" );
    CHECK( p130::maxpos() > mn130, "posit<130,3> maxpos > minpos" );
}

int main()
{
    std::printf("=== test_special_values ===\n");

    test_zero();
    test_inf();
    test_maxpos();
    test_minpos();

    if (failed)
        std::printf("FAILED: %d checks\n", failed);
    else
        std::printf("ALL PASSED\n");

    return failed ? 1 : 0;
}
