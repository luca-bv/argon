// Copyright 2026 The Argon Authors
// Licensed under the GNU General Public License v3.0; see Argon's LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_ARGON_ARGON_CUSTOMIZE_UI_H_
#define CHROME_BROWSER_UI_VIEWS_ARGON_ARGON_CUSTOMIZE_UI_H_

#include <string>

#include "base/callback_list.h"
#include "base/functional/callback_forward.h"
#include "base/values.h"
#include "content/public/browser/web_ui_controller.h"
#include "content/public/browser/webui_config.h"
#include "content/public/common/url_constants.h"

namespace content {
class WebContents;
}  // namespace content

namespace argon {

// chrome://customize (helium://customize is rewritten to it), the Customize
// page (design_handoff_argon_browser/README.md §6). Kept out of
// chrome/common/webui_url_constants.h, which half the tree includes.
inline constexpr char kCustomizeHost[] = "customize";
inline constexpr char kCustomizeURL[] = "chrome://customize/";

class CustomizeUI;

// The spaces the page's window lists (argon_window_set.h), as
// [{id, name, hue, current}], hue being the handoff's H. Defined in
// argon_customize_spaces.cc (:impl), which the browser links: this target is a
// leaf and can't depend on the tab strip.
base::ListValue CustomizeSpaces(content::WebContents* page);
// Recolors the space `id` (TabGroupId::ToString()) to the offered color of
// `hue`; anything else is ignored.
void SetCustomizeSpaceColor(content::WebContents* page,
                            const std::string& id,
                            int hue);
// Runs `changed` when any window's spaces change.
base::CallbackListSubscription ObserveCustomizeSpaces(
    base::RepeatingClosure changed);

class CustomizeUIConfig : public content::DefaultWebUIConfig<CustomizeUI> {
 public:
  CustomizeUIConfig()
      : DefaultWebUIConfig(content::kChromeUIScheme, kCustomizeHost) {}
};

// Serves customize/ (compiled in, argon_customize_resources.h) and edits the
// prefs in argon_prefs.h, which the sidebar and frame redraw from.
class CustomizeUI : public content::WebUIController {
 public:
  explicit CustomizeUI(content::WebUI* web_ui);
  CustomizeUI(const CustomizeUI&) = delete;
  CustomizeUI& operator=(const CustomizeUI&) = delete;
  ~CustomizeUI() override;
};

}  // namespace argon

#endif  // CHROME_BROWSER_UI_VIEWS_ARGON_ARGON_CUSTOMIZE_UI_H_
