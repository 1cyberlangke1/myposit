// myposit/arithmetic.hpp — Posit 四则运算（多字实现）
// 全走 limbs 数组操作，不提取 size_t 右对齐值

#ifndef MYPOSIT_ARITHMETIC_HPP
#define MYPOSIT_ARITHMETIC_HPP

#include <cstring>
#include <climits>
#include <cstdint>
#include <type_traits>

namespace myposit {

// ── 多字数组辅助（纯 size_t[] 运算，不涉及 posit 内部）──

template <size_t N>
static constexpr void mw_shift_r(size_t* buf, size_t shift) noexcept {
  if (shift == 0 || N == 0) return;
  static constexpr size_t LB = CHAR_BIT * sizeof(size_t);
  size_t ws = shift / LB, bs = shift % LB;
  if (ws >= N) { for (size_t i = 0; i < N; ++i) buf[i] = 0; return; }
  if (bs == 0) {
    for (size_t i = 0; i < N - ws; ++i) buf[i] = buf[i + ws];
    for (size_t i = N - ws; i < N; ++i) buf[i] = 0;
  } else {
    for (size_t i = 0; i < N - ws; ++i) {
      size_t hi = buf[i + ws];
      size_t lo = (i + ws + 1 < N) ? buf[i + ws + 1] : 0;
      buf[i] = (hi >> bs) | (lo << (LB - bs));
    }
    for (size_t i = N - ws; i < N; ++i) buf[i] = 0;
  }
}

template <size_t N>
static constexpr void mw_shift_l(size_t* buf, size_t shift) noexcept {
  if (shift == 0 || N == 0) return;
  static constexpr size_t LB = CHAR_BIT * sizeof(size_t);
  size_t ws = shift / LB, bs = shift % LB;
  if (ws >= N) { for (size_t i = 0; i < N; ++i) buf[i] = 0; return; }
  if (bs == 0) {
    for (size_t i = N; i > ws; --i) buf[i - 1] = buf[i - 1 - ws];
    for (size_t i = 0; i < ws; ++i) buf[i] = 0;
  } else {
    for (size_t i = N; i > ws; --i) {
      size_t v = buf[i - 1 - ws];
      size_t lo = (i - 1 - ws > 0) ? buf[i - 1 - ws - 1] : 0;
      buf[i - 1] = (v << bs) | (lo >> (LB - bs));
    }
    for (size_t i = 0; i < ws; ++i) buf[i] = 0;
  }
}

// ── 加法（同号绝对值）──

template <size_t NB, size_t ES>
static constexpr posit<NB, ES> posit_addMags(
    const posit<NB, ES>& A, const posit<NB, ES>& B) noexcept {
  static constexpr size_t LB = CHAR_BIT * sizeof(size_t);
  static constexpr size_t NW = (NB + LB - 1) / LB;
  static constexpr size_t SC = size_t{1} << ES;
  static constexpr size_t EM = SC - 1; 
  using wordbuf = size_t[NW + 1];

  if (A < B) return posit_addMags(B, A);

  auto [ka, kn, pA] = A.scan_regime();
  auto [kb, kbn, pB] = B.scan_regime();
  int kA = kn ? -int(ka) : int(ka);
  int kB = kbn ? -int(kb) : int(kb);

  size_t eA = 0, eB = 0;
  size_t eb = (ES < NB - pA) ? ES : (NB - pA);
  for (size_t i = 0; i < eb; ++i) eA = (eA << 1) | (A.test(pA + i) ? 1 : 0);
  eb = (ES < NB - pB) ? ES : (NB - pB);
  for (size_t i = 0; i < eb; ++i) eB = (eB << 1) | (B.test(pB + i) ? 1 : 0);

  // fraction: test() 逐位提取 + 隐含 1 在 buf MSB
  auto extract_frac = [&](const posit<NB, ES>& p, size_t st, size_t* buf) {
    for (size_t i = 0; i < NW + 1; ++i) buf[i] = 0;
    buf[0] = size_t{1} << (LB - 1);  // 隐含 1
    for (size_t i = 0; st + i < NB && i + 1 < (NW + 1) * LB; ++i)
      if (p.test(st + i)) {
        size_t w = (i + 1) / LB;
        size_t b = LB - 1 - (i + 1) % LB;
        buf[w] |= size_t{1} << b;
      }
  };
  wordbuf fa, fb;
  extract_frac(A, pA + ES, fa);
  extract_frac(B, pB + ES, fb);

  // 对齐
  int diff = (kA * int(SC) + int(eA)) - (kB * int(SC) + int(eB));
  if (diff > 0) mw_shift_r<NW + 1>(fb, size_t(diff));

  // 加法
  size_t carry = 0;
  for (size_t i = NW + 1; i > 0;) {
    --i;
    size_t sum = fa[i] + fb[i] + carry;
    carry = (sum < fa[i] + carry) ? 1 : 0;
    fa[i] = sum;
  }

  int kZ = kA, eZ = int(eA);

  // 进位
  if (carry) {
    ++eZ; if (eZ >= int(SC)) { ++kZ; eZ = 0; }
    for (size_t i = NW + 1; i > 0;) {
      --i;
      size_t lo = (i > 0) ? (fa[i - 1] & 1) : 0;
      fa[i] = (fa[i] >> 1) | (lo << (LB - 1));
    }
    fa[0] |= size_t{1} << (LB - 1);
  }

  // 归一化
  bool zero = true;
  for (size_t i = 0; i < NW + 1; ++i) if (fa[i]) { zero = false; break; }
  if (zero) return {};

  int guard = int(NB) * 2;
  while (!((fa[0] >> (LB - 1)) & 1) && guard > 0) {
    mw_shift_l<NW + 1>(fa, 1);
    if (eZ <= 0) { eZ = int(EM); --kZ; } else --eZ;
    --guard;
  }

  // encode
  posit<NB, ES> res;
  size_t pos = 1;

  if (kZ >= 0) {
    for (int i = 0; i < kZ + 1 && pos < NB; ++i) { res.set(pos); ++pos; }
    if (pos < NB) ++pos;
  } else {
    pos += size_t(-kZ);
    if (pos < NB) res.set(pos);
    ++pos;
  }

  for (size_t i = 0; i < ES && pos < NB; ++i, ++pos)
    if ((size_t(eZ) >> (ES - 1 - i)) & 1) res.set(pos);

  // fraction 写回（跳过隐含 1）
  for (size_t i = 0; pos + i < NB && i + 1 < (NW + 1) * LB; ++i) {
    size_t w = (i + 1) / LB;
    size_t b = LB - 1 - (i + 1) % LB;
    if ((fa[w] >> b) & 1) res.set(pos + i);
  }

  return res;
}

// ── 减法（异号绝对值）──

template <size_t NB, size_t ES>
static constexpr posit<NB, ES> posit_subMags(
    const posit<NB, ES>& A, const posit<NB, ES>& B) noexcept {
  static constexpr size_t LB = CHAR_BIT * sizeof(size_t);
  static constexpr size_t NW = (NB + LB - 1) / LB;
  static constexpr size_t SC = size_t{1} << ES;
  static constexpr size_t EM = SC - 1; 
  using wordbuf = size_t[NW + 1];

  if (A < B) { auto r = posit_subMags(B, A); r.negate(); return r; }
  if (A == B) return {};

  auto [ka, kn, pA] = A.scan_regime();
  auto [kb, kbn, pB] = B.scan_regime();
  int kA = kn ? -int(ka) : int(ka);
  int kB = kbn ? -int(kb) : int(kb);

  size_t eA = 0, eB = 0;
  size_t eb = (ES < NB - pA) ? ES : (NB - pA);
  for (size_t i = 0; i < eb; ++i) eA = (eA << 1) | (A.test(pA + i) ? 1 : 0);
  eb = (ES < NB - pB) ? ES : (NB - pB);
  for (size_t i = 0; i < eb; ++i) eB = (eB << 1) | (B.test(pB + i) ? 1 : 0);

  wordbuf fa, fb;
  auto extract_frac = [&](const posit<NB, ES>& p, size_t st, size_t* buf) {
    for (size_t i = 0; i < NW + 1; ++i) buf[i] = 0;
    buf[0] = size_t{1} << (LB - 1);
    for (size_t i = 0; st + i < NB && i + 1 < (NW + 1) * LB; ++i)
      if (p.test(st + i)) {
        size_t w = (i + 1) / LB;
        size_t b = LB - 1 - (i + 1) % LB;
        buf[w] |= size_t{1} << b;
      }
  };
  extract_frac(A, pA + ES, fa);
  extract_frac(B, pB + ES, fb);
  fb[0] |= size_t{1} << (LB - 1);

  int diff = (kA * int(SC) + int(eA)) - (kB * int(SC) + int(eB));
  if (diff > 0) mw_shift_r<NW + 1>(fb, size_t(diff));

  // 减法
  size_t borrow = 0;
  for (size_t i = NW + 1; i > 0;) {
    --i;
    if (fa[i] < fb[i] + borrow) {
      fa[i] = fa[i] - fb[i] - borrow; borrow = 1;
    } else {
      fa[i] = fa[i] - fb[i] - borrow; borrow = 0;
    }
  }

  int kZ = kA, eZ = int(eA);
  bool zero = true;
  for (size_t i = 0; i < NW + 1; ++i) if (fa[i]) { zero = false; break; }
  if (zero) return {};

  int guard = int(NB) * 2;
  while (!((fa[0] >> (LB - 1)) & 1) && guard > 0) {
    mw_shift_l<NW + 1>(fa, 1);
    if (eZ <= 0) { eZ = int(EM); --kZ; } else --eZ;
    --guard;
  }

  // encode（同 addMags）
  posit<NB, ES> res;
  size_t pos = 1;
  if (kZ >= 0) {
    for (int i = 0; i < kZ + 1 && pos < NB; ++i) { res.set(pos); ++pos; }
    if (pos < NB) ++pos;
  } else {
    pos += size_t(-kZ);
    if (pos < NB) res.set(pos);
    ++pos;
  }
  for (size_t i = 0; i < ES && pos < NB; ++i, ++pos)
    if ((size_t(eZ) >> (ES - 1 - i)) & 1) res.set(pos);
  for (size_t i = 0; pos + i < NB && i + 1 < (NW + 1) * LB; ++i) {
    size_t w = (i + 1) / LB;
    size_t b = LB - 1 - (i + 1) % LB;
    if ((fa[w] >> b) & 1) res.set(pos + i);
  }
  return res;
}

// ── 乘法 ──

template <size_t NB, size_t ES>
static constexpr posit<NB, ES> posit_mul(
    const posit<NB, ES>& A, const posit<NB, ES>& B) noexcept {
  static constexpr size_t LB = CHAR_BIT * sizeof(size_t);
  static constexpr size_t NW = (NB + LB - 1) / LB;
  static constexpr size_t SC = size_t{1} << ES;
  static constexpr size_t EM = SC - 1; 
  (void)EM;
  using wordbuf = size_t[NW + 1];
  using prod2x = size_t[2 * (NW + 1)];

  bool sgn = A.signbit() ^ B.signbit();
  posit<NB, ES> aa = A; if (A.signbit()) aa.negate();
  posit<NB, ES> bb = B; if (B.signbit()) bb.negate();

  auto [ka, kn, pA] = aa.scan_regime();
  auto [kb, kbn, pB] = bb.scan_regime();
  int kZ = (kn ? -int(ka) : int(ka)) + (kbn ? -int(kb) : int(kb));

  size_t eA = 0, eB = 0;
  for (size_t i = 0; i < ES && pA + i < NB; ++i) eA = (eA << 1) | (aa.test(pA + i) ? 1 : 0);
  for (size_t i = 0; i < ES && pB + i < NB; ++i) eB = (eB << 1) | (bb.test(pB + i) ? 1 : 0);
  int eZ = int(eA) + int(eB);
  if (eZ >= int(SC)) { ++kZ; eZ -= int(SC); }

  // extract fractions
  auto ext = [&](const posit<NB, ES>& p, size_t st, size_t* buf) {
    for (size_t i = 0; i < NW + 1; ++i) buf[i] = 0;
    buf[0] = size_t{1} << (LB - 1);
    for (size_t i = 0; st + i < NB && i + 1 < (NW + 1) * LB; ++i)
      if (p.test(st + i)) { size_t w = (i + 1) / LB, b = LB - 1 - (i + 1) % LB; buf[w] |= size_t{1} << b; }
  };
  wordbuf fa, fb;
  ext(aa, pA + ES, fa);
  ext(bb, pB + ES, fb);

  // MSB-first 乘法：裂乘结果直接写 MSB 优先，后续不再反转
  prod2x prod = {};
  bool mul_overflow = false, cascade_overflow = false;
  size_t N = 2 * (NW + 1);
  for (size_t i = 0; i < NW + 1; ++i) {
    for (size_t j = 0; j < NW + 1; ++j) {
      size_t al = fa[i] & 0xFFFFFFFF, ah = fa[i] >> 32;
      size_t bl = fb[j] & 0xFFFFFFFF, bh = fb[j] >> 32;
      size_t p00 = al * bl, p01 = al * bh;
      size_t p10 = ah * bl, p11 = ah * bh;
      size_t mid = p01 + p10;
      size_t ml = mid & 0xFFFFFFFF, mh = mid >> 32;
      size_t p0l = p00 & 0xFFFFFFFF, p0h = p00 >> 32;
      size_t ls = p0h + ml;
      size_t lo = ((ls & 0xFFFFFFFF) << 32) | p0l;
      size_t hi = p11 + mh + (ls >> 32);
      // MSB-first: idx 更显著，hi（更显著 64bit）→ prod[idx]，lo → prod[idx+1]
      size_t idx = i + j;
      size_t s0 = prod[idx] + hi;
      prod[idx] = s0;
      size_t c = (s0 < hi) ? 1 : 0;
      size_t s1 = prod[idx + 1] + lo + c;
      prod[idx + 1] = s1;
      if (s1 < lo + c) {
        size_t k = idx;
        while (true) { if (++prod[k]) break; if (k == 0) { cascade_overflow = true; break; } --k; }
      }
      if (i == 0 && j == 0 && (hi >> (LB - 1)) & 1) mul_overflow = true;
    }
  }

  bool zero = true;
  for (size_t i = 0; i < N; ++i) if (prod[i]) { zero = false; break; }
  if (zero) return {};

  // overflow：hi MSB 或 cascade 到 buffer 顶
  if (mul_overflow || cascade_overflow) {
    for (size_t i = N; i > 0;) {
      --i; size_t lo = (i > 0) ? (prod[i - 1] & 1) : 0;
      prod[i] = (prod[i] >> 1) | (lo << (LB - 1));
    }
    ++eZ; if (eZ >= int(SC)) { eZ = 0; ++kZ; }
  }

  // CLZ：从 MSW（index 0）开始
  size_t clz = 0;
  for (size_t i = 0; i < N; ++i) {
    if (prod[i] == 0) { clz += LB; continue; }
    clz += size_t(std::countl_zero(prod[i])); break;
  }
  size_t msb = clz;  // 第一个 1 的位置（0 = buffer MSB）

  // 对齐到 fz[0] MSB
  wordbuf fz = {};
  if (msb > 0) {
    size_t sl = msb;
    size_t ws = sl / LB, bs = sl % LB;
    if (ws > 0) {
      for (size_t i = 0; i < N - ws; ++i) prod[i] = prod[i + ws];
      for (size_t i = N - ws; i < N; ++i) prod[i] = 0;
    }
    if (bs > 0) {
      size_t carry = 0;
      for (size_t i = N; i > 0;) {
        --i; size_t nxt = prod[i] >> (LB - bs);
        prod[i] = (prod[i] << bs) | carry; carry = nxt;
      }
    }
  }
  for (size_t i = 0; i < NW + 1; ++i) fz[i] = prod[i];

  // encode
  posit<NB, ES> res;
  size_t pos = 1;
  if (kZ >= 0) {
    for (int i = 0; i < kZ + 1 && pos < NB; ++i) { res.set(pos); ++pos; }
    if (pos < NB) ++pos;
  } else {
    pos += size_t(-kZ);
    if (pos < NB) res.set(pos);
    ++pos;
  }
  for (size_t i = 0; i < ES && pos < NB; ++i, ++pos)
    if ((size_t(eZ) >> (ES - 1 - i)) & 1) res.set(pos);
  for (size_t i = 0; pos + i < NB && i + 1 < (NW + 1) * LB; ++i) {
    size_t w = (i + 1) / LB, b = LB - 1 - (i + 1) % LB;
    if ((fz[w] >> b) & 1) res.set(pos + i);
  }
  if (sgn) res.negate();
  return res;
}

// ── 除法 ──

template <size_t NB, size_t ES>
static constexpr posit<NB, ES> posit_div(
    const posit<NB, ES>& A, const posit<NB, ES>& B) noexcept {
  static constexpr size_t LB = CHAR_BIT * sizeof(size_t);
  static constexpr size_t NW = (NB + LB - 1) / LB;
  static constexpr size_t SC = size_t{1} << ES;
  static constexpr size_t EM = SC - 1; 
  (void)EM;
  using wordbuf = size_t[NW + 1];
  using prod2x = size_t[2 * (NW + 1)];

  bool sgn = A.signbit() ^ B.signbit();
  if (B.iszero()) return posit<NB, ES>::inf();
  if (A.iszero()) return {};
  posit<NB, ES> aa = A; if (A.signbit()) aa.negate();
  posit<NB, ES> bb = B; if (B.signbit()) bb.negate();

  auto [ka, kn, pA] = aa.scan_regime();
  auto [kb, kbn, pB] = bb.scan_regime();
  int kZ = (kn ? -int(ka) : int(ka)) - (kbn ? -int(kb) : int(kb));

  size_t eA = 0, eB = 0;
  for (size_t i = 0; i < ES && pA + i < NB; ++i) eA = (eA << 1) | (aa.test(pA + i) ? 1 : 0);
  for (size_t i = 0; i < ES && pB + i < NB; ++i) eB = (eB << 1) | (bb.test(pB + i) ? 1 : 0);
  int eZ = int(eA) - int(eB);
  if (eZ < 0) { eZ += int(SC); --kZ; }

  auto ext = [&](const posit<NB, ES>& p, size_t st, size_t* buf) {
    for (size_t i = 0; i < NW + 1; ++i) buf[i] = 0;
    buf[0] = size_t{1} << (LB - 1);
    for (size_t i = 0; st + i < NB && i + 1 < (NW + 1) * LB; ++i)
      if (p.test(st + i)) { size_t w = (i + 1) / LB, b = LB - 1 - (i + 1) % LB; buf[w] |= size_t{1} << b; }
  };
  wordbuf fa, fb;
  ext(aa, pA + ES, fa);
  ext(bb, pB + ES, fb);

  // long division: quotient = fa / fb, 无预对齐/adj/bit-1
  prod2x dd = {};
  for (size_t i = 0; i < NW + 1; ++i) dd[i] = fa[i];
  wordbuf quot = {};

  // 第一步：无移位比较整数位
  {
    bool ge = true;
    for (size_t i = 0; i <= NW; ++i) {
      if (dd[i] > fb[i]) break;
      if (dd[i] < fb[i]) { ge = false; break; }
    }
    if (ge) {
      quot[0] |= size_t{1} << (LB - 1);
      size_t borrow = 0;
      for (size_t i = 2 * (NW + 1); i > 0;) {
        --i; size_t fbv = (i <= NW) ? fb[i] : 0;
        if (dd[i] < fbv + borrow) { dd[i] = dd[i] - fbv - borrow; borrow = 1; }
        else { dd[i] = dd[i] - fbv - borrow; borrow = 0; }
      }
    }
  }

  // 剩余位：移位 → 比较 → 减
  for (size_t bit = (NW + 1) * LB - 1; bit > 0;) {
    --bit;
    size_t carry = 0;
    for (size_t i = 2 * (NW + 1); i > 0;) {
      --i; size_t nxt = dd[i] >> (LB - 1);
      dd[i] = (dd[i] << 1) | carry; carry = nxt;
    }
    bool ge = false;
    if (carry) {
      ge = true;
    } else {
      for (size_t i = 0; i <= NW; ++i) {
        if (dd[i] > fb[i]) { ge = true; break; }
        if (dd[i] < fb[i]) break;
        if (i == NW) ge = true;
      }
    }
    if (ge) {
      // MSB-first 位写入
      size_t p = (NW + 1) * LB - 1 - bit;
      size_t qw = p / LB, qb = LB - 1 - p % LB;
      quot[qw] |= size_t{1} << qb;
      size_t borrow = 0;
      for (size_t i = 2 * (NW + 1); i > 0;) {
        --i; size_t fbv = (i <= NW) ? fb[i] : 0;
        if (dd[i] < fbv + borrow) { dd[i] = dd[i] - fbv - borrow; borrow = 1; }
        else { dd[i] = dd[i] - fbv - borrow; borrow = 0; }
      }
    }
  }

  // 归一化
  wordbuf fz;
  for (size_t i = 0; i < NW + 1; ++i) fz[i] = quot[i];
  bool zero = true;
  for (size_t i = 0; i < NW + 1; ++i) if (fz[i]) { zero = false; break; }
  if (zero) return {};

  {
    int guard = int(NB) * 2;
    while (!((fz[0] >> (LB - 1)) & 1) && guard > 0) {
      size_t carry = 0;
      for (size_t i = NW + 1; i > 0;) {
        --i; size_t nxt = fz[i] >> (LB - 1);
        fz[i] = (fz[i] << 1) | carry; carry = nxt;
      }
      if (eZ <= 0) { eZ = int(EM); --kZ; } else --eZ;
      --guard;
    }
  }

  // encode
  posit<NB, ES> res;
  size_t pos = 1;
  if (kZ >= 0) {
    for (int i = 0; i < kZ + 1 && pos < NB; ++i) { res.set(pos); ++pos; }
    if (pos < NB) ++pos;
  } else {
    pos += size_t(-kZ);
    if (pos < NB) res.set(pos);
    ++pos;
  }
  for (size_t i = 0; i < ES && pos < NB; ++i, ++pos)
    if ((size_t(eZ) >> (ES - 1 - i)) & 1) res.set(pos);
  for (size_t i = 0; pos + i < NB && i + 1 < (NW + 1) * LB; ++i) {
    size_t w = (i + 1) / LB, b = LB - 1 - (i + 1) % LB;
    if ((fz[w] >> b) & 1) res.set(pos + i);
  }
  if (sgn) res.negate();
  return res;
}

// ════════════════════════════════════════════════════════════════
// 运算符
// ════════════════════════════════════════════════════════════════

template <size_t nbits_, size_t es_>
  requires(nbits_ >= 2)
constexpr posit<nbits_, es_> operator+(
    const posit<nbits_, es_>& a, const posit<nbits_, es_>& b) noexcept {
  if (a.isinf() || b.isinf()) return posit<nbits_, es_>::inf();
  if (a.iszero()) return b;
  if (b.iszero()) return a;
  posit<nbits_, es_> aa = a; if (a.signbit()) aa.negate();
  posit<nbits_, es_> bb = b; if (b.signbit()) bb.negate();
  if (a.signbit() == b.signbit()) {
    // 同号 → 加
    auto r = posit_addMags(aa, bb);
    if (a.signbit()) r.negate();
    return r;
  }
  // 异号 → 减。结果符号取绝对值大的那个的符号
  if (aa >= bb) {
    auto r = posit_subMags(aa, bb);
    if (a.signbit()) r.negate();
    return r;
  } else {
    auto r = posit_subMags(bb, aa);
    if (b.signbit()) r.negate();
    return r;
  }
}

template <size_t nbits_, size_t es_>
  requires(nbits_ >= 2)
constexpr posit<nbits_, es_> operator-(
    const posit<nbits_, es_>& a, const posit<nbits_, es_>& b) noexcept {
  if (a.isinf() || b.isinf()) return posit<nbits_, es_>::inf();
  if (a.iszero()) return -b;
  if (b.iszero()) return a;
  posit<nbits_, es_> aa = a; if (a.signbit()) aa.negate();
  // a - b = a + (-b)，直接让 -b 走 operator+ 的分支逻辑
  posit<nbits_, es_> nb = b; nb.negate();
  if (a.signbit() == nb.signbit()) {
    posit<nbits_, es_> bb = nb; if (nb.signbit()) bb.negate();
    auto r = posit_addMags(aa, bb);
    if (a.signbit()) r.negate();
    return r;
  } else {
    posit<nbits_, es_> bb = nb; if (nb.signbit()) bb.negate();
    if (aa >= bb) {
      auto r = posit_subMags(aa, bb);
      if (a.signbit()) r.negate();
      return r;
    } else {
      auto r = posit_subMags(bb, aa);
      if (nb.signbit()) r.negate();
      return r;
    }
  }
}

template <size_t nbits_, size_t es_>
  requires(nbits_ >= 2)
constexpr posit<nbits_, es_> operator*(
    const posit<nbits_, es_>& a, const posit<nbits_, es_>& b) noexcept {
  if (a.isinf() || b.isinf()) return posit<nbits_, es_>::inf();
  if (a.iszero() || b.iszero()) return posit<nbits_, es_>::zero();
  return posit_mul(a, b);
}

template <size_t nbits_, size_t es_>
  requires(nbits_ >= 2)
constexpr posit<nbits_, es_> operator/(
    const posit<nbits_, es_>& a, const posit<nbits_, es_>& b) noexcept {
  if (a.isinf() || b.isinf()) return posit<nbits_, es_>::inf();
  if (b.iszero()) return posit<nbits_, es_>::inf();
  if (a.iszero()) return posit<nbits_, es_>::zero();
  return posit_div(a, b);
}

template <size_t nbits_, size_t es_>
  requires(nbits_ >= 2)
constexpr posit<nbits_, es_> operator-(const posit<nbits_, es_>& p) noexcept {
  posit<nbits_, es_> r = p; r.negate(); return r;
}

}  // namespace myposit

#endif  // MYPOSIT_ARITHMETIC_HPP
