// Copyright 2026 The Argon Authors
// Licensed under the GNU General Public License v3.0; see Argon's LICENSE file.

#include "chrome/browser/ui/views/argon/argon_font.h"

#include <CoreText/CoreText.h>
#import <Foundation/Foundation.h>

#include <stdint.h>

#include <algorithm>
#include <map>
#include <string>
#include <tuple>
#include <vector>

#include "base/apple/bridging.h"
#include "base/apple/bundle_locations.h"
#include "base/apple/foundation_util.h"
#include "base/apple/scoped_cftyperef.h"
#include "base/files/file_path.h"
#include "base/no_destructor.h"
#include "chrome/browser/ui/views/argon/argon_prefs.h"

namespace {

// The family name in AlloVariable.ttf's name table.
constexpr char kFamily[] = "Allo Variable";

// OpenType axis tags ('wght', 'ROND', 'opsz'; multi-char literals warn).
constexpr uint32_t kWeightAxis = 0x77676874;
constexpr uint32_t kRoundnessAxis = 0x524f4e44;
constexpr uint32_t kOpticalSizeAxis = 0x6f70737a;

bool RegisterOnce() {
  static const bool registered = [] {
    const base::FilePath path = base::apple::FrameworkBundlePath()
                                    .Append("Resources")
                                    .Append("AlloVariable.ttf");
    base::apple::ScopedCFTypeRef<CFURLRef> url =
        base::apple::FilePathToCFURL(path);
    // On failure, FontList falls back to the system font.
    return url && CTFontManagerRegisterFontsForURL(
                      url.get(), kCTFontManagerScopeProcess, nullptr);
  }();
  return registered;
}

}  // namespace

void UseArgonFontAsDefault() {
  RegisterOnce();
  gfx::FontList::SetDefaultFontDescription(std::string(kFamily) + ", 13px");
}

gfx::FontList ArgonFont(int size, gfx::Font::Weight weight) {
  if (!RegisterOnce()) {
    // The system font, as FontList falls back to.
    return gfx::FontList(std::vector<std::string>{kFamily}, gfx::Font::NORMAL,
                         size, weight);
  }
  // Axes are set on the CTFont itself: a font list built from the family name
  // gets the default instance. gfx::Font::Derive returns this font unchanged
  // while size, style and weight stay the same, so the axes reach Skia.
  const int rond = argon::Settings::Load().rond;
  // One font (and so one Skia typeface) per variant; rows ask on every rebuild.
  static base::NoDestructor<
      std::map<std::tuple<int, gfx::Font::Weight, int>, gfx::FontList>>
      cache;
  const auto key = std::make_tuple(size, weight, rond);
  if (const auto it = cache->find(key); it != cache->end()) {
    return it->second;
  }
  const int wght = weight == gfx::Font::Weight::INVALID
                       ? static_cast<int>(gfx::Font::Weight::NORMAL)
                       : static_cast<int>(weight);
  NSDictionary* attributes = @{
    base::apple::CFToNSPtrCast(kCTFontFamilyNameAttribute) : @(kFamily),
    base::apple::CFToNSPtrCast(kCTFontVariationAttribute) : @{
      @(kWeightAxis) : @(wght),
      @(kRoundnessAxis) : @(rond),
      // As CSS's font-optical-sizing: auto, which the handoff draws with.
      @(kOpticalSizeAxis) : @(std::clamp(size, 9, 32)),
    },
  };
  base::apple::ScopedCFTypeRef<CTFontDescriptorRef> descriptor(
      CTFontDescriptorCreateWithAttributes(
          base::apple::NSToCFPtrCast(attributes)));
  base::apple::ScopedCFTypeRef<CTFontRef> font(
      CTFontCreateWithFontDescriptor(descriptor.get(), size, nullptr));
  return cache->emplace(key, gfx::FontList(gfx::Font(font.get())))
      .first->second;
}
