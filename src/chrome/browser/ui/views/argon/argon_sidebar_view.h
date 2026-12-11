// Copyright 2026 The Argon Authors
// Licensed under the GNU General Public License v3.0; see Argon's LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_ARGON_ARGON_SIDEBAR_VIEW_H_
#define CHROME_BROWSER_UI_VIEWS_ARGON_ARGON_SIDEBAR_VIEW_H_

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "base/callback_list.h"
#include "base/memory/raw_ptr.h"
#include "base/memory/weak_ptr.h"
#include "base/scoped_observation.h"
#include "base/timer/timer.h"
#include "chrome/browser/ui/tabs/tab_strip_model_observer.h"
#include "chrome/browser/ui/views/argon/argon_palette.h"
#include "chrome/browser/ui/views/argon/argon_prefs.h"
#include "chrome/browser/ui/views/argon/argon_spaces.h"
#include "chrome/browser/ui/views/argon/argon_window_set.h"
#include "components/prefs/pref_change_registrar.h"
#include "components/sessions/core/session_id.h"
#include "ui/base/metadata/metadata_header_macros.h"
#include "ui/views/context_menu_controller.h"
#include "ui/views/view.h"
#include "ui/views/widget/widget.h"
#include "ui/views/widget/widget_observer.h"

class ArgonEdgePill;
class BrowserWindowInterface;
class TabStripModel;

namespace views {
class BoxLayoutView;
class ImageButton;
class LabelButton;
}  // namespace views

// Argon's sidebar zone: draws the side zone of the layout (argon_prefs.h), top
// to bottom. It takes the place of the vertical tab strip's tab list inside
// VerticalTabStripRegionView, which still owns the width, collapse, resize and
// the window controls above it. Collapsed, it shows favicons only.
//
// The space is the focused tab group (argon_spaces.h). Until pins (Spaces
// stage 2) land, kept tabs are Chromium-pinned tabs, and loose tabs are the
// space's other tabs.
class ArgonSidebarView : public views::View,
                         public views::ContextMenuController,
                         public views::WidgetObserver,
                         public TabStripModelObserver {
  METADATA_HEADER(ArgonSidebarView, views::View)

 public:
  explicit ArgonSidebarView(BrowserWindowInterface* browser);
  ArgonSidebarView(const ArgonSidebarView&) = delete;
  ArgonSidebarView& operator=(const ArgonSidebarView&) = delete;
  ~ArgonSidebarView() override;

  // The active tab's row, where keyboard focus starts (F6); null if none.
  views::View* GetActiveTabRow();

  // views::View:
  void Layout(PassKey) override;
  gfx::Size CalculatePreferredSize(
      const views::SizeBounds& available_size) const override;
  bool AcceleratorPressed(const ui::Accelerator& accelerator) override;
  void OnThemeChanged() override;
  void OnBoundsChanged(const gfx::Rect& previous_bounds) override;
  void OnPaint(gfx::Canvas* canvas) override;
  void AddedToWidget() override;
  void RemovedFromWidget() override;

  // views::WidgetObserver (the browser window, for the floating pill):
  void OnWidgetBoundsChanged(views::Widget* widget,
                             const gfx::Rect& new_bounds) override;
  void OnWidgetVisibilityChanged(views::Widget* widget, bool visible) override;
  void OnWidgetDestroying(views::Widget* widget) override;

  // views::ContextMenuController (space buttons):
  void ShowContextMenuForViewImpl(
      views::View* source,
      const gfx::Point& point,
      ui::mojom::MenuSourceType source_type) override;

  // TabStripModelObserver:
  void OnTabStripModelChanged(TabStripModel* tab_strip_model,
                              const TabStripModelChange& change,
                              const TabStripSelectionChange& selection) override;
  void OnTabChangedAt(tabs::TabInterface* tab,
                      TabChangeType change_type) override;
  void OnTabPinnedStateChanged(tabs::TabInterface* tab, int index) override;
  void TabGroupedStateChanged(TabStripModel* tab_strip_model,
                              std::optional<tab_groups::TabGroupId> old_group,
                              std::optional<tab_groups::TabGroupId> new_group,
                              tabs::TabInterface* tab,
                              int index) override;
  void OnTabGroupChanged(const TabGroupChange& change) override;
  void OnTabGroupFocusChanged(
      std::optional<tab_groups::TabGroupId> new_focused_group_id,
      std::optional<tab_groups::TabGroupId> old_focused_group_id) override;

 private:
  // Modules are rebuilt from the model after the current task, so a row is
  // never destroyed while its own click handler runs (closing a tab notifies
  // synchronously), and bursts of changes during page loads coalesce.
  void ScheduleRebuild();
  void Rebuild();
  // The Customize settings changed (Local State).
  void OnSettingsChanged();
  // Auto-hide at rest: the strip shows ticks, one per tab, and nothing else.
  bool ShowsTicks() const;
  // Auto-hide while floated out: the sidebar is the handoff's card.
  bool IsCard() const;
  // Collapses or expands the window's strip to match Behavior.
  void ApplyBehavior();
  // In Auto-hide at rest the edge pill sits 24px in from the window's edge,
  // over the page, in a widget of its own (the strip is too narrow for it).
  void UpdateFloatingPill();
  // Updates every tab row in place (titles, favicons, archive timers).
  void RefreshRows();

  // Whether the tab at `index` is shown in the current space.
  bool InSpace(int index) const;
  // Adds one row per tab in the space that is (or isn't) kept. Returns whether
  // it added any.
  enum class RowKind { kGlobalPins, kSpacePins, kLoose };
  RowKind KindOf(int index) const;
  bool AddTabRows(views::View* parent, RowKind kind);
  void AddNewTabRow(views::BoxLayoutView* row, bool any_loose);
  void AddSpaceButtons(views::BoxLayoutView* row);
  void SwitchSpace(const ArgonWindowSet::Space& space);
  void SwitchToSpaceAt(size_t index);
  // A space's name ("Home" when untitled) and accent (its group's color).
  std::pair<std::u16string, SkColor> NameAndAccent(
      const ArgonWindowSet::Space& space) const;
  void OnWindowSetChanged(BrowserWindowInterface* browser);
  void AddNavigationRow(views::BoxLayoutView* row, bool with_address);
  void AddAddressButton(views::BoxLayoutView* row);
  // Back/forward state and the address, from the active tab.
  void UpdateNavigation();
  void EditAddress();
  void RunCommand(int command);

  void Activate(base::WeakPtr<tabs::TabInterface> tab);
  void Close(base::WeakPtr<tabs::TabInterface> tab);
  // Closes `tab` without a toast; returns whether it closed it.
  bool CloseTab(base::WeakPtr<tabs::TabInterface> tab);
  // Reopens the `count` most recently closed entries (the toast's Undo).
  void Reopen(int count);
  // The newest entry in the recently closed list, and how many entries were
  // added in front of it since.
  std::optional<SessionID> NewestClosedEntry();
  int ClosedEntriesSince(std::optional<SessionID> newest);
  void CloseLooseTabs();
  void NewTab();

  const raw_ptr<BrowserWindowInterface> browser_;
  const raw_ptr<TabStripModel> model_;
  const std::unique_ptr<ArgonSpaces> spaces_;

  raw_ptr<views::View> scroll_ = nullptr;
  raw_ptr<views::View> contents_ = nullptr;
  raw_ptr<ArgonEdgePill> pill_ = nullptr;
  std::unique_ptr<views::Widget> pill_widget_;
  raw_ptr<ArgonEdgePill> floating_pill_ = nullptr;
  base::ScopedObservation<views::Widget, views::WidgetObserver>
      widget_observation_{this};
  bool behavior_applied_ = false;
  // Auto-hide's ticks: the space's kept tabs, then its loose ones.
  struct Tick {
    bool active = false;
    bool first_loose = false;  // An extra gap before it.
  };
  std::vector<Tick> ticks_;
  SkColor ticks_accent_ = SK_ColorBLACK;
  // The navigation row's controls; null when it isn't drawn.
  raw_ptr<views::ImageButton> back_ = nullptr;
  raw_ptr<views::ImageButton> forward_ = nullptr;
  raw_ptr<views::LabelButton> address_ = nullptr;
  ArgonPalette palette_;
  argon::Settings settings_;
  bool compact_ = false;
  PrefChangeRegistrar local_state_registrar_;

  base::RepeatingTimer refresh_timer_;
  base::CallbackListSubscription window_set_subscription_;
  // The space each space button stands for, for its menu.
  std::map<views::View*, ArgonWindowSet::Space> space_buttons_;
  // The tab each tab row stands for, for its menu.
  std::map<views::View*, base::WeakPtr<tabs::TabInterface>> tab_rows_;
  bool rebuild_pending_ = false;
  base::WeakPtrFactory<ArgonSidebarView> weak_factory_{this};
};

#endif  // CHROME_BROWSER_UI_VIEWS_ARGON_ARGON_SIDEBAR_VIEW_H_
