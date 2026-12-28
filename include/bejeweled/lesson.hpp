#pragma once

#include "bejeweled/contracts.hpp"

namespace bejeweled::lesson {

// 课件第 5 页。现场演示和联调测试共用同一个初盘。
inline constexpr BoardSnapshot board{{
    {Gem::red, Gem::green, Gem::yellow, Gem::purple, Gem::red, Gem::green},
    {Gem::green, Gem::yellow, Gem::purple, Gem::red, Gem::green, Gem::yellow},
    {Gem::yellow, Gem::blue, Gem::red, Gem::blue, Gem::green, Gem::purple},
    {Gem::purple, Gem::red, Gem::blue, Gem::green, Gem::yellow, Gem::red},
    {Gem::red, Gem::green, Gem::yellow, Gem::purple, Gem::red, Gem::green},
    {Gem::green, Gem::yellow, Gem::purple, Gem::red, Gem::green, Gem::yellow},
}};

inline constexpr std::array refill{Gem::green, Gem::yellow, Gem::purple,
                                   Gem::green, Gem::yellow, Gem::purple};
inline constexpr std::array cascade{Gem::red, Gem::red, Gem::green,
                                    Gem::green, Gem::yellow, Gem::purple};

}  // namespace bejeweled::lesson
