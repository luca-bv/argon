// Copyright 2026 The Argon Authors
// Licensed under the GNU General Public License v3.0; see Argon's LICENSE file.

// The Customize page's spaces, declared in argon_customize_ui.h: the page's
// target is a leaf and can't reach the tab strip, so they live here, in :impl.

#include <algorithm>
#include <iterator>
#include <optional>
#include <string>

#include "base/callback_list.h"
#include "base/functional/bind.h"
#include "base/functional/callback_helpers.h"
#include "base/values.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/tabs/tab_group_model.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "chrome/browser/ui/views/argon/argon_customize_ui.h"
#include "chrome/browser/ui/views/argon/argon_prefs.h"
#include "chrome/browser/ui/views/argon/argon_window_set.h"
#include "components/tab_groups/tab_group_color.h"
#include "components/tab_groups/tab_group_visual_data.h"
#include "components/tabs/public/tab_group.h"
#include "components/tabs/public/tab_interface.h"
#include "content/public/browser/web_contents.h"

namespace argon {

namespace {

BrowserWindowInterface* WindowOf(content::WebContents* page) {
  tabs::TabInterface* tab = tabs::TabInterface::MaybeGetFromContents(page);
  return tab ? tab->GetBrowserWindowInterface() : nullptr;
}

const TabGroup* GroupOf(const ArgonWindowSet::Space& space) {
  const TabGroupModel* groups = space.browser->GetTabStripModel()->group_model();
  return groups && groups->ContainsTabGroup(space.id)
             ? groups->GetTabGroup(space.id)
             : nullptr;
}

}  // namespace

base::ListValue CustomizeSpaces(content::WebContents* page) {
  base::ListValue spaces;
  BrowserWindowInterface* browser = WindowOf(page);
  if (!browser) {
    return spaces;
  }
  const std::optional<tab_groups::TabGroupId> current =
      browser->GetTabStripModel()->GetFocusedGroup();
  for (const ArgonWindowSet::Space& space :
       ArgonWindowSet::Get()->List(browser)) {
    const TabGroup* group = GroupOf(space);
    if (!group) {
      continue;
    }
    const std::u16string& title = group->visual_data()->title();
    spaces.Append(
        base::DictValue()
            .Set("id", space.id.ToString())
            // The sidebar's name for an untitled space.
            .Set("name", title.empty() ? std::u16string(u"Home") : title)
            .Set("hue", HueOf(group->visual_data()->color()).hue)
            .Set("current", space.browser == browser && space.id == current));
  }
  return spaces;
}

void SetCustomizeSpaceColor(content::WebContents* page,
                            const std::string& id,
                            int hue) {
  BrowserWindowInterface* browser = WindowOf(page);
  const auto color =
      std::ranges::find_if(kOfferedColors, [hue](tab_groups::TabGroupColorId c) {
        return HueOf(c).hue == hue;
      });
  if (!browser || color == std::end(kOfferedColors)) {
    return;
  }
  for (const ArgonWindowSet::Space& space :
       ArgonWindowSet::Get()->List(browser)) {
    const TabGroup* group = GroupOf(space);
    if (group && space.id.ToString() == id) {
      space.browser->GetTabStripModel()->ChangeTabGroupVisuals(
          space.id, tab_groups::TabGroupVisualData(
                        group->visual_data()->title(), *color));
      return;
    }
  }
}

base::CallbackListSubscription ObserveCustomizeSpaces(
    base::RepeatingClosure changed) {
  return ArgonWindowSet::Get()->Subscribe(
      base::IgnoreArgs<BrowserWindowInterface*>(std::move(changed)));
}

}  // namespace argon
