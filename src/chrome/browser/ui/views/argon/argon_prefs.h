// Copyright 2026 The Argon Authors
// Licensed under the GNU General Public License v3.0; see Argon's LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_ARGON_ARGON_PREFS_H_
#define CHROME_BROWSER_UI_VIEWS_ARGON_ARGON_PREFS_H_

#include <array>
#include <iterator>
#include <optional>
#include <vector>

#include "base/time/time.h"
#include "components/tab_groups/tab_group_color.h"
#include "third_party/skia/include/core/SkColor.h"
#include "ui/color/color_provider_key.h"

class PrefRegistrySimple;
class PrefService;

// The parts of Argon's chrome that a layout places in a zone
// (design_handoff_argon_browser/README.md, "Modules"). Each zone draws its
// list in order.
enum class ArgonModule {
  kNavigation,  // "nav": back, forward, reload, and the site unless "address"
                // has a row of its own.
  kAddress,     // "address": the site (opens ⌘L).
  kSpaceName,   // "spaceName"
  kDivider,  // "divider": skipped when nothing is drawn since the last one.
  kPinned,     // "favorites": global pins (Chromium-pinned tabs).
  kSpacePins,  // "pinned": the space's own pins (argon_pins.h).
  kLoose,      // "loose": temporary tabs.
  kNewTab,     // "newTab": "+ New", with "Clear" while there are loose tabs
               // (unless "clear" has a row of its own).
  kClear,      // "clear": "Clear loose", while there are loose tabs.
  kSpacer,     // "spacer": pushes what follows down; repeatable.
  kSpaces,     // "spaces": one button per space, and "+" for a new one.
};

namespace argon {

// Layout and behaviour, global (Local State): the handoff's Customize state,
// { "zones": { "side": [...], "top": [...] }, "cfg": { ... } }, spelled as in
// `Argon Customize.dc.html`. Empty by default; every key has its default here,
// and keys this build doesn't use are kept as stored.
inline constexpr char kCustomizePref[] = "argon.customize";
// Colors, per profile: "paper", "cool" or "tinted". Dark and light come from
// Chromium's own per-profile mode (prefs::kBrowserColorScheme), so the default
// is Paper in light mode and Dark in dark mode.
inline constexpr char kTonePref[] = "argon.tone";

// A space's color is its tab group's color (so it follows the space through
// restarts and profile moves), drawn as the handoff's accent
// oklch(0.56 0.13 H), oklch(0.68 0.13 H) in dark mode, and Tinted's frame
// oklch(0.93 0.035 H). In TabGroupColorId order; grey, yellow and pink aren't
// offered, but older and imported spaces may have them.
struct SpaceHue {
  tab_groups::TabGroupColorId id;
  int hue;  // The handoff's H; 0 for grey.
  SkColor accent;
  SkColor accent_dark;
  SkColor frame;
};
inline constexpr auto kSpaceHues = std::to_array<SpaceHue>({
    {tab_groups::TabGroupColorId::kGrey, 0, SkColorSetRGB(0x74, 0x74, 0x74),
     SkColorSetRGB(0x98, 0x98, 0x98), SkColorSetRGB(0xf3, 0xf1, 0xed)},
    {tab_groups::TabGroupColorId::kBlue, 250, SkColorSetRGB(0x2d, 0x78, 0xbd),
     SkColorSetRGB(0x54, 0x9d, 0xe5), SkColorSetRGB(0xd7, 0xea, 0xff)},
    {tab_groups::TabGroupColorId::kRed, 30, SkColorSetRGB(0xb4, 0x52, 0x44),
     SkColorSetRGB(0xdd, 0x77, 0x67), SkColorSetRGB(0xff, 0xe0, 0xda)},
    {tab_groups::TabGroupColorId::kYellow, 100, SkColorSetRGB(0x87, 0x75, 0x00),
     SkColorSetRGB(0xab, 0x99, 0x25), SkColorSetRGB(0xed, 0xe9, 0xcf)},
    {tab_groups::TabGroupColorId::kGreen, 155, SkColorSetRGB(0x1a, 0x8a, 0x51),
     SkColorSetRGB(0x4a, 0xb0, 0x74), SkColorSetRGB(0xd6, 0xef, 0xde)},
    {tab_groups::TabGroupColorId::kPink, 350, SkColorSetRGB(0xab, 0x51, 0x7f),
     SkColorSetRGB(0xd3, 0x75, 0xa4), SkColorSetRGB(0xfb, 0xdf, 0xeb)},
    {tab_groups::TabGroupColorId::kPurple, 300, SkColorSetRGB(0x81, 0x60, 0xb5),
     SkColorSetRGB(0xa5, 0x84, 0xdc), SkColorSetRGB(0xeb, 0xe3, 0xfc)},
    {tab_groups::TabGroupColorId::kCyan, 200, SkColorSetRGB(0x00, 0x8a, 0x92),
     SkColorSetRGB(0x00, 0xaf, 0xb8), SkColorSetRGB(0xce, 0xef, 0xf1)},
    {tab_groups::TabGroupColorId::kOrange, 75, SkColorSetRGB(0xa0, 0x67, 0x00),
     SkColorSetRGB(0xc7, 0x8b, 0x28), SkColorSetRGB(0xf6, 0xe5, 0xcf)},
});
static_assert(std::size(kSpaceHues) ==
              static_cast<size_t>(tab_groups::TabGroupColorId::kNumEntries));
// `id`'s entry; grey for a value from a newer or damaged session.
inline const SpaceHue& HueOf(tab_groups::TabGroupColorId id) {
  const size_t i = static_cast<size_t>(id);
  return kSpaceHues[i < std::size(kSpaceHues) ? i : 0];
}
// The six Customize and the space menu offer, in the handoff's order.
inline constexpr auto kOfferedColors = std::to_array<tab_groups::TabGroupColorId>({
    tab_groups::TabGroupColorId::kBlue,  tab_groups::TabGroupColorId::kPurple,
    tab_groups::TabGroupColorId::kGreen, tab_groups::TabGroupColorId::kRed,
    tab_groups::TabGroupColorId::kOrange, tab_groups::TabGroupColorId::kCyan,
});

void RegisterLocalStatePrefs(PrefRegistrySimple* registry);
void RegisterProfilePrefs(PrefRegistrySimple* registry);

enum class Density { kCompact, kRegular, kRoomy };
// Where the sidebar is when not in use (Customize's Behavior). Auto-hide rests
// as a thin strip of ticks and floats out over the page on hover.
// shortcut: "Off" reads as Pinned until it lands (the edge pill as the only
// switcher), in the build after Auto-hide.
enum class Behavior { kPinned, kAutoHide };

// How the space switcher draws each space.
enum class Switcher { kIcons, kDots, kNames };

enum class TabIcon { kTile, kDot, kNone };

struct Settings {
  Settings();
  Settings(const Settings&);
  Settings& operator=(const Settings&);
  ~Settings();

  // From Local State (defaults if there is none, as in tests).
  static Settings Load();

  std::vector<ArgonModule> side;
  // The sidebar on the window's right edge (Customize's Side: Right), the
  // edge pill on its outer edge.
  bool right = false;
  Behavior behavior = Behavior::kPinned;
  Density density = Density::kRegular;
  TabIcon icon = TabIcon::kTile;
  // false: loose tabs never show ×.
  bool close_on_hover = true;
  // nullopt: never archive.
  std::optional<base::TimeDelta> archive_after = base::Hours(12);
  bool edge_pill = true;
  Switcher switcher = Switcher::kIcons;
  // Allo's ROND axis, 0-100 (the font's own default is 50).
  int rond = 50;
  // The sidebar's width, set on every window when it changes. nullopt: never
  // set here, so windows keep their own (upstream's, saved per window and
  // per profile, and changed by dragging the edge).
  std::optional<int> width;
  // The page card's inset from the frame and its corner radius.
  int gap = 8;
  int radius = 10;
};

// Settings::Load().gap / .radius, for the frame's layout.
int PageGap();
int PageRadius();
// Settings::Load().right, for the frame's layout and the sidebar's resize edge.
bool SidebarOnRight();
// Settings::Load().behavior, for the vertical tab strip.
Behavior SidebarBehavior();
// The vertical tab strip's width while collapsed: upstream's icon strip
// (tabs::kVerticalTabStripCollapsedWidth) when pinned, the ticks' gutter in
// Auto-hide.
int CollapsedWidth();
// The sidebar's collapse toggle (button, ⇧⌘L, View menu): switches Behavior
// for every window, Pinned ↔ Auto-hide, as Arc's ⌘S. Returns whether the
// sidebar now hides.
bool ToggleSidebarBehavior();

// Puts the profile's tone into a window's color key
// (ThemeService::GetColorProviderKey, argon/ui/colors.patch).
void ApplyTone(const PrefService& profile_prefs, ui::ColorProviderKey& key);

}  // namespace argon

#endif  // CHROME_BROWSER_UI_VIEWS_ARGON_ARGON_PREFS_H_
