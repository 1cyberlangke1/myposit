# myposit — C++23 Posit (Unum Type III)

C++23 posit arithmetic，支持**任意位宽**（8–2048+）。核心为头文件，`#include "myposit.hpp"` 即可使用。

## 功能

- 四则运算：`+` `-` `*` `/`
- IEEE 754 ↔ Posit 转换（binary16/32/64/128）
- 整数 ↔ Posit 转换（int8–int64, uint8–uint64）
- 比较：`==` `<=>` `signbit()` `iszero()` `isinf()`
- 特殊值：`zero()` `inf()` `maxpos()` `minpos()`

## 要求

- C++23
- CMake 3.20+

## 使用

```cpp
#include "myposit.hpp"
using namespace myposit;

posit<32, 2> a = posit<32, 2>::from_double(1.5);
posit<32, 2> b = posit<32, 2>::from_double(2.5);
auto c = a * b;       // 3.75
auto d = a / b;       // 0.6
auto e = a + b;       // 4.0
auto f = a - b;       // -1.0
```

```cpp
// 多字
posit<512, 3> p = posit<512, 3>::from_double(1.0);
posit<512, 3> q = p + p;  // 2.0
```

## 构建 & 测试

```bash
cmake -B build -G "MinGW Makefiles"
cmake --build build
cd build && ctest
```

## 文件

| 文件 | 内容 |
|------|------|
| `include/myposit.hpp` | 核心模板 |
| `include/myposit/conversion.hpp` | 类型转换 |
| `include/myposit/arithmetic.hpp` | 四则运算 |
| `tests/test_arithmetic.cpp` | 窄字测试（~1800 项） |
| `tests/test_multiword.cpp` | 多字测试（6000+ 项） |

## 参考

- [Posit Standard 2022](https://posithub.org/docs/Posits4.pdf)
- [SoftPosit](https://gitlab.com/cerlane/SoftPosit)

## 许可证

MIT © 2025–2026 1cyberlangke1
