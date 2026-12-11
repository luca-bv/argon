// Copyright 2026 The Argon Authors
// Licensed under the GNU General Public License v3.0; see Argon's LICENSE file.

#include "chrome/browser/ui/color/argon_color_mixer.h"

#include "chrome/browser/ui/color/chrome_color_id.h"
#include "chrome/browser/ui/views/argon/argon_prefs.h"
#include "components/tab_groups/tab_group_color.h"
#include "third_party/skia/include/core/SkColor.h"
#include "ui/color/color_id.h"
#include "ui/color/color_mixer.h"
#include "ui/color/color_provider.h"
#include "ui/color/color_provider_key.h"
#include "ui/color/color_recipe.h"

void AddArgonColorMixer(ui::ColorProvider* provider,
                        const ui::ColorProviderKey& key) {
  if (key.custom_theme ||
      key.contrast_mode == ui::ColorProviderKey::ContrastMode::kHigh) {
    return;
  }
  const bool dark = key.color_mode == ui::ColorProviderKey::ColorMode::kDark;
  // Paper #f3f1ed on a white page; Dark #1c1b19 on #272623.
  const SkColor frame =
      dark ? SkColorSetRGB(0x1c, 0x1b, 0x19) : SkColorSetRGB(0xf3, 0xf1, 0xed);
  const SkColor page = dark ? SkColorSetRGB(0x27, 0x26, 0x23) : SK_ColorWHITE;

  ui::ColorMixer& mixer = provider->AddMixer();
  mixer[ui::kColorFrameActive] = {frame};
  mixer[ui::kColorFrameInactive] = {frame};
  mixer[kColorToolbar] = {page};

  // Space colors are tab group colors, drawn in the handoff's hues
  // (argon::kSpaceHues). The dialog color also becomes the window's user
  // color while the space is focused, which the Tinted tone keys on.
  using tab_groups::TabGroupColorId;
  struct GroupColorIds {
    TabGroupColorId color;
    ui::ColorId active, inactive, dialog, context_menu;
  };
  static constexpr GroupColorIds kGroupColors[] = {
      {TabGroupColorId::kGrey, kColorTabGroupTabStripFrameActiveGrey,
       kColorTabGroupTabStripFrameInactiveGrey, kColorTabGroupDialogGrey,
       kColorTabGroupContextMenuGrey},
      {TabGroupColorId::kBlue, kColorTabGroupTabStripFrameActiveBlue,
       kColorTabGroupTabStripFrameInactiveBlue, kColorTabGroupDialogBlue,
       kColorTabGroupContextMenuBlue},
      {TabGroupColorId::kRed, kColorTabGroupTabStripFrameActiveRed,
       kColorTabGroupTabStripFrameInactiveRed, kColorTabGroupDialogRed,
       kColorTabGroupContextMenuRed},
      {TabGroupColorId::kYellow, kColorTabGroupTabStripFrameActiveYellow,
       kColorTabGroupTabStripFrameInactiveYellow, kColorTabGroupDialogYellow,
       kColorTabGroupContextMenuYellow},
      {TabGroupColorId::kGreen, kColorTabGroupTabStripFrameActiveGreen,
       kColorTabGroupTabStripFrameInactiveGreen, kColorTabGroupDialogGreen,
       kColorTabGroupContextMenuGreen},
      {TabGroupColorId::kPink, kColorTabGroupTabStripFrameActivePink,
       kColorTabGroupTabStripFrameInactivePink, kColorTabGroupDialogPink,
       kColorTabGroupContextMenuPink},
      {TabGroupColorId::kPurple, kColorTabGroupTabStripFrameActivePurple,
       kColorTabGroupTabStripFrameInactivePurple, kColorTabGroupDialogPurple,
       kColorTabGroupContextMenuPurple},
      {TabGroupColorId::kCyan, kColorTabGroupTabStripFrameActiveCyan,
       kColorTabGroupTabStripFrameInactiveCyan, kColorTabGroupDialogCyan,
       kColorTabGroupContextMenuCyan},
      {TabGroupColorId::kOrange, kColorTabGroupTabStripFrameActiveOrange,
       kColorTabGroupTabStripFrameInactiveOrange, kColorTabGroupDialogOrange,
       kColorTabGroupContextMenuOrange},
  };
  for (const GroupColorIds& ids : kGroupColors) {
    const argon::SpaceHue& hue = argon::HueOf(ids.color);
    const SkColor accent = dark ? hue.accent_dark : hue.accent;
    mixer[ids.active] = {accent};
    mixer[ids.inactive] = {accent};
    mixer[ids.dialog] = {accent};
    mixer[ids.context_menu] = {accent};
  }
}
