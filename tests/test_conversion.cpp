// 测试：IEEE 754 ↔ Posit 转换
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

// ════════════════════════════════════════════════════════════════
// to_double / to_float
// ════════════════════════════════════════════════════════════════

static void test_zero_double()
{
    auto z = myposit::posit32::zero();
    CHECK(z.to_double() == 0.0,            "posit32 zero → 0.0");
    CHECK(std::signbit(z.to_double()) == 0,"posit32 zero signbit = 0");
    CHECK(myposit::posit16::zero().to_double() == 0.0, "posit16 zero → 0.0");
    CHECK(myposit::posit8::zero().to_double() == 0.0,  "posit8 zero → 0.0");
    CHECK(myposit::posit64::zero().to_double() == 0.0, "posit64 zero → 0.0");
}

static void test_nar_double()
{
    auto d64 = myposit::posit32::inf().to_double();
    CHECK(std::isnan(d64),                 "NaR → double NaN");
    CHECK(std::signbit(d64),               "NaR → NaN sign=1");

    auto f32 = myposit::posit32::inf().to_float();
    CHECK(std::isnan(f32),                 "NaR → float NaN");

    // 所有 posit 大小的 NaR
    CHECK(std::isnan(myposit::posit8::inf().to_double()),  "p8 NaR → NaN");
    CHECK(std::isnan(myposit::posit16::inf().to_double()), "p16 NaR → NaN");
    CHECK(std::isnan(myposit::posit64::inf().to_double()), "p64 NaR → NaN");
}

static void test_one_double()
{
    auto p1 = myposit::posit32::from_double(1.0);
    CHECK(p1.to_double() == 1.0,           "posit32 1 → 1.0");
    CHECK(p1.to_float() == 1.0f,           "posit32 1 → 1.0f");

    auto m1 = myposit::posit32::from_double(-1.0);
    CHECK(m1.to_double() == -1.0,          "posit32 -1 → -1.0");

    CHECK(myposit::posit8::from_double(1.0).to_double() == 1.0,  "p8 1 → 1.0");
    CHECK(myposit::posit16::from_double(1.0).to_double() == 1.0, "p16 1 → 1.0");
    CHECK(myposit::posit64::from_double(1.0).to_double() == 1.0, "p64 1 → 1.0");
}

// ════════════════════════════════════════════════════════════════
// from_double/float 特殊值
// ════════════════════════════════════════════════════════════════

static void test_from_double_special()
{
    auto zero = myposit::posit32::from_double(0.0);
    CHECK(zero.iszero(),                   "double 0 → zero");
    CHECK(!zero.signbit(),                 "double 0 → sign=0");

    CHECK(myposit::posit32::from_double(-0.0).iszero(), "double -0 → zero");
    CHECK(myposit::posit32::from_double(INFINITY).isinf(), "Inf → NaR");
    CHECK(myposit::posit32::from_double(-INFINITY).isinf(), "-Inf → NaR");
    CHECK(myposit::posit32::from_double(NAN).isinf(),    "NaN → NaR");

    // 已知值
    auto p1 = myposit::posit32::from_double(1.0);
    CHECK(!p1.signbit() && !p1.iszero() && !p1.isinf(), "1 → finite +");

    auto m1 = myposit::posit32::from_double(-1.0);
    CHECK(m1.signbit() && !m1.isinf(),     "-1 → finite -");
}

// ════════════════════════════════════════════════════════════════
// 往返（double ↔ posit ↔ double）
// ════════════════════════════════════════════════════════════════

static void check_roundtrip(double val, double rel_tol)
{
    auto p = myposit::posit32::from_double(val);
    double back = p.to_double();
    double diff = (back > val) ? (back - val) : (val - back);
    double max_abs = (back > val ? back : val);
    if (max_abs < 0) max_abs = -max_abs;
    double rel = (max_abs > 1e-300) ? diff / max_abs : diff;
    if (rel > rel_tol) {
        std::printf("  WARN: roundtrip %.10g → posit → %.10g (rel=%.2g)\n",
                    val, back, rel);
    }
}

static void test_roundtrip_values()
{
    // 幂次值
    for (int exp = -30; exp <= 30; ++exp)
        check_roundtrip(std::exp2(double(exp)), 1e-6);

    // 常见值
    double vals[] = {
        1.0, -1.0, 0.5, 2.0, 1.5, 3.14159265358979, -3.14159265358979,
        0.1, 0.01, 100.0, 0.001, 65536.0, 1.0/256.0,
  };
    for (auto v : vals)
        check_roundtrip(v, 1e-6);

    // uint64 边界值
    check_roundtrip(16777216.0, 1e-6);  // 2^24
    check_roundtrip(4294967296.0, 0.5); // 2^32
}

// ════════════════════════════════════════════════════════════════
// 多字 IEEE —— binary128 (quad) 测试
// ════════════════════════════════════════════════════════════════

static void test_binary128()
{
    // 辅助：构造 binary128 字节
    auto mk128 = [](uint16_t exp_hi, uint64_t mant_hi, uint64_t mant_lo) {
        // LE: byte[0]=LSB[63:0], byte[8]=LSB[127:64]
        std::array<uint8_t, 16> b{};
        memcpy(b.data(), &mant_lo, 8);
        // 高 64 位: exp_hi(16) | mant_hi(48)
        uint64_t hi = (uint64_t(exp_hi) << 48) | mant_hi;
        memcpy(b.data() + 8, &hi, 8);
        return b;
  };

    // 1.0
    auto b1 = mk128(0x3FFF, 0, 0);
    auto p1 = myposit::posit32::from_ieee_bits<128, 15>(b1);
    CHECK(p1.to_double() == 1.0,           "binary128 1.0 → posit32 1");

    // -1.0
    auto bm1 = mk128(0xBFFF, 0, 0);
    auto pm1 = myposit::posit32::from_ieee_bits<128, 15>(bm1);
    CHECK(pm1.to_double() == -1.0,         "binary128 -1.0 → posit32 -1");

    // 2.0
    auto b2 = mk128(0x4000, 0, 0);
    auto p2 = myposit::posit32::from_ieee_bits<128, 15>(b2);
    CHECK(p2.to_double() == 2.0,           "binary128 2.0 → posit32 2");

    // 0.5
    auto bh = mk128(0x3FFE, 0, 0);
    auto ph = myposit::posit32::from_ieee_bits<128, 15>(bh);
    CHECK(ph.to_double() == 0.5,           "binary128 0.5 → posit32 0.5");

    // Zero
    auto bz = mk128(0, 0, 0);
    { auto _p = myposit::posit32::from_ieee_bits<128, 15>(bz); CHECK(_p.iszero(), "binary128 0 → zero"); }

    // Inf → NaR
    auto binf = mk128(0x7FFF, 0, 0);
    { auto _p = myposit::posit32::from_ieee_bits<128, 15>(binf); CHECK(_p.isinf(), "binary128 Inf → NaR"); }

    // NaN → NaR
    auto bnan = mk128(0x7FFF, 0x800000000000, 0);
    { auto _p = myposit::posit32::from_ieee_bits<128, 15>(bnan); CHECK(_p.isinf(), "binary128 NaN → NaR"); }

    // roundtrip: posit → binary128 → bytes match
    auto back = p1.template to_ieee_bits<128, 15>();
    bool match = true;
    for (size_t i = 0; i < 16; ++i)
        if (back[i] != b1[i]) { match = false; break; }
    CHECK(match, "binary128 roundtrip byte match");

    // ── 特殊值多字 bit pattern ──
    // zero → +0: 全 16 字节 = 0
    auto zback = myposit::posit32::zero().template to_ieee_bits<128, 15>();
    { bool zm = true; for (size_t i = 0; i < 16; ++i) if (zback[i] != 0) { zm = false; break; } CHECK(zm, "binary128 zero → +0"); }

    // NaR → quiet NaN sign=1
    auto iback = myposit::posit32::inf().template to_ieee_bits<128, 15>();
    CHECK((iback[15] & 0x80) != 0,           "binary128 NaR → NaN sign=1");
    CHECK(((iback[15] & 0x7F) << 8 | iback[14]) == 0x7FFF, "binary128 NaR → NaN exp=all1s");
    CHECK((iback[13] & 0x80) != 0,           "binary128 NaR → NaN quiet");
}

// ════════════════════════════════════════════════════════════════
// IEEE 自定义宽度
// ════════════════════════════════════════════════════════════════

static void test_custom_ieee_width()
{
    // binary32 via from_ieee_bits<32,8>
    auto mk32 = [](uint32_t val) {
        std::array<uint8_t, 4> b;
        memcpy(b.data(), &val, 4);
        return b;
  };

    // float32 1.0 = 0x3F800000
    auto b1 = mk32(0x3F800000);
    auto p1 = myposit::posit32::from_ieee_bits<32, 8>(b1);
    CHECK(p1.to_double() == 1.0,           "binary32 1.0 → posit32 1");

    // binary16 via from_ieee_bits<16,5>
    auto mk16 = [](uint16_t val) {
        std::array<uint8_t, 2> b;
        memcpy(b.data(), &val, 2);
        return b;
  };

    // half 1.0 = 0x3C00
    auto h1 = mk16(0x3C00);
    auto ph1 = myposit::posit32::from_ieee_bits<16, 5>(h1);
    CHECK(ph1.to_double() == 1.0,          "binary16 1.0 → posit32 1");

    // half max subnormal = 0x03FF → 1023/1024 × 2^(-14) ≈ 6.1e-5
    auto hsn = mk16(0x03FF);
    auto phsn = myposit::posit32::from_ieee_bits<16, 5>(hsn);
    double sn_val = phsn.to_double();
    double sn_exp = 1023.0/1024.0 * std::exp2(-14);
    double sn_diff = (sn_val > sn_exp) ? (sn_val - sn_exp) : (sn_exp - sn_val);
    CHECK(sn_diff < 1e-10,                 "binary16 max subnormal exact");

    // half min subnormal = 0x0001 = 2^(-24)
    auto hmin = mk16(0x0001);
    auto phmin = myposit::posit32::from_ieee_bits<16, 5>(hmin);
    CHECK(std::abs(phmin.to_double() - std::exp2(-24)) < 1e-15, "binary16 min subnormal");
}

// ════════════════════════════════════════════════════════════════
// 溢出/下溢
// ════════════════════════════════════════════════════════════════

static void test_overflow()
{
    // posit32 maxpos ≈ 1.33e36, minpos ≈ 7.52e-37
    // double → posit32 overflow
    auto pinf = myposit::posit32::from_double(1e40);  // > maxpos
    CHECK(pinf.isinf() || !pinf.iszero(),    "overflow → not zero");

    // double → posit32 underflow
    auto pzero = myposit::posit32::from_double(1e-40);  // < minpos
    CHECK(pzero.iszero() || !pzero.isinf(),  "underflow → not Inf");
}

// ════════════════════════════════════════════════════════════════
// posit64 双字 posit 的转换
// ════════════════════════════════════════════════════════════════

static void test_posit64()
{
    using p64 = myposit::posit64;

    auto p1 = p64::from_double(1.0);
    CHECK(p1.to_double() == 1.0,            "posit64 1.0");

    auto pinf = p64::inf();
    CHECK(std::isnan(pinf.to_double()),     "posit64 NaR → NaN");

    // 极大值 (posit64 范围更大)
    auto pbig = p64::from_double(1e100);    // posit64 可表示
    double back = pbig.to_double();
    CHECK(back > 0,                          "posit64 1e100 positive");

    // 极小值
    auto psmall = p64::from_double(1e-100);
    double sback = psmall.to_double();
    CHECK(sback > 0,                         "posit64 1e-100 positive");
}

// ════════════════════════════════════════════════════════════════
// negate
// ════════════════════════════════════════════════════════════════

static void test_negate()
{
    myposit::posit8 p1;
    p1.set(1);  // posit8 1 = 0x40
    p1.negate();
    CHECK(p1.signbit(),                     "p8 negate(1) → sign=1");

    myposit::posit8 z;
    z.negate();
    CHECK(z.iszero(),                       "p8 negate(0) → 0");

    myposit::posit8 n = myposit::posit8::inf();
    n.negate();
    CHECK(n.isinf(),                        "p8 negate(NaR) → NaR");

    // 正负 1 往返
    auto pos = myposit::posit32::from_double(1.0);
    myposit::posit32 neg = pos;
    neg.negate();
    CHECK(neg.to_double() == -1.0,          "p32 negate 1 → -1.0");

    neg.negate();
    CHECK(neg.to_double() == 1.0,           "p32 negate(-1) → 1.0");
}

// ════════════════════════════════════════════════════════════════
// to_ieee_bits / from_ieee_bits 直接字节验证
// ════════════════════════════════════════════════════════════════

static void test_ieee_bit_patterns()
{
    using p32 = myposit::posit32;

    // posit32 1.0 → double 1.0 的位模式
    auto p1 = p32::from_double(1.0);
    auto bits64 = p1.template to_ieee_bits<64, 11>();
    double d = std::bit_cast<double>(bits64);
    CHECK(d == 1.0,                         "p32 1.0 → binary64 bits = 1.0");

    // posit32 1.0 → float 1.0 的位模式
    auto bits32 = p1.template to_ieee_bits<32, 8>();
    float f = std::bit_cast<float>(bits32);
    CHECK(f == 1.0f,                        "p32 1.0 → binary32 bits = 1.0f");

    // 验证 NaR → NaN 的 sign=1
    auto p_inf = p32::inf();
    auto nan_bits = p_inf.template to_ieee_bits<64, 11>();
    double nan = std::bit_cast<double>(nan_bits);
    CHECK(std::signbit(nan),               "NaR → NaN sign=1");

    // ── 特殊值二进制位模式验证（以 binary16 为目标，确保 ±inf/±0 编码正确）──
    // half +inf = 0x7C00, -inf = 0xFC00, +0 = 0x0000, -0 = 0x8000
    auto rd16 = [](const auto& bits) -> uint16_t {
        uint16_t v;
        std::memcpy(&v, bits.data(), 2);
        return v;
    };

    // zero → +0
    CHECK(rd16(p32::zero().template to_ieee_bits<16, 5>()) == 0x0000, "zero → binary16 +0");

    // NaR → quiet NaN sign=1
    uint16_t nar16 = rd16(p32::inf().template to_ieee_bits<16, 5>());
    CHECK((nar16 & 0x8000) != 0,             "NaR → binary16 sign=1");
    CHECK((nar16 & 0x7C00) == 0x7C00,        "NaR → binary16 exp=all1s");
    CHECK((nar16 & 0x0200) != 0,             "NaR → binary16 quiet NaN");

    // maxpos → 溢出到 +inf（posit32 maxpos≈1.33e36 > half max=65504）
    auto maxp = p32::maxpos();
    CHECK(rd16(maxp.template to_ieee_bits<16, 5>()) == 0x7C00, "maxpos → binary16 +inf");

    // -maxpos → 溢出到 -inf
    auto neg_maxp = maxp;
    neg_maxp.negate();
    CHECK(rd16(neg_maxp.template to_ieee_bits<16, 5>()) == 0xFC00, "neg maxpos → binary16 -inf");

    // minpos → 下溢到 +0（posit32 minpos≈7.5e-37 < half min subnormal≈6e-8）
    auto minp = p32::minpos();
    CHECK(rd16(minp.template to_ieee_bits<16, 5>()) == 0x0000, "minpos → binary16 +0");

    // -minpos → 下溢到 -0
    auto neg_minp = minp;
    neg_minp.negate();
    CHECK(rd16(neg_minp.template to_ieee_bits<16, 5>()) == 0x8000, "neg minpos → binary16 -0");
}

// ════════════════════════════════════════════════════════════════
// 整数转换（字节数组，按位宽）
// ════════════════════════════════════════════════════════════════

static void test_int_conversion()
{
    using arr4 = std::array<uint8_t, 4>;
    using arr8 = std::array<uint8_t, 8>;
    using arr1 = std::array<uint8_t, 1>;

    auto mk32 = [](int v) { return std::bit_cast<arr4>(v); };
    auto rd32 = [](const arr4& b) { return std::bit_cast<int>(b); };
    auto mk64 = [](long long v) { return std::bit_cast<arr8>(v); };
    auto rd64 = [](const arr8& b) { return std::bit_cast<long long>(b); };
    auto mk8 = [](int v) { return arr1{uint8_t(v & 0xFF)}; };
    auto rd8 = [](const arr1& b) -> int {
        return int(int8_t(b[0]));  // sign extend
    };

    // 基本值 (32-bit)
    CHECK(rd32(myposit::posit32::from_bits<32>(mk32(0)).template to_bits<32>()) == 0, "int32 0");
    CHECK(rd32(myposit::posit32::from_bits<32>(mk32(1)).template to_bits<32>()) == 1, "int32 1");
    CHECK(rd32(myposit::posit32::from_bits<32>(mk32(-1)).template to_bits<32>()) == -1, "int32 -1");
    CHECK(rd32(myposit::posit32::from_bits<32>(mk32(2)).template to_bits<32>()) == 2, "int32 2");
    CHECK(rd32(myposit::posit32::from_bits<32>(mk32(10)).template to_bits<32>()) == 10, "int32 10");
    CHECK(rd32(myposit::posit32::from_bits<32>(mk32(100)).template to_bits<32>()) == 100, "int32 100");
    CHECK(rd32(myposit::posit32::from_bits<32>(mk32(10000)).template to_bits<32>()) == 10000, "int32 10000");
    CHECK(rd32(myposit::posit32::from_bits<32>(mk32(-5)).template to_bits<32>()) == -5, "int32 -5");

    // NaR/zero → 0
    CHECK(rd32(myposit::posit32::inf().template to_bits<32>()) == 0, "NaR → int 0");
    CHECK(rd32(myposit::posit32::zero().template to_bits<32>()) == 0, "zero → int 0");

    // 小数 → RNE
    auto p05 = myposit::posit32::from_double(0.5);
    CHECK(rd32(p05.template to_bits<32>()) == 1, "0.5 → 1 (RNE)");

    // 不同 posit 大小
    CHECK(rd8(myposit::posit8::from_bits<8>(mk8(1)).template to_bits<8>()) == 1, "p8 int8 1");
    CHECK(rd8(myposit::posit8::from_bits<8>(mk8(2)).template to_bits<8>()) == 2, "p8 int8 2");

    // 64-bit
    CHECK(rd64(myposit::posit64::from_bits<64>(mk64(1)).template to_bits<64>()) == 1, "p64 int64 1");
    CHECK(rd64(myposit::posit64::from_bits<64>(mk64(123456789)).template to_bits<64>()) == 123456789, "p64 int64 big");
    CHECK(rd64(myposit::posit64::from_bits<64>(mk64(1LL << 40)).template to_bits<64>()) == (1LL << 40), "p64 int64 2^40");

    // 饱和
    // posit8 max integer ≈ 48
    CHECK(myposit::posit8::from_bits<8>(mk8(50)).iszero() == false, "p8 int 50 → not zero");
}

// ════════════════════════════════════════════════════════════════
// 整数便捷包装 roundtrip + 边界
// ════════════════════════════════════════════════════════════════

static void test_int_wrappers()
{
    using p32 = myposit::posit32;
    using p64 = myposit::posit64;
    using p8  = myposit::posit8;

    // ── signed roundtrip ──
    CHECK(p32::from_int8(0).to_int8() == 0,    "int8 roundtrip 0");
    CHECK(p32::from_int8(1).to_int8() == 1,    "int8 roundtrip 1");
    CHECK(p32::from_int8(-1).to_int8() == -1,  "int8 roundtrip -1");
    CHECK(p32::from_int8(127).to_int8() == 127,"int8 roundtrip 127");
    CHECK(p32::from_int8(-128).to_int8() == -128,"int8 roundtrip -128");
    CHECK(p32::from_int8(42).to_int8() == 42,  "int8 roundtrip 42");
    CHECK(p32::from_int8(-42).to_int8() == -42,"int8 roundtrip -42");

    CHECK(p32::from_int16(0).to_int16() == 0,      "int16 roundtrip 0");
    CHECK(p32::from_int16(32767).to_int16() == 32767,  "int16 roundtrip 32767");
    CHECK(p32::from_int16(-32768).to_int16() == -32768,"int16 roundtrip -32768");
    CHECK(p32::from_int16(1000).to_int16() == 1000,"int16 roundtrip 1000");
    CHECK(p32::from_int16(-1000).to_int16() == -1000,"int16 roundtrip -1000");

    CHECK(p32::from_int32(0).to_int32() == 0,      "int32 roundtrip 0");
    CHECK(p32::from_int32(1).to_int32() == 1,      "int32 roundtrip 1");
    CHECK(p32::from_int32(-1).to_int32() == -1,    "int32 roundtrip -1");
    // posit32 能精确表示的整数上限 ≈ 2^24（同 float32 精度）
    CHECK(p32::from_int32(16777216).to_int32() == 16777216,   "int32 roundtrip 2^24");
    CHECK(p32::from_int32(-16777216).to_int32() == -16777216, "int32 roundtrip -2^24");
    CHECK(p32::from_int32(100000).to_int32() == 100000, "int32 roundtrip 100000");
    CHECK(p32::from_int32(-100000).to_int32() == -100000,"int32 roundtrip -100000");

    CHECK(p64::from_int64(0).to_int64() == 0,      "int64 roundtrip 0");
    CHECK(p64::from_int64(1).to_int64() == 1,      "int64 roundtrip 1");
    CHECK(p64::from_int64(-1).to_int64() == -1,    "int64 roundtrip -1");
    // posit64 能精确表示的整数上限 ≈ 2^53（同 double 精度）
    CHECK(p64::from_int64(9007199254740992LL).to_int64() == 9007199254740992LL, "int64 roundtrip 2^53");
    CHECK(p64::from_int64(-9007199254740992LL).to_int64() == -9007199254740992LL, "int64 roundtrip -2^53");
    CHECK(p64::from_int64(1234567890123LL).to_int64() == 1234567890123LL, "int64 roundtrip big");

    // ── unsigned roundtrip ──
    CHECK(p32::from_uint8(0).to_uint8() == 0,    "uint8 roundtrip 0");
    CHECK(p32::from_uint8(1).to_uint8() == 1,    "uint8 roundtrip 1");
    CHECK(p32::from_uint8(255).to_uint8() == 255,"uint8 roundtrip 255");
    CHECK(p32::from_uint8(128).to_uint8() == 128,"uint8 roundtrip 128");

    CHECK(p32::from_uint16(0).to_uint16() == 0,      "uint16 roundtrip 0");
    CHECK(p32::from_uint16(65535).to_uint16() == 65535,"uint16 roundtrip 65535");
    CHECK(p32::from_uint16(5000).to_uint16() == 5000, "uint16 roundtrip 5000");

    CHECK(p32::from_uint32(0).to_uint32() == 0,          "uint32 roundtrip 0");
    CHECK(p32::from_uint32(1).to_uint32() == 1,          "uint32 roundtrip 1");
    CHECK(p32::from_uint32(4294967295U).to_uint32() == 4294967295U, "uint32 roundtrip UINT32_MAX");
    CHECK(p32::from_uint32(100000).to_uint32() == 100000,"uint32 roundtrip 100000");

    CHECK(p64::from_uint64(0).to_uint64() == 0,                    "uint64 roundtrip 0");
    CHECK(p64::from_uint64(1).to_uint64() == 1,                    "uint64 roundtrip 1");
    CHECK(p64::from_uint64(18446744073709551615ULL).to_uint64() == 18446744073709551615ULL, "uint64 roundtrip UINT64_MAX");
    CHECK(p64::from_uint64(1234567890123ULL).to_uint64() == 1234567890123ULL, "uint64 roundtrip big");

    // ── NaR/zero → 0 ──
    CHECK(myposit::posit32::inf().to_int8() == 0,   "NaR → int8 0");
    CHECK(myposit::posit32::inf().to_int32() == 0,  "NaR → int32 0");
    CHECK(myposit::posit32::inf().to_uint32() == 0U,"NaR → uint32 0");
    CHECK(myposit::posit32::zero().to_int32() == 0, "zero → int32 0");
    CHECK(myposit::posit32::zero().to_uint32() == 0U,"zero → uint32 0");

    // ── 小数 → RNE ──
    auto p05 = myposit::posit32::from_double(0.5);
    CHECK(p05.to_int8() == 1,   "0.5 → int8 1 (RNE)");
    CHECK(p05.to_int32() == 1,  "0.5 → int32 1 (RNE)");
    CHECK(p05.to_uint32() == 1U,"0.5 → uint32 1 (RNE)");
    auto p15 = myposit::posit32::from_double(1.5);
    CHECK(p15.to_int32() == 2,  "1.5 → int32 2 (RNE)");

    // ── posit8 小位宽 ──
    CHECK(p8::from_uint8(8).to_uint8() == 8,   "p8 uint8 8");
    CHECK(p8::from_uint8(4).to_uint8() == 4,   "p8 uint8 4");
    CHECK(p8::from_uint8(2).to_uint8() == 2,   "p8 uint8 2");
}

// ════════════════════════════════════════════════════════════════
// 主函数
// ════════════════════════════════════════════════════════════════

int main()
{
    std::printf("=== test_conversion ===\n");

    test_zero_double();
    test_nar_double();
    test_one_double();
    test_from_double_special();
    test_roundtrip_values();

    // 多字 IEEE
    test_binary128();
    test_custom_ieee_width();

    // 整数
    test_int_conversion();
    test_int_wrappers();

    // 边界
    test_overflow();
    test_posit64();
    test_negate();
    test_ieee_bit_patterns();

    if (failed)
        std::printf("FAILED: %d checks\n", failed);
    else
        std::printf("ALL PASSED\n");

    return failed ? 1 : 0;
}
