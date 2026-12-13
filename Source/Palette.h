// 画面の色の一覧。色を変えたいときは、このファイルだけを直してください(0xRRGGBB)
#pragma once
#include <cstdint>

namespace uro::colour
{
// 空(上から下へ)
inline constexpr std::uint32_t sky[5]   = { 0x56687e, 0x728a98, 0x96b0b0, 0xc0cec2, 0xe6dccc };
inline constexpr std::uint32_t sun      = 0xf2ece0;
inline constexpr std::uint32_t hillFar  = 0x8ea29e;
inline constexpr std::uint32_t hillNear = 0x6e8688;
inline constexpr std::uint32_t water    = 0x748c92;
inline constexpr std::uint32_t wave     = 0xaac0ba;
// マイク・拡声器・看板
inline constexpr std::uint32_t micBody  = 0xb4aca6;
inline constexpr std::uint32_t micSide  = 0x7e767e;
inline constexpr std::uint32_t micTop   = 0xdcd4ca;
inline constexpr std::uint32_t grill    = 0x4a4452;
inline constexpr std::uint32_t band     = 0xc08a90;
inline constexpr std::uint32_t stand    = 0x3c3a48;
inline constexpr std::uint32_t pole     = 0x50586a;
inline constexpr std::uint32_t horn     = 0xd2c6b6;
inline constexpr std::uint32_t hornIn   = 0x66606e;
inline constexpr std::uint32_t sign     = 0xd8c8bc;
inline constexpr std::uint32_t signInk  = 0x9a6e78;
inline constexpr std::uint32_t title    = 0xfaf2e6;
inline constexpr std::uint32_t mote     = 0xf4ecdc;
// 本体とつまみ
inline constexpr std::uint32_t body     = 0xc4bcb0;
inline constexpr std::uint32_t panel    = 0xcec6ba;
inline constexpr std::uint32_t edge     = 0x787074;
inline constexpr std::uint32_t ink      = 0x342e3e;
inline constexpr std::uint32_t dim      = 0x625a68;
inline constexpr std::uint32_t knob     = 0x9a747c;
inline constexpr std::uint32_t knobLit  = 0xbc9aa0;
inline constexpr std::uint32_t knobDark = 0x68485a;
inline constexpr std::uint32_t pointer  = 0xf4ece0;
inline constexpr std::uint32_t lcd      = 0x2c2436;
inline constexpr std::uint32_t lcdText  = 0xa8d8c4;
inline constexpr std::uint32_t lampOn   = 0xe88064;
inline constexpr std::uint32_t lampOff  = 0x786e70;
inline constexpr std::uint32_t capOn    = 0xd6d2cc;
inline constexpr std::uint32_t capOff   = 0xaaa4a0;
inline constexpr std::uint32_t meterOff = 0xa8a098;
} // namespace uro::colour
