// myposit.hpp — Posit (Unum Type III) 核心头文件
//
// 参考: Posit Standard 2022 https://posithub.org/docs/Posits4.pdf
//
// C++23 · MinGW GCC 16.1.0
//
// 子模块:
//   myposit/conversion.hpp — IEEE 754 ↔ Posit 转换

#ifndef MYPOSIT_HPP
#define MYPOSIT_HPP

#include <array>
#include <climits>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace myposit {

template<size_t nbits_, size_t es_>
  requires (nbits_ >= 2)
class posit {
public:
  static constexpr size_t nbits     = nbits_;
  static constexpr size_t es        = es_;
  static constexpr size_t limb_bits = CHAR_BIT * sizeof(size_t);
  static constexpr size_t nwords    = (nbits + limb_bits - 1) / limb_bits;

  using limb_t = size_t;

private:
  limb_t limbs_[nwords] = {};

  // ── 位操作（声明；实现在 conversion.hpp） ──
  constexpr size_t extract_bits(size_t pos, size_t count) const noexcept;
  constexpr void   set_bits(size_t pos, size_t count, limb_t value) noexcept;
  constexpr void   fill_ones(size_t pos, size_t count) noexcept;

  // ── 多字 IEEE 位操作辅助（声明） ──
  static constexpr void write_to_words(size_t* words, size_t& pos,
      size_t count, size_t value) noexcept;
  static constexpr size_t read_from_words(const size_t* words,
      size_t pos, size_t count) noexcept;
  static constexpr bool inc_at_bit(size_t* words, size_t bit_pos) noexcept;

  template<size_t N>
  static constexpr std::array<uint8_t, N> words_to_bytes(
      const size_t* words, size_t nw, size_t total_ieee_bits) noexcept;

  template<size_t N>
  static constexpr void bytes_to_words(
      const std::array<uint8_t, N>& bytes,
      size_t* words, size_t nw, size_t total_ieee_bits) noexcept;

  static constexpr bool biased_overflowed(
      const size_t* raw, size_t ieee_es, size_t max_biased) noexcept;
  static constexpr void set_nan_words(
      size_t* raw, bool sign, size_t ieee_es, size_t ieee_frac) noexcept;
  static constexpr void set_inf_words(
      size_t* raw, bool sign, size_t ieee_es) noexcept;

public:
  // ── 位访问 ──
  constexpr bool test(size_t pos) const noexcept {
    size_t w = pos / limb_bits;
    size_t b = limb_bits - 1 - pos % limb_bits;
    return (limbs_[w] >> b) & 1;
  }

  constexpr void set(size_t pos) noexcept {
    size_t w = pos / limb_bits;
    size_t b = limb_bits - 1 - pos % limb_bits;
    limbs_[w] |= (limb_t{1} << b);
  }

  constexpr void reset(size_t pos) noexcept {
    size_t w = pos / limb_bits;
    size_t b = limb_bits - 1 - pos % limb_bits;
    limbs_[w] &= ~(limb_t{1} << b);
  }

  constexpr const limb_t* limbs() const noexcept { return limbs_; }
  constexpr limb_t* limbs() noexcept { return limbs_; }
  static constexpr size_t num_limbs() noexcept { return nwords; }

  // ── 特殊值 ──
  static constexpr posit zero() noexcept { return {}; }

  static constexpr posit inf() noexcept {
    posit p{};
    p.set(0);
    return p;
  }

  static constexpr posit maxpos() noexcept {
    posit p{};
    for (size_t i = 0; i < nwords; ++i) p.limbs_[i] = ~limb_t{0};
    p.reset(0);
    constexpr size_t pad = nwords * limb_bits - nbits;
    if constexpr (pad > 0)
      p.limbs_[nwords - 1] &= ~((limb_t{1} << pad) - 1);
    return p;
  }

  static constexpr posit minpos() noexcept {
    posit p{};
    p.set(nbits - 1);
    return p;
  }

  // ── 判定 ──
  constexpr bool signbit() const noexcept { return test(0); }

  constexpr bool iszero() const noexcept {
    for (size_t i = 0; i < nwords; ++i)
      if (limbs_[i] != 0) return false;
    return true;
  }

  constexpr bool isinf() const noexcept {
    if (!test(0)) return false;
    limb_t mask = limb_t{1} << (limb_bits - 1);
    if (limbs_[0] != mask) return false;
    for (size_t w = 1; w < nwords; ++w)
      if (limbs_[w] != 0) return false;
    return true;
  }

  friend constexpr bool operator==(const posit&, const posit&) = default;

  friend constexpr auto operator<=>(const posit& a, const posit& b) noexcept {
    if (a.signbit() != b.signbit())
      return a.signbit() ? std::strong_ordering::less
                         : std::strong_ordering::greater;
    for (size_t w = 0; w < nwords; ++w) {
      auto cmp = a.limbs_[w] <=> b.limbs_[w];
      if (cmp != 0) return cmp;
    }
    return std::strong_ordering::equal;
  }

  // ── 转换（声明；实现在 conversion.hpp） ──

  /// 补码求负
  constexpr void negate() noexcept;

  /// 扫描 regime: 返回 {k_abs, k_neg, pos}
  constexpr auto scan_regime() const noexcept;

  /// p2x: posit → IEEE 754 位串（通用任意位宽）
  template<size_t ieee_nbits_, size_t ieee_es_>
  std::array<uint8_t, (ieee_nbits_ + 7) / 8> to_ieee_bits() const;

  /// x2p: IEEE 754 位串 → posit
  template<size_t ieee_nbits_, size_t ieee_es_>
  static posit from_ieee_bits(
      const std::array<uint8_t, (ieee_nbits_ + 7) / 8>& bits);

  /// 便捷包装
  double to_double() const;
  float  to_float() const;
  static posit from_double(double d);
  static posit from_float(float f);

  /// 整数转换（纯位操作，构造二进制串）
  template<size_t int_nbits_>
  std::array<uint8_t, (int_nbits_ + 7) / 8> to_bits() const;

  template<size_t int_nbits_>
  static posit from_bits(
      const std::array<uint8_t, (int_nbits_ + 7) / 8>& bits);

  /// 整数转换便捷包装
  int8_t   to_int8()   const noexcept;
  int16_t  to_int16()  const noexcept;
  int32_t  to_int32()  const noexcept;
  int64_t  to_int64()  const noexcept;
  uint8_t  to_uint8()  const noexcept;
  uint16_t to_uint16() const noexcept;
  uint32_t to_uint32() const noexcept;
  uint64_t to_uint64() const noexcept;
  static posit from_int8(int8_t v)   noexcept { return from_bits< 8>(std::bit_cast<std::array<uint8_t, 1>>(v)); }
  static posit from_int16(int16_t v) noexcept { return from_bits<16>(std::bit_cast<std::array<uint8_t, 2>>(v)); }
  static posit from_int32(int32_t v) noexcept { return from_bits<32>(std::bit_cast<std::array<uint8_t, 4>>(v)); }
  static posit from_int64(int64_t v) noexcept { return from_bits<64>(std::bit_cast<std::array<uint8_t, 8>>(v)); }
  static posit from_uint8(uint8_t v)   noexcept { return from_bits< 8>(std::array<uint8_t, 1>{v}); }
  static posit from_uint16(uint16_t v) noexcept { return from_bits<16>(std::bit_cast<std::array<uint8_t, 2>>(v)); }
  static posit from_uint32(uint32_t v) noexcept { return from_bits<32>(std::bit_cast<std::array<uint8_t, 4>>(v)); }
  static posit from_uint64(uint64_t v) noexcept { return from_bits<64>(std::bit_cast<std::array<uint8_t, 8>>(v)); }

  // ── 算术运算 ──
  constexpr posit& operator+=(const posit& b) noexcept { return *this = *this + b; }
  constexpr posit& operator-=(const posit& b) noexcept { return *this = *this - b; }
  constexpr posit& operator*=(const posit& b) noexcept { return *this = *this * b; }
  constexpr posit& operator/=(const posit& b) noexcept { return *this = *this / b; }
};

using posit8   = posit<8, 0>;
using posit16  = posit<16, 1>;
using posit32  = posit<32, 2>;
using posit64  = posit<64, 3>;

}  // namespace myposit

#include "myposit/conversion.hpp"
#include "myposit/arithmetic.hpp"

#endif  // MYPOSIT_HPP
