// myposit/impl/conversion.hpp — IEEE 754 ↔ Posit 转换实现
//
// 参考: Posit Standard 2022 §2.6 p2x / §4.1 x2p
// 包含在 myposit.hpp 末尾，不单独使用

#ifndef MYPOSIT_CONVERSION_HPP
#define MYPOSIT_CONVERSION_HPP

#include <array>
#include <bit>
#include <climits>
#include <cstdint>
#include <limits>
#include <type_traits>

namespace myposit {

// ════════════════════════════════════════════════════════════════
// 补码求负
// ════════════════════════════════════════════════════════════════

template<size_t nbits_, size_t es_>
  requires (nbits_ >= 2)
constexpr void posit<nbits_, es_>::negate() noexcept {
  limb_t carry = 1;
  for (size_t w = nwords; w > 0;) {
    --w;
    limbs_[w] = ~limbs_[w] + carry;
    carry = (limbs_[w] < carry);
  }
  if constexpr (nwords * limb_bits > nbits) {
    constexpr size_t pad = nwords * limb_bits - nbits;
    limbs_[nwords - 1] &= ~((limb_t{1} << pad) - 1);
  }
}

// ════════════════════════════════════════════════════════════════
// 位操作辅助
// ════════════════════════════════════════════════════════════════

template<size_t nbits_, size_t es_>
  requires (nbits_ >= 2)
constexpr size_t posit<nbits_, es_>::extract_bits(
    size_t pos, size_t count) const noexcept {
  if (count == 0) return 0;
  size_t result = 0;
  size_t remaining = count;
  while (remaining > 0) {
    size_t w = pos / limb_bits;
    size_t bit_off = pos % limb_bits;
    size_t b = limb_bits - 1 - bit_off;
    size_t avail = (b + 1 < remaining) ? b + 1 : remaining;
    limb_t mask = ((limb_t{1} << avail) - 1) << (b + 1 - avail);
    result = (result << avail) | ((limbs_[w] & mask) >> (b + 1 - avail));
    pos += avail;
    remaining -= avail;
  }
  return result;
}

template<size_t nbits_, size_t es_>
  requires (nbits_ >= 2)
constexpr void posit<nbits_, es_>::set_bits(
    size_t pos, size_t count, limb_t value) noexcept {
  while (count > 0 && pos < nbits) {
    size_t w = pos / limb_bits;
    size_t bit_off = pos % limb_bits;
    size_t b = limb_bits - 1 - bit_off;
    size_t write = (b + 1 < count) ? b + 1 : count;
    limb_t bits = (value >> (count - write)) & ((limb_t{1} << write) - 1);
    limb_t mask = ((limb_t{1} << write) - 1) << (b + 1 - write);
    limbs_[w] = (limbs_[w] & ~mask) | (bits << (b + 1 - write));
    pos += write;
    count -= write;
  }
}

template<size_t nbits_, size_t es_>
  requires (nbits_ >= 2)
constexpr void posit<nbits_, es_>::fill_ones(
    size_t pos, size_t count) noexcept {
  size_t remaining = count;
  while (remaining > 0) {
    size_t w = pos / limb_bits;
    size_t bit_off = pos % limb_bits;
    size_t b = limb_bits - 1 - bit_off;
    size_t n = (b + 1 < remaining) ? b + 1 : remaining;
    limb_t mask = ((limb_t{1} << n) - 1) << (b + 1 - n);
    limbs_[w] |= mask;
    pos += n;
    remaining -= n;
  }
}

// ════════════════════════════════════════════════════════════════
// Regime 扫描
// ════════════════════════════════════════════════════════════════

template<size_t nbits_, size_t es_>
  requires (nbits_ >= 2)
constexpr auto posit<nbits_, es_>::scan_regime() const noexcept {
  struct result { size_t k_abs; bool k_neg; size_t pos; };
  posit abs_v = *this;
  if (signbit()) abs_v.negate();

  bool regS = abs_v.test(1);
  size_t cur = 2;
  size_t n_extra = 0;

  if (regS) {
    while (cur < nbits) {
      size_t w = cur / limb_bits;
      size_t bit_off = cur % limb_bits;
      size_t avail = limb_bits - bit_off;
      limb_t word = abs_v.limbs_[w] << bit_off;
      size_t ones = size_t(std::countl_zero<limb_t>(~word));
      size_t real = (ones < avail) ? ones : avail;
      n_extra += real; cur += real;
      if (ones < avail) break;
      if (++w >= nwords) { cur = nbits; break; }
      cur = w * limb_bits;
    }
    if (cur < nbits) ++cur;
    return result{n_extra, false, cur};
  } else {
    while (cur < nbits) {
      size_t w = cur / limb_bits;
      size_t bit_off = cur % limb_bits;
      size_t avail = limb_bits - bit_off;
      size_t zeros = size_t(std::countl_zero<limb_t>(abs_v.limbs_[w]));
      zeros -= (zeros >= bit_off) ? bit_off : zeros;
      size_t real = (zeros < avail) ? zeros : avail;
      n_extra += real; cur += real;
      if (zeros < avail) break;
      if (++w >= nwords) { cur = nbits; break; }
      cur = w * limb_bits;
    }
    if (cur < nbits) ++cur;
    return result{n_extra + 1, true, cur};
  }
}

// ════════════════════════════════════════════════════════════════
// 多字 IEEE 位操作
// ════════════════════════════════════════════════════════════════

template<size_t nbits_, size_t es_>
  requires (nbits_ >= 2)
constexpr void posit<nbits_, es_>::write_to_words(
    size_t* words, size_t& pos, size_t count, size_t value) noexcept {
  while (count > 0) {
    size_t w = pos / limb_bits;
    size_t b = limb_bits - 1 - pos % limb_bits;
    size_t n = std::min(count, b + 1);
    limb_t bits = (value >> (count - n)) & ((limb_t{1} << n) - 1);
    limb_t mask = ((limb_t{1} << n) - 1) << (b + 1 - n);
    words[w] = (words[w] & ~mask) | (bits << (b + 1 - n));
    pos += n;
    count -= n;
  }
}

template<size_t nbits_, size_t es_>
  requires (nbits_ >= 2)
constexpr size_t posit<nbits_, es_>::read_from_words(
    const size_t* words, size_t pos, size_t count) noexcept {
  size_t result = 0;
  while (count > 0) {
    size_t w = pos / limb_bits;
    size_t b = limb_bits - 1 - pos % limb_bits;
    size_t n = std::min(count, b + 1);
    result = (result << n)
           | ((words[w] >> (b + 1 - n)) & ((limb_t{1} << n) - 1));
    pos += n;
    count -= n;
  }
  return result;
}

template<size_t nbits_, size_t es_>
  requires (nbits_ >= 2)
constexpr bool posit<nbits_, es_>::inc_at_bit(
    size_t* words, size_t bit_pos) noexcept {
  size_t w = bit_pos / limb_bits;
  size_t b = limb_bits - 1 - bit_pos % limb_bits;
  limb_t old = words[w];
  words[w] += (limb_t{1} << b);
  if (words[w] >= old) return false;
  while (w > 0) {
    --w;
    ++words[w];
    if (words[w] != 0) return false;
  }
  return true;
}

template<size_t nbits_, size_t es_>
  requires (nbits_ >= 2)
template<size_t N>
constexpr std::array<uint8_t, N>
posit<nbits_, es_>::words_to_bytes(
    const size_t* words, size_t nw, size_t total_ieee_bits) noexcept {
  std::array<uint8_t, N> ret{};
  auto* dst = ret.data();

  size_t aligned[1];
  const size_t* src = words;
  if (nw == 1) {
    aligned[0] = words[0] >> (limb_bits - total_ieee_bits);
    src = aligned;
  }

  if constexpr (std::endian::native == std::endian::little) {
    for (size_t i = 0; i < nw; ++i) {
      auto wb = std::bit_cast<std::array<uint8_t, sizeof(size_t)>>(
          src[nw - 1 - i]);
      size_t off = i * sizeof(size_t);
      for (size_t j = 0; j < sizeof(size_t) && off + j < N; ++j)
        dst[off + j] = wb[j];
    }
  } else {
    for (size_t i = 0; i < nw; ++i) {
      auto wb = std::bit_cast<std::array<uint8_t, sizeof(size_t)>>(src[i]);
      size_t off = i * sizeof(size_t);
      for (size_t j = 0; j < sizeof(size_t) && off + j < N; ++j)
        dst[off + j] = wb[j];
    }
  }
  return ret;
}

template<size_t nbits_, size_t es_>
  requires (nbits_ >= 2)
template<size_t N>
constexpr void
posit<nbits_, es_>::bytes_to_words(
    const std::array<uint8_t, N>& bytes,
    size_t* words, size_t nw, size_t total_ieee_bits) noexcept {
  if constexpr (std::endian::native == std::endian::little) {
    for (size_t i = 0; i < nw; ++i) {
      size_t off = i * sizeof(size_t);
      size_t val = 0;
      for (size_t j = 0; j < sizeof(size_t) && off + j < N; ++j)
        val |= size_t(bytes[off + j]) << (8 * j);
      words[nw - 1 - i] = val;
    }
  } else {
    for (size_t i = 0; i < nw; ++i) {
      size_t off = i * sizeof(size_t);
      size_t val = 0;
      for (size_t j = 0; j < sizeof(size_t) && off + j < N; ++j)
        val = (val << 8) | bytes[off + j];
      words[i] = val;
    }
  }
  if (nw == 1) {
    size_t shift = limb_bits - total_ieee_bits;
    if (shift > 0) words[0] <<= shift;
  }
}

template<size_t nbits_, size_t es_>
  requires (nbits_ >= 2)
constexpr bool posit<nbits_, es_>::biased_overflowed(
    const size_t* raw, size_t ieee_es, size_t max_biased) noexcept {
  if (ieee_es == 0) return false;
  size_t exp = (raw[0] >> (limb_bits - 1 - ieee_es)) & max_biased;
  return exp >= max_biased;
}

template<size_t nbits_, size_t es_>
  requires (nbits_ >= 2)
constexpr void posit<nbits_, es_>::set_nan_words(
    size_t* raw, bool sign, size_t ieee_es, size_t /*ieee_frac*/) noexcept {
  raw[0] = (sign ? size_t{1} << (limb_bits - 1) : 0)
         | ((size_t{1} << ieee_es) - 1) << (limb_bits - 1 - ieee_es)
         | (size_t{1} << (limb_bits - 1 - ieee_es - 1));
}

template<size_t nbits_, size_t es_>
  requires (nbits_ >= 2)
constexpr void posit<nbits_, es_>::set_inf_words(
    size_t* raw, bool sign, size_t ieee_es) noexcept {
  raw[0] = (sign ? size_t{1} << (limb_bits - 1) : 0)
         | ((size_t{1} << ieee_es) - 1) << (limb_bits - 1 - ieee_es);
}

// ════════════════════════════════════════════════════════════════
// p2x: posit → IEEE 754 位串
// ════════════════════════════════════════════════════════════════

template<size_t nbits_, size_t es_>
  requires (nbits_ >= 2)
template<size_t ieee_nbits_, size_t ieee_es_>
std::array<uint8_t, (ieee_nbits_ + 7) / 8>
posit<nbits_, es_>::to_ieee_bits() const {
  using arr_t = std::array<uint8_t, (ieee_nbits_ + 7) / 8>;
  constexpr size_t ieee_nw   = (ieee_nbits_ + limb_bits - 1) / limb_bits;
  constexpr size_t ieee_frac = ieee_nbits_ - ieee_es_ - 1;
  constexpr size_t scale      = size_t{1} << es;
  constexpr size_t bias       = (size_t{1} << (ieee_es_ - 1)) - 1;
  constexpr size_t max_biased = (size_t{1} << ieee_es_) - 1;

  size_t raw[ieee_nw] = {};

  if (iszero()) return words_to_bytes<sizeof(arr_t)>(raw, ieee_nw, ieee_nbits_);
  if (isinf()) {
    set_nan_words(raw, true, ieee_es_, ieee_frac);
    return words_to_bytes<sizeof(arr_t)>(raw, ieee_nw, ieee_nbits_);
  }

  bool sign = signbit();
  posit abs_v = *this;
  if (sign) abs_v.negate();
  auto [k_abs, k_neg, frac_start] = abs_v.scan_regime();

  size_t exp_bits = std::min(es, nbits - frac_start);
  size_t exp_val  = abs_v.extract_bits(frac_start, exp_bits);
  frac_start += exp_bits;
  size_t frac_avail = (frac_start < nbits) ? nbits - frac_start : 0;

  // total_exp = k × 2^es + exp_val
  size_t exp_mag;
  bool   exp_neg;

  if (!k_neg) {
    if (k_abs > (max_biased + bias) / scale + 1) {
      set_inf_words(raw, sign, ieee_es_);
      return words_to_bytes<sizeof(arr_t)>(raw, ieee_nw, ieee_nbits_);
    }
    exp_mag = k_abs * scale + exp_val;
    exp_neg = false;
  } else {
    size_t k_part = k_abs * scale;
    if (k_part > exp_val + max_biased + bias) {
      if (sign) raw[0] = size_t{1} << (limb_bits - 1);
      return words_to_bytes<sizeof(arr_t)>(raw, ieee_nw, ieee_nbits_);
    }
    if (k_part > exp_val) { exp_mag = k_part - exp_val; exp_neg = true; }
    else                  { exp_mag = exp_val - k_part; exp_neg = false; }
  }

  size_t biased;
  if (!exp_neg) {
    biased = exp_mag + bias;
    if (biased >= max_biased) {
      set_inf_words(raw, sign, ieee_es_);
      return words_to_bytes<sizeof(arr_t)>(raw, ieee_nw, ieee_nbits_);
    }
  } else {
    if (exp_mag > bias) {
      if (sign) raw[0] = size_t{1} << (limb_bits - 1);
      return words_to_bytes<sizeof(arr_t)>(raw, ieee_nw, ieee_nbits_);
    }
    biased = bias - exp_mag;
  }

  // 写入 sign + biased exponent
  if (sign) raw[0] |= size_t{1} << (limb_bits - 1);
  size_t ieee_pos = 1;
  write_to_words(raw, ieee_pos, ieee_es_, biased);

  // 写入 mantissa
  size_t copy_bits = std::min(frac_avail, ieee_frac);
  size_t src = frac_start;
  while (copy_bits > 0) {
    size_t chunk = std::min(copy_bits, limb_bits);
    write_to_words(raw, ieee_pos, chunk, abs_v.extract_bits(src, chunk));
    src += chunk;
    copy_bits -= chunk;
  }

  // RNE
  if (frac_avail > ieee_frac) {
    bool bitNPlusOne = abs_v.test(frac_start + ieee_frac);
    bool bitsMore = false;
    if (bitNPlusOne) {
      for (size_t bp = frac_start + ieee_frac + 1; bp < nbits; ++bp)
        if (abs_v.test(bp)) { bitsMore = true; break; }
    }
    if (bitNPlusOne) {
      size_t lsb_pos = 1 + ieee_es_ + ieee_frac - 1;
      size_t lw = lsb_pos / limb_bits;
      size_t lb = limb_bits - 1 - lsb_pos % limb_bits;
      bool lsb = (raw[lw] >> lb) & 1;
      if (lsb || bitsMore) {
        if (inc_at_bit(raw, lsb_pos)) {
          set_inf_words(raw, sign, ieee_es_);
        } else if (biased_overflowed(raw, ieee_es_, max_biased)) {
          set_inf_words(raw, sign, ieee_es_);
        }
      }
    }
  }

  return words_to_bytes<sizeof(arr_t)>(raw, ieee_nw, ieee_nbits_);
}

// ════════════════════════════════════════════════════════════════
// x2p: IEEE 754 位串 → posit
// ════════════════════════════════════════════════════════════════

template<size_t nbits_, size_t es_>
  requires (nbits_ >= 2)
template<size_t ieee_nbits_, size_t ieee_es_>
posit<nbits_, es_>
posit<nbits_, es_>::from_ieee_bits(
    const std::array<uint8_t, (ieee_nbits_ + 7) / 8>& bits) {
  constexpr size_t ieee_nw   = (ieee_nbits_ + limb_bits - 1) / limb_bits;
  constexpr size_t ieee_frac = ieee_nbits_ - ieee_es_ - 1;
  constexpr size_t bias       = (size_t{1} << (ieee_es_ - 1)) - 1;
  constexpr size_t max_biasd  = (size_t{1} << ieee_es_) - 1;

  size_t ieee_raw[ieee_nw] = {};
  bytes_to_words(bits, ieee_raw, ieee_nw, ieee_nbits_);

  bool   sign    = (ieee_raw[0] >> (limb_bits - 1)) & 1;
  size_t exp_raw = (ieee_raw[0] >> (limb_bits - 1 - ieee_es_)) & max_biasd;
  size_t ieee_mant_pos = 1 + ieee_es_;

  // 读 mantissa（多字时分块读取）
  size_t mant = 0;
  if (ieee_frac <= limb_bits) {
    mant = read_from_words(ieee_raw, ieee_mant_pos, ieee_frac);
  } else {
    mant = read_from_words(ieee_raw, ieee_mant_pos, limb_bits);
  }

  // total_exp
  size_t exp_mag;
  bool   exp_neg;

  if (exp_raw == 0) {
    if (mant == 0) {
      if (ieee_frac > limb_bits) {
        // 多字 mantissa 全零检查
        size_t rem = ieee_frac - limb_bits;
        size_t cp = ieee_mant_pos + limb_bits;
        while (rem > 0) {
          size_t chk = std::min(rem, limb_bits);
          if (read_from_words(ieee_raw, cp, chk) != 0) goto non_zero_mant;
          cp += chk;
          rem -= chk;
        }
      }
      return zero();
    }
    non_zero_mant:
    size_t lz;
    if (ieee_frac < limb_bits)
      lz = size_t(std::countl_zero(mant << (limb_bits - ieee_frac)));
    else
      lz = size_t(std::countl_zero(mant));
    exp_mag = bias + lz;
    exp_neg = true;
    mant <<= (lz + 1);
    if (ieee_frac < limb_bits)
      mant &= (size_t{1} << ieee_frac) - 1;
  } else if (exp_raw == max_biasd) {
    return inf();
  } else if (exp_raw >= bias) {
    exp_mag = exp_raw - bias;
    exp_neg = false;
  } else {
    exp_mag = bias - exp_raw;
    exp_neg = true;
  }

  // 分解 k、exp_val
  constexpr size_t pos_scale = size_t{1} << es;
  bool   k_neg;
  size_t k_abs;
  size_t exp_val;

  if (!exp_neg) {
    k_abs = exp_mag / pos_scale;
    exp_val = exp_mag % pos_scale;
    k_neg = false;
  } else {
    k_abs = (exp_mag + pos_scale - 1) / pos_scale;
    exp_val = k_abs * pos_scale - exp_mag;
    k_neg = true;
  }

  // 构造 regime
  posit result{};
  size_t reg_len = k_abs + (k_neg ? 1 : 2);
  if (reg_len > nbits - 2) return k_neg ? minpos() : maxpos();

  size_t rpos = 1;
  if (!k_neg) {
    result.fill_ones(rpos, k_abs + 1);
    rpos += k_abs + 2;
  } else {
    rpos += k_abs;          // k_abs 个 0（含 regS 位），终止在 k_abs+1
    result.set(rpos++);
  }

  // 构造 exponent
  size_t bits_left = nbits - rpos;
  size_t exp_write = std::min(es, bits_left);
  if (exp_write > 0) {
    result.set_bits(rpos, exp_write, exp_val & ((size_t{1} << exp_write) - 1));
    rpos += exp_write;
    bits_left = nbits - rpos;
  }

  // 构造 fraction
  if (bits_left > 0) {
    if (bits_left >= ieee_frac) {
      if (ieee_frac <= limb_bits && bits_left <= limb_bits) {
        result.set_bits(rpos, bits_left,
            size_t(mant) << (bits_left - ieee_frac));
      } else {
        size_t cf_pos = 0;
        while (cf_pos < bits_left) {
          size_t chunk = std::min(bits_left - cf_pos, limb_bits);
          size_t val = read_from_words(ieee_raw, ieee_mant_pos + cf_pos, chunk);
          result.set_bits(rpos + cf_pos, chunk, val);
          cf_pos += chunk;
        }
      }
    } else {
      // 截断 + RNE
      size_t drop = ieee_frac - bits_left;
      if (ieee_frac <= limb_bits) {
        size_t frac = mant >> drop;
        bool bitNPlusOne = (mant >> (drop - 1)) & 1;
        size_t low = mant & ((size_t{1} << (drop - 1)) - 1);
        if (bitNPlusOne && ((frac & 1) || low != 0)) {
          ++frac;
          if (frac >> bits_left) frac >>= 1;
        }
        result.set_bits(rpos, bits_left, frac & ((size_t{1} << bits_left) - 1));
      } else {
        size_t written = 0;
        while (written < bits_left) {
          size_t chunk = std::min(bits_left - written, limb_bits);
          size_t val = read_from_words(ieee_raw, ieee_mant_pos + written, chunk);
          result.set_bits(rpos + written, chunk, val);
          written += chunk;
        }
        size_t np1_pos = ieee_mant_pos + bits_left;
        bool bitNPlusOne = (read_from_words(ieee_raw, np1_pos, 1) != 0);
        bool bitsMore = false;
        if (bitNPlusOne) {
          size_t remain = ieee_frac - bits_left - 1;
          size_t cp = np1_pos + 1;
          while (remain > 0) {
            size_t chk = std::min(remain, limb_bits);
            if (read_from_words(ieee_raw, cp, chk) != 0) { bitsMore = true; break; }
            cp += chk;
            remain -= chk;
          }
        }
        if (bitNPlusOne) {
          bool lsb = result.test(rpos + bits_left - 1);
          if (lsb || bitsMore) {
            size_t carry_at = rpos + bits_left - 1;
            while (true) {
              if (result.test(carry_at)) {
                result.reset(carry_at);
                if (carry_at == 0) break;
                --carry_at;
              } else {
                result.set(carry_at);
                break;
              }
            }
          }
        }
      }
    }
  }

  if (sign) result.negate();
  return result;
}

// ════════════════════════════════════════════════════════════════
// 便捷包装
// ════════════════════════════════════════════════════════════════

template<size_t nbits_, size_t es_>
  requires (nbits_ >= 2)
double posit<nbits_, es_>::to_double() const {
  auto bits = this->template to_ieee_bits<64, 11>();
  return std::bit_cast<double>(bits);
}

template<size_t nbits_, size_t es_>
  requires (nbits_ >= 2)
float posit<nbits_, es_>::to_float() const {
  auto bits = this->template to_ieee_bits<32, 8>();
  return std::bit_cast<float>(bits);
}

template<size_t nbits_, size_t es_>
  requires (nbits_ >= 2)
posit<nbits_, es_> posit<nbits_, es_>::from_double(double d) {
  auto bits = std::bit_cast<std::array<uint8_t, 8>>(d);
  return from_ieee_bits<64, 11>(bits);
}

template<size_t nbits_, size_t es_>
  requires (nbits_ >= 2)
posit<nbits_, es_> posit<nbits_, es_>::from_float(float f) {
  auto bits = std::bit_cast<std::array<uint8_t, 4>>(f);
  return from_ieee_bits<32, 8>(bits);
}

// ════════════════════════════════════════════════════════════════
// 整数转换便捷包装
// ════════════════════════════════════════════════════════════════

template<size_t nbits_, size_t es_>
  requires (nbits_ >= 2)
int8_t posit<nbits_, es_>::to_int8() const noexcept {
  auto bits = this->template to_bits<8>();
  return std::bit_cast<int8_t>(bits);
}

template<size_t nbits_, size_t es_>
  requires (nbits_ >= 2)
int16_t posit<nbits_, es_>::to_int16() const noexcept {
  auto bits = this->template to_bits<16>();
  return std::bit_cast<int16_t>(bits);
}

template<size_t nbits_, size_t es_>
  requires (nbits_ >= 2)
int32_t posit<nbits_, es_>::to_int32() const noexcept {
  auto bits = this->template to_bits<32>();
  return std::bit_cast<int32_t>(bits);
}

template<size_t nbits_, size_t es_>
  requires (nbits_ >= 2)
int64_t posit<nbits_, es_>::to_int64() const noexcept {
  auto bits = this->template to_bits<64>();
  return std::bit_cast<int64_t>(bits);
}

template<size_t nbits_, size_t es_>
  requires (nbits_ >= 2)
uint8_t posit<nbits_, es_>::to_uint8() const noexcept {
  auto bits = this->template to_bits<8>();
  return std::bit_cast<uint8_t>(bits);
}

template<size_t nbits_, size_t es_>
  requires (nbits_ >= 2)
uint16_t posit<nbits_, es_>::to_uint16() const noexcept {
  auto bits = this->template to_bits<16>();
  return std::bit_cast<uint16_t>(bits);
}

template<size_t nbits_, size_t es_>
  requires (nbits_ >= 2)
uint32_t posit<nbits_, es_>::to_uint32() const noexcept {
  auto bits = this->template to_bits<32>();
  return std::bit_cast<uint32_t>(bits);
}

template<size_t nbits_, size_t es_>
  requires (nbits_ >= 2)
uint64_t posit<nbits_, es_>::to_uint64() const noexcept {
  auto bits = this->template to_bits<64>();
  return std::bit_cast<uint64_t>(bits);
}

// ════════════════════════════════════════════════════════════════
// 整数 ↔ Posit（纯位操作，按位宽传参）
// ════════════════════════════════════════════════════════════════

namespace impl {
  // 整数右对齐值 → native-endian 字节数组
  template<size_t N>
  constexpr std::array<uint8_t, N> pack_int_to_bytes(
      size_t val, size_t int_nbits) noexcept {
    std::array<uint8_t, N> ret{};
    size_t mask = (int_nbits >= sizeof(size_t) * 8)
                  ? ~size_t{0}
                  : ((size_t{1} << int_nbits) - 1);
    val &= mask;
    if constexpr (std::endian::native == std::endian::little) {
      for (size_t i = 0; i < N; ++i)
        ret[i] = uint8_t(val >> (8 * i));
    } else {
      for (size_t i = 0; i < N; ++i)
        ret[i] = uint8_t(val >> (8 * (N - 1 - i)));
    }
    return ret;
  }
  // native-endian 字节数组 → 右对齐 size_t（补码）
  template<size_t N>
  constexpr size_t unpack_int_from_bytes(
      const std::array<uint8_t, N>& bytes) noexcept {
    static_assert(N <= sizeof(size_t), "整数位宽不能超过 limb_bits");
    size_t val = 0;
    if constexpr (std::endian::native == std::endian::little) {
      for (size_t i = 0; i < N; ++i)
        val |= size_t(bytes[i]) << (8 * i);
    } else {
      for (size_t i = 0; i < N; ++i)
        val = (val << 8) | bytes[i];
    }
    return val;
  }
} // namespace impl

  // ─── posit → N 位整数（native-endian 字节数组，补码）───
  template<size_t nbits_, size_t es_>
    requires (nbits_ >= 2)
  template<size_t int_nbits_>
  std::array<uint8_t, (int_nbits_ + 7) / 8>
  posit<nbits_, es_>::to_bits() const {
    using arr_t = std::array<uint8_t, (int_nbits_ + 7) / 8>;

    if (isinf()) return arr_t{};

    bool sign = signbit();
    posit abs_v = *this;
    if (sign) abs_v.negate();

    auto [k_abs, k_neg, pos] = abs_v.scan_regime();

    // |value| < 1
    if (k_neg) {
      // 检查是否 ≥ 0.5
      for (size_t bp = pos; bp < nbits; ++bp)
        if (abs_v.test(bp)) {
          size_t r = 1;
          if (sign) r = (~r + 1) & (int_nbits_ >= limb_bits ? ~size_t{0} : ((size_t{1} << int_nbits_) - 1));
          return impl::pack_int_to_bytes<sizeof(arr_t)>(r, int_nbits_);
        }
      return arr_t{};
    }

    // 读 exponent
    size_t exp_bits = std::min(es, nbits - pos);
    size_t exp_val  = abs_v.extract_bits(pos, exp_bits);
    pos += exp_bits;

    constexpr size_t scale = size_t{1} << es;
    size_t total_exp = k_abs * scale + exp_val;

    size_t frac_avail = (pos < nbits) ? nbits - pos : 0;
    size_t sig;
    if (frac_avail > 0)
      sig = (size_t{1} << frac_avail) | abs_v.extract_bits(pos, frac_avail);
    else
      sig = size_t{1} << frac_avail;

    size_t raw;
    if (total_exp > frac_avail) {
      size_t shift = total_exp - frac_avail;
      if (shift >= int_nbits_ - 1) {
        // 溢出 → 饱和到 INT_MAX/INT_MIN
        raw = sign ? (size_t{1} << (int_nbits_ - 1))
                   : ((size_t{1} << (int_nbits_ - 1)) - 1);
        return impl::pack_int_to_bytes<sizeof(arr_t)>(raw, int_nbits_);
      }
      raw = sig << shift;
      if (raw >> shift != sig) {
        raw = sign ? (size_t{1} << (int_nbits_ - 1))
                   : ((size_t{1} << (int_nbits_ - 1)) - 1);
        return impl::pack_int_to_bytes<sizeof(arr_t)>(raw, int_nbits_);
      }
    } else {
      size_t drop = frac_avail - total_exp;
      raw = sig >> drop;
      if (drop > 0) {
        bool bitNPlusOne = (sig >> (drop - 1)) & 1;
        size_t low = sig & ((size_t{1} << (drop - 1)) - 1);
        if (bitNPlusOne && ((raw & 1) || low != 0)) ++raw;
      }
    }

    if (sign) {
      raw = (~raw + 1) & (int_nbits_ >= limb_bits ? ~size_t{0} : ((size_t{1} << int_nbits_) - 1));
    }
    return impl::pack_int_to_bytes<sizeof(arr_t)>(raw, int_nbits_);
  }

  // ─── N 位整数（字节数组，补码）→ posit ───
  template<size_t nbits_, size_t es_>
    requires (nbits_ >= 2)
  template<size_t int_nbits_>
  posit<nbits_, es_> posit<nbits_, es_>::from_bits(
      const std::array<uint8_t, (int_nbits_ + 7) / 8>& bits) {
    size_t val = impl::unpack_int_from_bytes(bits);
    // 符号扩展
    if (int_nbits_ < limb_bits) {
      if ((val >> (int_nbits_ - 1)) & 1)
        val |= (~(size_t{0}) << int_nbits_);
    }

    bool sign = (val >> (int_nbits_ - 1)) & 1;
    size_t abs_val;
    if (sign) {
      abs_val = (~val + 1) & (int_nbits_ >= limb_bits ? ~size_t{0} : ((size_t{1} << int_nbits_) - 1));
    } else {
      abs_val = val;
    }
    if (abs_val == 0) return zero();

    // 找 MSB
    size_t log2_val = 0;
    size_t tmp = abs_val;
    while (tmp > 1) { tmp >>= 1; ++log2_val; }

    size_t frac_bits_total = log2_val;
    size_t frac_val = abs_val ^ (size_t{1} << log2_val);

    constexpr size_t pos_scale = size_t{1} << es;
    size_t k = log2_val / pos_scale;
    size_t exp_val = log2_val % pos_scale;

    // 检查 regime 溢出
    if (k + 2 > nbits - 2) {
      if (!sign) return maxpos();
      auto mp = maxpos(); mp.negate(); return mp;
    }

    posit result{};
    size_t rpos = 1;
    result.fill_ones(rpos, k + 1);
    rpos += k + 2;

    size_t exp_write = std::min(es, nbits - rpos);
    if (exp_write > 0) {
      result.set_bits(rpos, exp_write, exp_val & ((size_t{1} << exp_write) - 1));
      rpos += exp_write;
    }

    size_t frac_avail = (rpos < nbits) ? nbits - rpos : 0;
    if (frac_avail > 0 && frac_bits_total > 0) {
      if (frac_bits_total >= frac_avail) {
        size_t drop = frac_bits_total - frac_avail;
        size_t frac_out = frac_val >> drop;
        bool bitNPlusOne = (frac_val >> (drop - 1)) & 1;
        size_t low = frac_val & ((size_t{1} << (drop - 1)) - 1);
        if (bitNPlusOne && ((frac_out & 1) || low != 0)) {
          ++frac_out;
          if (frac_out >> frac_avail) frac_out >>= 1;
        }
        result.set_bits(rpos, frac_avail,
            frac_out & ((size_t{1} << frac_avail) - 1));
      } else {
        result.set_bits(rpos, frac_bits_total, frac_val);
      }
    }

    if (sign) result.negate();
    return result;
  }

}  // namespace myposit

#endif  // MYPOSIT_CONVERSION_HPP
