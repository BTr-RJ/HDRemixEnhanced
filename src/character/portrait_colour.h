#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include "character/evil_ryu_palette.h"

namespace ssf2t::character {
struct PortraitHsv { float h, s, v; };
inline PortraitHsv PortraitToHsv(uint8_t r, uint8_t g, uint8_t b) {
  const float red = r / 255.f, green = g / 255.f, blue = b / 255.f;
  const float high = std::max({red, green, blue}), low = std::min({red, green, blue});
  const float delta = high - low;
  float hue = 0;
  if (delta > 0) {
    if (high == red) hue = (green - blue) / delta;
    else if (high == green) hue = 2 + (blue - red) / delta;
    else hue = 4 + (red - green) / delta;
    hue /= 6;
    if (hue < 0) hue += 1;
  }
  return {hue, high > 0 ? delta / high : 0, high};
}
inline std::array<uint8_t, 3> PortraitFromHsv(PortraitHsv colour) {
  colour.h -= std::floor(colour.h);
  colour.s = std::clamp(colour.s, 0.f, 1.f);
  colour.v = std::clamp(colour.v, 0.f, 1.f);
  const float sector = colour.h * 6, fraction = sector - std::floor(sector);
  const float p = colour.v * (1 - colour.s);
  const float q = colour.v * (1 - fraction * colour.s);
  const float t = colour.v * (1 - (1 - fraction) * colour.s);
  std::array<float, 3> rgb;
  switch (int(sector) % 6) {
    case 0: rgb = {colour.v,t,p}; break;
    case 1: rgb = {q,colour.v,p}; break;
    case 2: rgb = {p,colour.v,t}; break;
    case 3: rgb = {p,q,colour.v}; break;
    case 4: rgb = {t,p,colour.v}; break;
    default: rgb = {colour.v,p,q}; break;
  }
  return {uint8_t(std::lround(rgb[0]*255)), uint8_t(std::lround(rgb[1]*255)), uint8_t(std::lround(rgb[2]*255))};
}

// Portrait indices are unrelated to the fight sheet. Transfer the change of
// each material's existing palette anchor, preserving the portrait's shading.
// This is applied only when uploading the P2 mirror texture; game colour bytes
// and the original resource remain untouched.
inline std::array<uint8_t, 3> MirrorPortraitRgb(uint8_t r, uint8_t g, uint8_t b,
                                             bool violent, const EvilRyuHdPalette& body) {
  auto colour = PortraitToHsv(r,g,b);
  int anchor = -1;
  if (!violent) {
    if ((colour.h < .018f || colour.h > .98f) && colour.s > .35f) anchor = 1;
    else if (colour.h > .59f && colour.h < .85f && colour.s > .08f) anchor = 80;
  } else {
    if ((colour.h < .025f || colour.h > .94f) && colour.s > .45f) anchor = 80;
    else if (colour.h >= .025f && colour.h < .095f && colour.s > .2f) anchor = 32;
  }
  if (anchor < 0) return {r,g,b};
  const auto& normal = body.colours[0];
  const auto& mirror = body.colours[kHdPaletteMirrorEntry];
  const size_t p = size_t(anchor) * 4;
  if (std::equal(normal.begin()+p,normal.begin()+p+4,mirror.begin()+p)) return {r,g,b};
  const auto from = PortraitToHsv(normal[p+3],normal[p+2],normal[p+1]);
  const auto to = PortraitToHsv(mirror[p+3],mirror[p+2],mirror[p+1]);
  if (from.s <= 0 || from.v <= 0) return {r,g,b};
  colour.h += to.h - from.h;
  colour.s *= to.s / from.s;
  colour.v *= to.v / from.v;
  return PortraitFromHsv(colour);
}
inline void MirrorPortraitPixels(uint8_t* bytes, size_t size, bool argb,
                                 bool violent, const EvilRyuHdPalette& body) {
  const size_t red = argb ? 1 : 3, blue = argb ? 3 : 1;
  for (size_t p = 0; p + 4 <= size; p += 4) {
    if (!bytes[p] || (bytes[p+red] == 255 && bytes[p+2] == 0 && bytes[p+blue] == 255)) continue;
    const auto colour = MirrorPortraitRgb(bytes[p+red],bytes[p+2],bytes[p+blue],violent,body);
    bytes[p+red] = colour[0]; bytes[p+2] = colour[1]; bytes[p+blue] = colour[2];
  }
}
}  // namespace ssf2t::character
