// Copyright 2026 The Argon Authors
// Licensed under the GNU General Public License v3.0; see Argon's LICENSE file.

#include "chrome/browser/ui/views/argon/argon_sidebar_view.h"

#include <algorithm>
#include <limits>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "base/functional/bind.h"
#include "base/location.h"
#include "base/strings/string_number_conversions.h"
#include "base/strings/string_util.h"
#include "base/strings/utf_string_conversions.h"
#include "base/time/time.h"
#include "base/task/sequenced_task_runner.h"
#include "cc/paint/paint_flags.h"
#include "chrome/app/chrome_command_ids.h"
#include "chrome/browser/browser_process.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/profiles/profile_attributes_entry.h"
#include "chrome/browser/profiles/profile_attributes_storage.h"
#include "chrome/browser/profiles/profile_manager.h"
#include "chrome/browser/sessions/tab_restore_service_factory.h"
#include "chrome/browser/ui/browser_commands.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/tab_ui_helper.h"
#include "chrome/browser/ui/tabs/tab_enums.h"
#include "chrome/browser/ui/tabs/tab_group_theme.h"
#include "chrome/browser/ui/tabs/tab_group_model.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "chrome/browser/ui/tabs/tab_strip_user_gesture_details.h"
#include "chrome/browser/ui/tabs/vertical_tab_strip_state_controller.h"
#include "chrome/browser/ui/views/argon/argon_command_bar.h"
#include "chrome/browser/ui/views/argon/argon_edge_pill.h"
#include "chrome/browser/ui/views/argon/argon_font.h"
#include "chrome/browser/ui/views/argon/argon_pins.h"
#include "chrome/browser/ui/views/argon/argon_prefs.h"
#include "chrome/browser/ui/views/argon/argon_space_menu.h"
#include "chrome/browser/ui/views/argon/argon_tab_menu.h"
#include "chrome/browser/ui/views/argon/argon_toast.h"
#include "chrome/browser/ui/views/argon/argon_window_set.h"
#include "chrome/browser/ui/views/frame/browser_view.h"
#include "components/prefs/pref_service.h"
#include "components/sessions/core/tab_restore_service.h"
#include "components/sessions/core/tab_restore_types.h"
#include "components/tab_groups/tab_group_visual_data.h"
#include "components/tabs/public/tab_group.h"
#include "components/tabs/public/tab_interface.h"
#include "components/vector_icons/vector_icons.h"
#include "content/public/browser/navigation_controller.h"
#include "content/public/browser/navigation_entry.h"
#include "content/public/browser/ssl_status.h"
#include "net/cert/cert_status_flags.h"
#include "url/url_constants.h"
#include "content/public/browser/web_contents.h"
#include "ui/base/accelerators/accelerator.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/events/event_constants.h"
#include "ui/events/keycodes/keyboard_codes.h"
#include "ui/color/color_id.h"
#include "ui/color/color_provider.h"
#include "ui/gfx/canvas.h"
#include "ui/gfx/font.h"
#include "ui/gfx/font_list.h"
#include "ui/gfx/geometry/rect_f.h"
#include "ui/gfx/text_constants.h"
#include "ui/views/accessibility/view_accessibility.h"
#include "ui/views/background.h"
#include "ui/views/border.h"
#include "ui/views/controls/button/button.h"
#include "ui/views/controls/button/button_controller.h"
#include "ui/views/controls/highlight_path_generator.h"
#include "ui/views/controls/button/image_button.h"
#include "ui/views/controls/button/image_button_factory.h"
#include "ui/views/controls/button/label_button.h"
#include "ui/views/controls/image_view.h"
#include "ui/views/controls/label.h"
#include "ui/views/controls/scroll_view.h"
#include "ui/views/layout/box_layout.h"
#include "ui/views/layout/box_layout_view.h"
#include "ui/views/layout/fill_layout.h"
#include "ui/views/painter.h"
#include "ui/views/view_utils.h"
#include "ui/views/widget/widget.h"

namespace {

// Sizes from the handoff's tokens (Regular density; RowHeight() and
// RowTextSize() follow the Density setting).
constexpr int kRowRadius = 7;
constexpr int kRowPadding = 8;
constexpr int kRowGap = 1;
constexpr int kSectionGap = 14;
constexpr int kIconTitleGap = 9;
constexpr int kFaviconSize = 16;
constexpr int kDotSize = 7;
// The switcher's Dots style: the current space's dot, and each dot's button.
constexpr int kCurrentSwitcherDot = 10;
constexpr int kSwitcherDotWidth = 18;
// The strip's own padding beside the sidebar
// (LayoutConstant::kVerticalTabStripHorizontalPadding), while pinned.
constexpr int kRegionPadding = 12;
// Auto-hide, from the handoff: the floated card's corners and padding, the
// ticks (2px lines 9px wide, 16px for the active tab, 7px apart, 8px more
// before loose tabs), and the edge pill 24px in from the window's edge.
constexpr int kCardRadius = 14;
constexpr int kCardPaddingTop = 14;
constexpr int kCardPaddingSide = 10;
constexpr int kTickHeight = 2;
constexpr int kTickWidth = 9;
constexpr int kActiveTickWidth = 16;
constexpr int kTickGap = 7;
constexpr int kLooseTickGap = 8;
constexpr int kPillNudge = 24;
constexpr int kCloseSize = 24;
constexpr int kCloseIconSize = 10;
constexpr int kTimerTextSize = 11;
constexpr int kNavIconSize = 16;
// Narrower than this (the collapsed strip, ~32px; the narrowest expanded one is
// ~100px), rows show only their favicon.
constexpr int kCompactWidth = 64;

// Shown for a space whose group has no title.
constexpr char16_t kDefaultSpaceName[] = u"Home";

// Type sizes from the handoff: 13 for rows (12.5 / 14 in Compact / Roomy, but
// ArgonFont takes whole sizes), 12 for the space name and Clear.
constexpr int kSmallTextSize = 12;

int RowHeight(argon::Density density) {
  return density == argon::Density::kCompact ? 26
         : density == argon::Density::kRoomy ? 36
                                             : 30;
}

int RowTextSize(argon::Density density) {
  return density == argon::Density::kCompact ? 12
         : density == argon::Density::kRoomy ? 14
                                             : 13;
}

// One tab: favicon (or a dot, or nothing) and title; loose tabs also get a
// close button, shown while the row is hovered or active, unless the setting
// turns it off. Compact rows show the favicon alone.
class ArgonTabRow : public views::Button {
  METADATA_HEADER(ArgonTabRow, views::Button)

 public:
  ArgonTabRow(tabs::TabInterface* tab,
              bool active,
              bool compact,
              const ArgonPalette& palette,
              const argon::Settings& settings,
              SkColor accent,
              PressedCallback open,
              PressedCallback close)
      : views::Button(std::move(open)),
        tab_(tab->GetWeakPtr()),
        active_(active),
        compact_(compact),
        palette_(palette) {
    const bool show_close = close && settings.close_on_hover;
    SetNotifyEnterExitOnChild(true);
    // Like real tabs: activate on press, so a click still lands when the row
    // is rebuilt before the mouse comes up.
    button_controller()->set_notify_action(
        views::ButtonController::NotifyAction::kOnPress);
    // Buttons show a focus ring; this gives it the row's rounded shape.
    views::InstallRoundRectHighlightPathGenerator(this, gfx::Insets(),
                                                  kRowRadius);

    // Compact rows are barely wider than the favicon, so they center it with
    // no padding.
    auto* layout = SetLayoutManager(std::make_unique<views::BoxLayout>(
        views::BoxLayout::Orientation::kHorizontal,
        compact ? gfx::Insets()
                : gfx::Insets::TLBR(0, kRowPadding, 0,
                                    show_close ? 3 : kRowPadding),
        kIconTitleGap));
    layout->set_cross_axis_alignment(
        views::BoxLayout::CrossAxisAlignment::kCenter);
    layout->set_main_axis_alignment(
        compact ? views::BoxLayout::MainAxisAlignment::kCenter
                : views::BoxLayout::MainAxisAlignment::kStart);
    layout->set_minimum_cross_axis_size(RowHeight(settings.density));

    if (compact || settings.icon == argon::TabIcon::kTile) {
      icon_ = AddChildView(std::make_unique<views::ImageView>());
      icon_->SetImageSize(gfx::Size(kFaviconSize, kFaviconSize));
    } else if (settings.icon == argon::TabIcon::kDot) {
      // The handoff's dot is a per-site color; there is none here, so it's
      // muted, and the space's accent on the active tab.
      auto* dot = AddChildView(std::make_unique<views::View>());
      dot->SetPreferredSize(gfx::Size(kDotSize, kDotSize));
      dot->SetBackground(views::CreateRoundedRectBackground(
          active ? accent : palette_.muted, kDotSize / 2.0f));
    }
    if (compact) {
      UpdateFromTab();
      UpdateLook();
      return;
    }

    title_ = AddChildView(std::make_unique<views::Label>());
    title_->SetHorizontalAlignment(gfx::ALIGN_LEFT);
    title_->SetElideBehavior(gfx::ELIDE_TAIL);
    title_->SetAutoColorReadabilityEnabled(false);
    title_->SetFontList(ArgonFont(RowTextSize(settings.density),
                                  active ? gfx::Font::Weight::SEMIBOLD
                                         : gfx::Font::Weight::NORMAL));
    layout->SetFlexForView(title_, 1);

    if (close) {
      // Loose tabs: time left before they're archived, replaced by the close
      // button on hover.
      timer_ = AddChildView(std::make_unique<views::Label>());
      timer_->SetFontList(
          ArgonFont(kTimerTextSize, gfx::Font::Weight::NORMAL));
      timer_->SetAutoColorReadabilityEnabled(false);
      if (show_close) {
        close_ = AddChildView(views::CreateVectorImageButton(std::move(close)));
        views::SetImageFromVectorIconWithColor(
            close_, vector_icons::kCloseIcon, kCloseIconSize,
            views::IconColors(palette_.muted, palette_.muted));
        close_->SetPreferredSize(gfx::Size(kCloseSize, kCloseSize));
        close_->GetViewAccessibility().SetName(u"Close tab");
      }
    }
    UpdateFromTab();
    UpdateLook();
  }
  ArgonTabRow(const ArgonTabRow&) = delete;
  ArgonTabRow& operator=(const ArgonTabRow&) = delete;
  ~ArgonTabRow() override = default;

  const tabs::TabInterface* tab() const { return tab_.get(); }
  bool active() const { return active_; }

  // Title and favicon, which change while a page loads.
  void UpdateFromTab() {
    if (!tab_) {
      return;
    }
    TabUIHelper* helper = TabUIHelper::From(tab_.get());
    const std::u16string title = helper->GetTitle();
    GetViewAccessibility().SetName(title);
    if (compact_) {
      SetTooltipText(title);
    }
    if (title_) {
      title_->SetText(title);
    }
    if (icon_) {
      icon_->SetImage(helper->GetFavicon());
    }
    if (timer_) {
      left_ = ArgonSpaces::TimeUntilArchive(tab_.get());
      if (left_) {
        const base::TimeDelta left = std::max(*left_, base::TimeDelta());
        // Nm under an hour, Nh under two days, else Nd.
        timer_->SetText(
            left < base::Hours(1)
                ? base::NumberToString16(std::max<int64_t>(left.InMinutes(), 1)) +
                      u"m"
            : left < base::Hours(48)
                ? base::NumberToString16(left.InHours()) + u"h"
                : base::NumberToString16(left.InDays()) + u"d");
        timer_->SetEnabledColor(left < base::Hours(2) ? palette_.warning
                                                      : palette_.muted);
      }
      UpdateLook();
    }
  }

 protected:
  void StateChanged(ButtonState old_state) override {
    views::Button::StateChanged(old_state);
    UpdateLook();
  }

 private:
  void UpdateLook() {
    const bool hovered = GetState() == STATE_HOVERED ||
                         GetState() == STATE_PRESSED || IsMouseHovered();
    if (active_ || hovered) {
      SetBackground(views::CreateRoundedRectBackground(
          active_ ? palette_.active : palette_.hover, kRowRadius));
    } else {
      SetBackground(nullptr);
    }
    if (title_) {
      title_->SetEnabledColor(active_ || hovered ? palette_.ink
                                                 : palette_.secondary);
    }
    if (close_) {
      close_->SetVisible(active_ || hovered);
    }
    if (timer_) {
      // Without ×, the timer stays on hover.
      timer_->SetVisible(left_.has_value() &&
                         !(close_ && (active_ || hovered)));
    }
  }

  const base::WeakPtr<tabs::TabInterface> tab_;
  const bool active_;
  const bool compact_;
  const ArgonPalette palette_;
  raw_ptr<views::ImageView> icon_ = nullptr;
  raw_ptr<views::Label> title_ = nullptr;
  raw_ptr<views::Label> timer_ = nullptr;
  raw_ptr<views::ImageButton> close_ = nullptr;
  std::optional<base::TimeDelta> left_;
};

BEGIN_METADATA(ArgonTabRow)
END_METADATA

std::unique_ptr<views::View> MakeDivider(SkColor color) {
  auto divider = std::make_unique<views::View>();
  divider->SetPreferredSize(gfx::Size(0, 1));
  divider->SetBackground(views::CreateSolidBackground(color));
  return divider;
}

std::unique_ptr<views::BoxLayoutView> MakeList() {
  auto list = std::make_unique<views::BoxLayoutView>();
  list->SetOrientation(views::BoxLayout::Orientation::kVertical);
  list->SetBetweenChildSpacing(kRowGap);
  list->SetCrossAxisAlignment(views::BoxLayout::CrossAxisAlignment::kStretch);
  return list;
}

// The floating edge pill's root view: resizes its widget as the pill grows.
class PillHost : public views::View {
 public:
  explicit PillHost(base::RepeatingClosure on_resize)
      : on_resize_(std::move(on_resize)) {
    SetUseDefaultFillLayout(true);
  }

  void ChildPreferredSizeChanged(views::View* child) override {
    on_resize_.Run();
  }

 private:
  base::RepeatingClosure on_resize_;
};

// The sidebar's list: at least as tall as the sidebar, so spacers have room
// to push what follows to the bottom.
class Contents : public views::BoxLayoutView {
 public:
  void SetMinHeight(int height) {
    if (height != min_height_) {
      min_height_ = height;
      PreferredSizeChanged();
    }
  }

  gfx::Size CalculatePreferredSize(
      const views::SizeBounds& available_size) const override {
    gfx::Size size = BoxLayoutView::CalculatePreferredSize(available_size);
    size.set_height(std::max(size.height(), min_height_));
    return size;
  }

 private:
  int min_height_ = 0;
};

// LabelButton keeps label() protected, and has no other way to set the font.
class TextButton : public views::LabelButton {
 public:
  using LabelButton::LabelButton;
  using LabelButton::label;
};

std::unique_ptr<views::LabelButton> MakeTextButton(
    views::Button::PressedCallback callback,
    std::u16string text,
    int size,
    int row_height,
    const ArgonPalette& palette) {
  auto button =
      std::make_unique<TextButton>(std::move(callback), std::move(text));
  button->SetTextColor(views::Button::STATE_NORMAL, palette.muted);
  button->SetTextColor(views::Button::STATE_HOVERED, palette.ink);
  button->SetTextColor(views::Button::STATE_PRESSED, palette.ink);
  button->label()->SetFontList(ArgonFont(size, gfx::Font::Weight::NORMAL));
  button->label()->SetAutoColorReadabilityEnabled(false);
  button->SetMinSize(gfx::Size(0, row_height));
  button->SetBorder(views::CreateEmptyBorder(gfx::Insets::VH(0, kRowPadding)));
  return button;
}

}  // namespace

ArgonSidebarView::ArgonSidebarView(BrowserWindowInterface* browser)
    : browser_(browser),
      model_(browser->GetTabStripModel()),
      spaces_(std::make_unique<ArgonSpaces>(browser)),
      settings_(argon::Settings::Load()) {
  auto* scroll = AddChildView(std::make_unique<views::ScrollView>());
  scroll_ = scroll;
  scroll->SetHorizontalScrollBarMode(views::ScrollView::ScrollBarMode::kDisabled);
  scroll->SetBackgroundColor(std::nullopt);
  scroll->SetDrawOverflowIndicator(false);
  // Bounded, so the contents get the viewport's width and their own height,
  // and scroll once the tabs outgrow the window.
  scroll->ClipHeightTo(0, std::numeric_limits<int>::max());

  auto* contents =
      scroll->SetContents(std::make_unique<Contents>());
  contents->SetOrientation(views::BoxLayout::Orientation::kVertical);
  contents->SetBetweenChildSpacing(kSectionGap);
  contents->SetInsideBorderInsets(gfx::Insets::TLBR(6, 0, 18, 0));
  contents->SetCrossAxisAlignment(
      views::BoxLayout::CrossAxisAlignment::kStretch);
  contents_ = contents;
  // After the list, so it's drawn over it when expanded.
  pill_ = AddChildView(std::make_unique<ArgonEdgePill>(base::BindRepeating(
      &ArgonSidebarView::SwitchToSpaceAt, base::Unretained(this))));

  // ⌘D pins or unpins the active tab in its space, as in Arc (Bookmark This
  // Tab loses the shortcut, argon/ui/space-pins.patch).
  AddAccelerator(ui::Accelerator(ui::VKEY_D, ui::EF_COMMAND_DOWN));
  // ⌃1–⌃9 go to the first nine spaces.
  for (int i = 0; i < 9; ++i) {
    AddAccelerator(ui::Accelerator(static_cast<ui::KeyboardCode>(ui::VKEY_1 + i),
                                   ui::EF_CONTROL_DOWN));
  }

  spaces_->SetClearCallback(base::BindRepeating(
      &ArgonSidebarView::CloseLooseTabs, weak_factory_.GetWeakPtr()));
  model_->AddObserver(this);
  // Spaces in the set's other windows show here too.
  window_set_subscription_ = ArgonWindowSet::Get()->Subscribe(
      base::BindRepeating(&ArgonSidebarView::OnWindowSetChanged,
                          weak_factory_.GetWeakPtr()));
  // The Customize settings are global, so every window redraws when they
  // change.
  if (PrefService* local_state = g_browser_process->local_state()) {
    local_state_registrar_.Init(local_state);
    local_state_registrar_.Add(
        argon::kCustomizePref,
        base::BindRepeating(&ArgonSidebarView::OnSettingsChanged,
                            base::Unretained(this)));
  }
  Rebuild();
  // Archive timers count down by the minute.
  refresh_timer_.Start(FROM_HERE, base::Minutes(1), this,
                       &ArgonSidebarView::RefreshRows);
}

ArgonSidebarView::~ArgonSidebarView() {
  model_->RemoveObserver(this);
}

bool ArgonSidebarView::AcceleratorPressed(const ui::Accelerator& accelerator) {
  if (accelerator.key_code() == ui::VKEY_D) {
    return spaces_->TogglePinOfActiveTab();
  }
  const size_t index = accelerator.key_code() - ui::VKEY_1;
  const std::vector<ArgonWindowSet::Space> spaces =
      ArgonWindowSet::Get()->List(browser_);
  if (index >= spaces.size()) {
    return false;  // No such space: the page may use the key.
  }
  ArgonWindowSet::Get()->Switch(browser_, spaces[index]);
  return true;
}

void ArgonSidebarView::OnSettingsChanged() {
  const std::optional<int> old_width = settings_.width;
  const argon::Behavior old_behavior = settings_.behavior;
  settings_ = argon::Settings::Load();
  if (settings_.behavior != old_behavior) {
    ApplyBehavior();
    OnBoundsChanged(bounds());  // Whether it's compact depends on Behavior.
  }
  // Only on a change, so a window's own width (restored, or dragged) stays
  // until Customize sets one.
  if (settings_.width && settings_.width != old_width) {
    if (auto* state =
            tabs::VerticalTabStripStateController::From(browser_.get())) {
      state->SetUncollapsedWidth(*settings_.width);
    }
  }
  ScheduleRebuild();
  InvalidateLayout();  // The pill's gutter.
  // The page card's gap and corners (argon/ui/page-card.patch).
  if (BrowserView* browser_view =
          BrowserView::GetBrowserViewForBrowser(browser_)) {
    browser_view->InvalidateLayout();
    if (views::View* overlay = browser_view->main_shadow_overlay()) {
      overlay->InvalidateLayout();
    }
  }
}

void ArgonSidebarView::OnThemeChanged() {
  views::View::OnThemeChanged();
  palette_ = ArgonPalette(GetColorProvider()->GetColor(ui::kColorFrameActive));
  ScheduleRebuild();
}

// The list, with a gutter on the window's edge for the edge pill (none while
// collapsed, where the pill sits over the rows' padding, or with the pill off),
// and the pill vertically centered on the edge.
void ArgonSidebarView::Layout(PassKey) {
  scroll_->SetVisible(!ShowsTicks());
  const bool pinned = settings_.behavior == argon::Behavior::kPinned;
  gfx::Rect area = GetContentsBounds();
  if (IsCard()) {
    area.Inset(gfx::Insets::TLBR(kCardPaddingTop, kCardPaddingSide,
                                 kCardPaddingTop, kCardPaddingSide));
  } else if (pinned) {
    area.Inset(gfx::Insets::VH(0, kRegionPadding));
  }
  const int gutter = compact_ || !settings_.edge_pill || !pinned
                         ? 0
                         : ArgonEdgePill::kRestWidth + 4;
  // The pill and its gutter are on the window's edge: the left, or the right
  // with the sidebar on the right.
  const bool right = settings_.right;
  scroll_->SetBounds(right ? area.x() : area.x() + gutter, area.y(),
                     std::max(0, area.width() - gutter), area.height());
  static_cast<Contents*>(contents_.get())->SetMinHeight(area.height());
  const gfx::Size pill = pill_->GetPreferredSize();
  const int pill_width = std::min(pill.width(), area.width());
  pill_->SetBounds(right ? area.right() - pill_width : area.x(),
                   (height() - pill.height()) / 2, pill_width, pill.height());
}

bool ArgonSidebarView::ShowsTicks() const {
  return settings_.behavior == argon::Behavior::kAutoHide && compact_;
}

bool ArgonSidebarView::IsCard() const {
  return settings_.behavior == argon::Behavior::kAutoHide && !compact_;
}

void ArgonSidebarView::ApplyBehavior() {
  auto* state = tabs::VerticalTabStripStateController::From(browser_.get());
  const bool hide = settings_.behavior == argon::Behavior::kAutoHide;
  // The collapse state, not IsCollapsed(), which flips only when the animation
  // ends: a quick double toggle would otherwise stay collapsed.
  if (state && (state->GetCollapseState() !=
                tabs::VerticalTabStripCollapseState::kExpanded) != hide) {
    state->RequestCollapse(hide);
  }
}

void ArgonSidebarView::UpdateFloatingPill() {
  views::Widget* const parent = GetWidget();
  if (!parent || !ShowsTicks() || !settings_.edge_pill ||
      !parent->IsVisible() || parent->IsMinimized() ||
      parent->IsFullscreen()) {
    if (pill_widget_) {
      pill_widget_->Hide();
    }
    return;
  }
  if (!pill_widget_) {
    views::Widget::InitParams params(
        views::Widget::InitParams::CLIENT_OWNS_WIDGET,
        views::Widget::InitParams::TYPE_POPUP);
    params.parent = parent->GetNativeView();
    params.activatable = views::Widget::InitParams::Activatable::kNo;
    params.opacity = views::Widget::InitParams::WindowOpacity::kTranslucent;
    params.shadow_type = views::Widget::InitParams::ShadowType::kNone;
    params.name = "ArgonFloatingEdgePill";
    pill_widget_ = std::make_unique<views::Widget>(std::move(params));
    auto host = std::make_unique<PillHost>(base::BindRepeating(
        &ArgonSidebarView::UpdateFloatingPill, base::Unretained(this)));
    floating_pill_ = host->AddChildView(
        std::make_unique<ArgonEdgePill>(base::BindRepeating(
            &ArgonSidebarView::SwitchToSpaceAt, base::Unretained(this))));
    floating_pill_->set_floating(true);
    pill_widget_->SetContentsView(std::move(host));
    ScheduleRebuild();  // Its spaces.
  }
  const gfx::Size size = floating_pill_->GetPreferredSize();
  parent->LayoutRootViewIfNecessary();  // A side change moves the strip.
  const gfx::Rect strip = GetBoundsInScreen();
  const int x = settings_.right ? strip.right() - kPillNudge - size.width()
                                : strip.x() + kPillNudge;
  pill_widget_->SetBounds(gfx::Rect(
      gfx::Point(x, strip.CenterPoint().y() - size.height() / 2), size));
  if (!pill_widget_->IsVisible()) {
    pill_widget_->ShowInactive();
  }
}

void ArgonSidebarView::OnPaint(gfx::Canvas* canvas) {
  views::View::OnPaint(canvas);
  if (!ShowsTicks() || ticks_.empty()) {
    return;
  }
  int total = -kTickGap;
  for (const Tick& tick : ticks_) {
    total += kTickHeight + kTickGap + (tick.first_loose ? kLooseTickGap : 0);
  }
  float y = (height() - total) / 2.0f;
  cc::PaintFlags flags;
  flags.setAntiAlias(true);
  for (const Tick& tick : ticks_) {
    if (tick.first_loose) {
      y += kLooseTickGap;
    }
    // The handoff's column: ticks flush to the window's edge side of it, in
    // its edit tone (ink at 25%).
    const int tick_width = tick.active ? kActiveTickWidth : kTickWidth;
    const float column = (width() - kActiveTickWidth) / 2.0f;
    flags.setColor(tick.active ? ticks_accent_
                               : SkColorSetA(palette_.ink, 0x40));
    canvas->DrawRoundRect(gfx::RectF(settings_.right
                                         ? column + kActiveTickWidth - tick_width
                                         : column,
                                     y, tick_width, kTickHeight),
                          kTickHeight / 2.0f, flags);
    y += kTickHeight + kTickGap;
  }
}

void ArgonSidebarView::AddedToWidget() {
  widget_observation_.Reset();
  widget_observation_.Observe(GetWidget());
  // Windows open hidden in Auto-hide. Pinned leaves a window's own collapsed
  // state (restored, or dragged to icons) alone.
  // After the window is built: the strip's animations aren't set up yet.
  if (!behavior_applied_) {
    behavior_applied_ = true;
    if (settings_.behavior == argon::Behavior::kAutoHide) {
      base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
          FROM_HERE, base::BindOnce(&ArgonSidebarView::ApplyBehavior,
                                    weak_factory_.GetWeakPtr()));
    }
  }
}

void ArgonSidebarView::RemovedFromWidget() {
  widget_observation_.Reset();
  floating_pill_ = nullptr;
  pill_widget_.reset();
}

void ArgonSidebarView::OnWidgetBoundsChanged(views::Widget* widget,
                                             const gfx::Rect& new_bounds) {
  UpdateFloatingPill();
}

void ArgonSidebarView::OnWidgetVisibilityChanged(views::Widget* widget,
                                                 bool visible) {
  UpdateFloatingPill();
}

void ArgonSidebarView::OnWidgetDestroying(views::Widget* widget) {
  RemovedFromWidget();
}

gfx::Size ArgonSidebarView::CalculatePreferredSize(
    const views::SizeBounds& available_size) const {
  return scroll_->GetPreferredSize(available_size);
}

void ArgonSidebarView::SwitchToSpaceAt(size_t index) {
  const std::vector<ArgonWindowSet::Space> spaces =
      ArgonWindowSet::Get()->List(browser_);
  if (index < spaces.size()) {
    ArgonWindowSet::Get()->Switch(browser_, spaces[index]);
  }
}

std::pair<std::u16string, SkColor> ArgonSidebarView::NameAndAccent(
    const ArgonWindowSet::Space& space) const {
  std::u16string name = kDefaultSpaceName;
  // The space's accent is its tab group's color (the color picked in the
  // group editor or the space menu); before the view has a theme, plain ink.
  SkColor accent = palette_.ink;
  const TabGroupModel* groups = space.browser->GetTabStripModel()->group_model();
  if (groups && groups->ContainsTabGroup(space.id)) {
    const TabGroup* group = groups->GetTabGroup(space.id);
    if (!group->visual_data()->title().empty()) {
      name = group->visual_data()->title();
    }
    if (const ui::ColorProvider* colors = GetColorProvider()) {
      accent = colors->GetColor(GetTabGroupTabStripColorId(
          group->visual_data()->color(), /*active_frame=*/true));
    }
  }
  return {name, accent};
}

void ArgonSidebarView::OnBoundsChanged(const gfx::Rect& previous_bounds) {
  // Pinned, the strip's padding is inside this view (see Layout).
  const bool compact =
      width() - (settings_.behavior == argon::Behavior::kPinned
                     ? 2 * kRegionPadding
                     : 0) <
      kCompactWidth;
  if (compact != compact_) {
    compact_ = compact;
    ScheduleRebuild();
  }
}

void ArgonSidebarView::OnTabStripModelChanged(
    TabStripModel* tab_strip_model,
    const TabStripModelChange& change,
    const TabStripSelectionChange& selection) {
  ScheduleRebuild();
}

// Fires over and over while pages load: update that tab's row in place, so
// rows under the pointer aren't torn down mid-click.
void ArgonSidebarView::OnTabChangedAt(tabs::TabInterface* tab,
                                      TabChangeType change_type) {
  if (tab == model_->GetActiveTab()) {
    UpdateNavigation();
  }
  for (views::View* list : contents_->children()) {
    for (views::View* child : list->children()) {
      if (auto* row = views::AsViewClass<ArgonTabRow>(child);
          row && row->tab() == tab) {
        row->UpdateFromTab();
        return;
      }
    }
  }
}

views::View* ArgonSidebarView::GetActiveTabRow() {
  for (views::View* list : contents_->children()) {
    for (views::View* child : list->children()) {
      if (auto* row = views::AsViewClass<ArgonTabRow>(child);
          row && row->active()) {
        return row;
      }
    }
  }
  return nullptr;
}

void ArgonSidebarView::RefreshRows() {
  for (views::View* list : contents_->children()) {
    for (views::View* child : list->children()) {
      if (auto* row = views::AsViewClass<ArgonTabRow>(child)) {
        row->UpdateFromTab();
      }
    }
  }
}

void ArgonSidebarView::OnTabPinnedStateChanged(tabs::TabInterface* tab,
                                               int index) {
  ScheduleRebuild();
}

void ArgonSidebarView::TabGroupedStateChanged(
    TabStripModel* tab_strip_model,
    std::optional<tab_groups::TabGroupId> old_group,
    std::optional<tab_groups::TabGroupId> new_group,
    tabs::TabInterface* tab,
    int index) {
  ScheduleRebuild();
}

void ArgonSidebarView::OnTabGroupChanged(const TabGroupChange& change) {
  ScheduleRebuild();
  // Other windows' switchers and the Customize page show its name and color.
  if (change.type == TabGroupChange::kVisualsChanged) {
    ArgonWindowSet::Get()->NotifyChanged(browser_);
  }
}

void ArgonSidebarView::OnTabGroupFocusChanged(
    std::optional<tab_groups::TabGroupId> new_focused_group_id,
    std::optional<tab_groups::TabGroupId> old_focused_group_id) {
  ScheduleRebuild();
}

void ArgonSidebarView::OnWindowSetChanged(BrowserWindowInterface* browser) {
  // This window's own changes already reach it as a TabStripModelObserver,
  // except pin changes, which notify with null.
  if (!browser || browser != browser_) {
    ScheduleRebuild();
  }
}

void ArgonSidebarView::ScheduleRebuild() {
  if (rebuild_pending_) {
    return;
  }
  rebuild_pending_ = true;
  base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
      FROM_HERE, base::BindOnce(&ArgonSidebarView::Rebuild,
                                weak_factory_.GetWeakPtr()));
}

// ponytail: rebuilds every module on structural changes (tabs added, closed,
// moved, pinned, grouped, activated); diff rows if long tab lists make this
// show up in profiles.
void ArgonSidebarView::Rebuild() {
  rebuild_pending_ = false;
  // The window takes the current space's color (the Tinted tone and Chromium's
  // own tint key on it). Upstream sets it when focus changes, not when the
  // focused group is recolored. Equal colors are a no-op, so the theme change
  // this causes rebuilds once more and stops.
  if (const std::optional<tab_groups::TabGroupId> focused =
          model_->GetFocusedGroup();
      focused && GetWidget() && GetColorProvider() &&
      model_->group_model()->ContainsTabGroup(*focused) &&
      !model_->IsEphemeralTabGroup(*focused)) {
    const tab_groups::TabGroupColorId color =
        model_->group_model()->GetTabGroup(*focused)->visual_data()->color();
    GetWidget()->SetUserColorOverride(
        GetColorProvider()->GetColor(GetTabGroupDialogColorId(color)));
  }
  back_ = nullptr;
  forward_ = nullptr;
  address_ = nullptr;
  space_buttons_.clear();
  tab_rows_.clear();
  contents_->RemoveAllChildViews();

  bool any_loose = false;
  for (int i = 0; i < model_->count(); ++i) {
    any_loose |= KindOf(i) == RowKind::kLoose && InSpace(i);
  }

  // A divider is drawn only once something follows the previous one, so an
  // empty module never leaves two dividers (or a leading one) behind.
  bool divider_pending = false;
  bool drew_since_divider = false;
  auto add = [&](std::unique_ptr<views::View> view) {
    if (divider_pending) {
      contents_->AddChildView(MakeDivider(palette_.line));
      divider_pending = false;
    }
    contents_->AddChildView(std::move(view));
    drew_since_divider = true;
  };

  // Auto-hide at rest draws ticks (OnPaint), no modules.
  const bool ticks = ShowsTicks();
  ticks_.clear();
  if (ticks) {
    std::vector<Tick> loose;
    for (int i = 0; i < model_->count(); ++i) {
      const RowKind kind = KindOf(i);
      if (kind == RowKind::kGlobalPins || !InSpace(i)) {
        continue;
      }
      (kind == RowKind::kLoose ? loose : ticks_)
          .push_back({.active = i == model_->active_index()});
    }
    if (!ticks_.empty() && !loose.empty()) {
      loose.front().first_loose = true;
    }
    ticks_.insert(ticks_.end(), loose.begin(), loose.end());
  }
  const std::vector<ArgonModule> no_modules;
  for (const ArgonModule module : ticks ? no_modules : settings_.side) {
    switch (module) {
      case ArgonModule::kNavigation: {
        // ponytail: hidden while collapsed; the collapsed strip has no room.
        if (compact_) {
          break;
        }
        auto row = std::make_unique<views::BoxLayoutView>();
        AddNavigationRow(row.get(), !std::ranges::contains(
                                        settings_.side, ArgonModule::kAddress));
        add(std::move(row));
        break;
      }
      case ArgonModule::kAddress: {
        if (compact_) {
          break;
        }
        auto row = std::make_unique<views::BoxLayoutView>();
        AddAddressButton(row.get());
        add(std::move(row));
        break;
      }
      case ArgonModule::kClear: {
        if (compact_ || !any_loose) {
          break;
        }
        auto row = std::make_unique<views::BoxLayoutView>();
        auto* clear = row->AddChildView(MakeTextButton(
            base::BindRepeating(&ArgonSidebarView::CloseLooseTabs,
                                base::Unretained(this)),
            u"Clear loose", RowTextSize(settings_.density),
            RowHeight(settings_.density), palette_));
        clear->SetTooltipText(u"Close every loose tab in this space");
        add(std::move(row));
        break;
      }
      case ArgonModule::kSpacer: {
        // Not drawn, so a divider before it still waits for content.
        auto* spacer = contents_->AddChildView(std::make_unique<views::View>());
        static_cast<views::BoxLayoutView*>(contents_.get())
            ->SetFlexForView(spacer, 1);
        break;
      }
      case ArgonModule::kSpaceName: {
        if (compact_) {
          break;
        }
        std::u16string name = kDefaultSpaceName;
        if (const std::optional<tab_groups::TabGroupId> focused =
                model_->GetFocusedGroup()) {
          const TabGroup* group = model_->group_model()->GetTabGroup(*focused);
          if (group && !group->visual_data()->title().empty()) {
            name = group->visual_data()->title();
          }
        }
        // With spaces in other profiles' windows too, say which profile this
        // one uses: "Work · School".
        if (std::ranges::any_of(ArgonWindowSet::Get()->List(browser_),
                                [&](const ArgonWindowSet::Space& space) {
                                  return space.browser != browser_;
                                })) {
          if (ProfileAttributesEntry* entry =
                  g_browser_process->profile_manager()
                      ->GetProfileAttributesStorage()
                      .GetProfileAttributesWithPath(
                          browser_->GetProfile()->GetPath())) {
            name += u" \u00b7 " + entry->GetLocalProfileName();
          }
        }
        auto label = std::make_unique<views::Label>(name);
        label->SetHorizontalAlignment(gfx::ALIGN_LEFT);
        label->SetFontList(ArgonFont(kSmallTextSize, gfx::Font::Weight::SEMIBOLD));
        label->SetAutoColorReadabilityEnabled(false);
        label->SetEnabledColor(palette_.muted);
        label->SetBorder(
            views::CreateEmptyBorder(gfx::Insets::VH(0, kRowPadding)));
        add(std::move(label));
        break;
      }
      case ArgonModule::kDivider:
        divider_pending = drew_since_divider;
        drew_since_divider = false;
        break;
      case ArgonModule::kPinned:
      case ArgonModule::kSpacePins:
      case ArgonModule::kLoose: {
        auto list = MakeList();
        const RowKind kind = module == ArgonModule::kPinned
                                 ? RowKind::kGlobalPins
                             : module == ArgonModule::kSpacePins
                                 ? RowKind::kSpacePins
                                 : RowKind::kLoose;
        if (AddTabRows(list.get(), kind)) {
          add(std::move(list));
        }
        break;
      }
      case ArgonModule::kNewTab: {
        auto row = std::make_unique<views::BoxLayoutView>();
        AddNewTabRow(row.get(),
                     any_loose && !std::ranges::contains(settings_.side,
                                                         ArgonModule::kClear));
        add(std::move(row));
        break;
      }
      case ArgonModule::kSpaces: {
        // ponytail: no switcher while collapsed until the edge pill exists.
        if (compact_) {
          break;
        }
        auto row = std::make_unique<views::BoxLayoutView>();
        AddSpaceButtons(row.get());
        add(std::move(row));
        break;
      }
    }
  }
  UpdateNavigation();

  // The edge pill: every space in the set, the current one marked.
  std::vector<ArgonEdgePill::Space> pill_spaces;
  const std::optional<tab_groups::TabGroupId> current =
      model_->GetFocusedGroup();
  for (const ArgonWindowSet::Space& space :
       ArgonWindowSet::Get()->List(browser_)) {
    const auto [name, accent] = NameAndAccent(space);
    const bool is_current = space.browser == browser_ && space.id == current;
    pill_spaces.push_back({name, accent, is_current});
    if (is_current) {
      ticks_accent_ = accent;
    }
  }
  // Floated out, the sidebar is the handoff's card on the frame's color.
  if (IsCard()) {
    SetBackground(
        views::CreateRoundedRectBackground(palette_.card, kCardRadius));
    SetBorder(views::CreateRoundedRectBorder(1, kCardRadius, palette_.line));
  } else {
    SetBackground(nullptr);
    SetBorder(nullptr);
  }
  UpdateFloatingPill();
  if (floating_pill_) {
    floating_pill_->SetSpaces(pill_spaces, palette_);
  }
  pill_->SetSpaces(std::move(pill_spaces), palette_);
  // Pinned only: in Auto-hide the floating pill stands in at rest.
  pill_->SetVisible(settings_.edge_pill &&
                    settings_.behavior == argon::Behavior::kPinned);
  PreferredSizeChanged();
  SchedulePaint();
}

bool ArgonSidebarView::InSpace(int index) const {
  // Focus mode hides the other groups' tabs; so does the sidebar. Kept tabs
  // show in every space, and the active tab always shows, so it can't end up
  // unreachable outside the space.
  const std::optional<tab_groups::TabGroupId> focused =
      model_->GetFocusedGroup();
  return model_->IsTabPinned(index) || !focused ||
         index == model_->active_index() ||
         model_->GetTabGroupForTab(index) == focused;
}

ArgonSidebarView::RowKind ArgonSidebarView::KindOf(int index) const {
  if (model_->IsTabPinned(index)) {
    return RowKind::kGlobalPins;
  }
  return argon_pins::IsPin(model_->GetTabAtIndex(index)->GetContents())
             ? RowKind::kSpacePins
             : RowKind::kLoose;
}

bool ArgonSidebarView::AddTabRows(views::View* parent, RowKind kind) {
  // The active tab's dot (the Dot icon setting) is in the space's accent.
  SkColor accent = palette_.ink;
  if (const std::optional<tab_groups::TabGroupId> focused =
          model_->GetFocusedGroup()) {
    accent = NameAndAccent({browser_, *focused}).second;
  }
  bool added = false;
  for (int i = 0; i < model_->count(); ++i) {
    if (KindOf(i) != kind || !InSpace(i)) {
      continue;
    }
    tabs::TabInterface* tab = model_->GetTabAtIndex(i);
    auto weak_tab = tab->GetWeakPtr();
    auto open = base::BindRepeating(&ArgonSidebarView::Activate,
                                    weak_factory_.GetWeakPtr(), weak_tab);
    // Space pins get × too: closing one takes it back to its pinned URL.
    views::Button::PressedCallback close;
    if (kind != RowKind::kGlobalPins) {
      close = base::BindRepeating(&ArgonSidebarView::Close,
                                  weak_factory_.GetWeakPtr(), weak_tab);
    }
    auto* row = parent->AddChildView(std::make_unique<ArgonTabRow>(
        tab, i == model_->active_index(), compact_, palette_, settings_,
        accent, std::move(open), std::move(close)));
    // Right-click: pin, unpin, Favorites, close (argon_tab_menu.h).
    row->set_context_menu_controller(this);
    tab_rows_.emplace(row, weak_tab);
    added = true;
  }
  return added;
}

void ArgonSidebarView::AddNewTabRow(views::BoxLayoutView* row,
                                    bool any_loose) {
  row->SetCrossAxisAlignment(views::BoxLayout::CrossAxisAlignment::kCenter);
  row->SetMainAxisAlignment(compact_
                                ? views::BoxLayout::MainAxisAlignment::kCenter
                                : views::BoxLayout::MainAxisAlignment::kStart);
  auto* new_tab = row->AddChildView(MakeTextButton(
      base::BindRepeating(&ArgonSidebarView::NewTab, base::Unretained(this)),
      compact_ ? u"+" : u"+ New", RowTextSize(settings_.density),
      RowHeight(settings_.density), palette_));
  new_tab->SetTooltipText(u"New tab");
  if (compact_ || !any_loose) {
    return;
  }
  row->SetFlexForView(new_tab, 1);
  auto* clear = row->AddChildView(MakeTextButton(
      base::BindRepeating(&ArgonSidebarView::CloseLooseTabs,
                          base::Unretained(this)),
      u"Clear", kSmallTextSize, RowHeight(settings_.density), palette_));
  clear->SetTooltipText(u"Close every loose tab in this space");
}

void ArgonSidebarView::AddNavigationRow(views::BoxLayoutView* row,
                                        bool with_address) {
  row->SetCrossAxisAlignment(views::BoxLayout::CrossAxisAlignment::kCenter);
  row->SetBetweenChildSpacing(2);
  const auto add_button = [&](const gfx::VectorIcon& icon, int command,
                              std::u16string name) {
    auto* button = row->AddChildView(views::CreateVectorImageButton(
        base::BindRepeating(&ArgonSidebarView::RunCommand,
                            base::Unretained(this), command)));
    // The second color is the disabled one.
    views::SetImageFromVectorIconWithColor(
        button, icon, kNavIconSize,
        views::IconColors(palette_.secondary, palette_.line));
    button->SetPreferredSize(gfx::Size(kCloseSize, kCloseSize));
    button->SetTooltipText(name);
    button->GetViewAccessibility().SetName(name);
    return button;
  };
  back_ = add_button(vector_icons::kArrowBackIcon, IDC_BACK, u"Back");
  forward_ =
      add_button(vector_icons::kArrowForwardIcon, IDC_FORWARD, u"Forward");
  add_button(vector_icons::kRefreshIcon, IDC_RELOAD, u"Reload");
  if (with_address) {
    AddAddressButton(row);
  }
}

void ArgonSidebarView::AddAddressButton(views::BoxLayoutView* row) {
  row->SetCrossAxisAlignment(views::BoxLayout::CrossAxisAlignment::kCenter);
  address_ = row->AddChildView(MakeTextButton(
      base::BindRepeating(&ArgonSidebarView::EditAddress,
                          base::Unretained(this)),
      std::u16string(), kSmallTextSize, RowHeight(settings_.density),
      palette_));
  // Elide the start, so the registrable domain stays visible: this is the only
  // place the page's origin shows without the toolbar.
  address_->SetElideBehavior(gfx::ELIDE_HEAD);
  address_->SetTooltipText(u"Edit address (\u2318L)");
  row->SetFlexForView(address_, 1);
}

void ArgonSidebarView::UpdateNavigation() {
  content::WebContents* contents = model_->GetActiveWebContents();
  if (!contents) {
    return;
  }
  if (back_) {
    back_->SetEnabled(contents->GetController().CanGoBack());
    forward_->SetEnabled(contents->GetController().CanGoForward());
  }
  if (!address_) {
    return;
  }
  // The site, as Arc shows it: host without "www.", or the whole URL when
  // there's no host.
  const GURL& url = contents->GetVisibleURL();
  std::string host(url.host());
  if (base::StartsWith(host, "www.")) {
    host.erase(0, 4);
  }
  std::u16string text = base::UTF8ToUTF16(host.empty() ? url.spec() : host);
  // With the toolbar hidden this is the only security indicator: plain HTTP
  // and certificate errors say so.
  content::NavigationEntry* entry = contents->GetController().GetVisibleEntry();
  const bool not_secure =
      url.SchemeIs(url::kHttpScheme) ||
      (entry && net::IsCertStatusError(entry->GetSSL().cert_status));
  if (not_secure) {
    text = u"Not secure \u00b7 " + text;
  }
  address_->SetText(text);
  address_->SetTextColor(views::Button::STATE_NORMAL,
                         not_secure ? palette_.warning : palette_.muted);
}

void ArgonSidebarView::RunCommand(int command) {
  chrome::ExecuteCommand(browser_, command);
}

void ArgonSidebarView::EditAddress() {
  ShowArgonCommandBar(browser_, /*new_tab=*/false);
}

void ArgonSidebarView::AddSpaceButtons(views::BoxLayoutView* row) {
  row->SetCrossAxisAlignment(views::BoxLayout::CrossAxisAlignment::kCenter);
  row->SetBetweenChildSpacing(2);
  const std::optional<tab_groups::TabGroupId> current =
      model_->GetFocusedGroup();
  // Every space in the window set: other profiles' spaces live in their own
  // windows (argon_window_set.h).
  const std::vector<ArgonWindowSet::Space> spaces =
      ArgonWindowSet::Get()->List(browser_);
  for (size_t i = 0; i < spaces.size(); ++i) {
    const ArgonWindowSet::Space& space = spaces[i];
    const auto [name, accent] = NameAndAccent(space);
    const bool is_current = space.browser == browser_ && space.id == current;
    // ponytail: the name's first letter stands in for space icons.
    std::u16string text = name.substr(0, 1);
    if (settings_.switcher == argon::Switcher::kNames) {
      text = name;
    } else if (settings_.switcher == argon::Switcher::kDots) {
      text.clear();
    }
    auto* button = row->AddChildView(MakeTextButton(
        base::BindRepeating(&ArgonSidebarView::SwitchSpace,
                            base::Unretained(this), space),
        std::move(text), RowTextSize(settings_.density),
        RowHeight(settings_.density), palette_));
    // "Name · ⌃N", as in the handoff.
    button->SetTooltipText(
        i < 9 ? name + u" \u00b7 \u2303" + base::NumberToString16(i + 1)
              : name);
    button->GetViewAccessibility().SetName(name);
    // Right-click: which profile the space uses (argon_space_menu.h).
    button->set_context_menu_controller(this);
    space_buttons_.emplace(button, space);
    if (settings_.switcher == argon::Switcher::kDots) {
      // The handoff's dots: 7px muted, the current one 10px in its accent.
      const int row_height = RowHeight(settings_.density);
      const int dot = is_current ? kCurrentSwitcherDot : kDotSize;
      button->SetPreferredSize(gfx::Size(kSwitcherDotWidth, row_height));
      button->SetBackground(views::CreateBackgroundFromPainter(
          views::Painter::CreateSolidRoundRectPainter(
              // A radius past half the size keeps odd dots round.
              is_current ? accent : palette_.muted, kSwitcherDotWidth,
              gfx::Insets::VH((row_height - dot) / 2,
                              (kSwitcherDotWidth - dot) / 2))));
      continue;
    }
    // The current space is filled with its accent, the others drawn in it.
    if (is_current) {
      for (const auto state : {views::Button::STATE_NORMAL,
                               views::Button::STATE_HOVERED,
                               views::Button::STATE_PRESSED}) {
        button->SetTextColor(state, SK_ColorWHITE);
      }
      button->SetBackground(
          views::CreateRoundedRectBackground(accent, kRowRadius));
    } else {
      button->SetTextColor(views::Button::STATE_NORMAL, accent);
    }
  }
  auto* add = row->AddChildView(MakeTextButton(
      base::BindRepeating(&ArgonSpaces::Create, base::Unretained(spaces_.get())),
      u"+", RowTextSize(settings_.density),
      RowHeight(settings_.density), palette_));
  add->SetTooltipText(u"New space");
}

void ArgonSidebarView::ShowContextMenuForViewImpl(
    views::View* source,
    const gfx::Point& point,
    ui::mojom::MenuSourceType source_type) {
  // shortcut: no expand-on-hover lock while a menu is open, so the Auto-hide
  // card may slide away under it; hold one (as system_menu_model_delegate.cc)
  // if testing shows it does.
  if (const auto it = space_buttons_.find(source); it != space_buttons_.end()) {
    ShowArgonSpaceMenu(source, it->second, point, source_type);
  } else if (const auto row = tab_rows_.find(source); row != tab_rows_.end()) {
    ShowArgonTabMenu(source, browser_, row->second, point, source_type);
  }
}

void ArgonSidebarView::SwitchSpace(const ArgonWindowSet::Space& space) {
  ArgonWindowSet::Get()->Switch(browser_, space);
}

void ArgonSidebarView::Activate(base::WeakPtr<tabs::TabInterface> tab) {
  if (!tab) {
    return;
  }
  const int index = model_->GetIndexOfTab(tab.get());
  if (index != TabStripModel::kNoTab) {
    model_->ActivateTabAt(index, TabStripUserGestureDetails(
                                     TabStripUserGestureDetails::GestureType::kMouse));
  }
}

// Closed tabs stay reopenable with Cmd+Shift+T (historical tab entries).
bool ArgonSidebarView::CloseTab(base::WeakPtr<tabs::TabInterface> tab) {
  if (!tab) {
    return false;
  }
  const int index = model_->GetIndexOfTab(tab.get());
  if (index == TabStripModel::kNoTab) {
    return false;
  }
  model_->CloseWebContentsAt(index, TabCloseTypes::CLOSE_USER_GESTURE |
                                        TabCloseTypes::CLOSE_CREATE_HISTORICAL_TAB);
  return true;
}

void ArgonSidebarView::Close(base::WeakPtr<tabs::TabInterface> tab) {
  const std::optional<SessionID> newest = NewestClosedEntry();
  if (!CloseTab(tab)) {
    return;
  }
  // Only offer Undo for what reached the recently closed list (not a blank
  // tab, nothing in incognito, not a tab kept open by a "Leave site?" prompt).
  if (const int entries = ClosedEntriesSince(newest)) {
    ShowArgonToast(browser_, u"Closed tab",
                   base::BindOnce(&ArgonSidebarView::Reopen,
                                  weak_factory_.GetWeakPtr(), entries));
  }
}

std::optional<SessionID> ArgonSidebarView::NewestClosedEntry() {
  const sessions::TabRestoreService* service =
      TabRestoreServiceFactory::GetForProfile(browser_->GetProfile());
  if (!service || service->entries().empty()) {
    return std::nullopt;
  }
  return service->entries().front()->id;
}

int ArgonSidebarView::ClosedEntriesSince(std::optional<SessionID> newest) {
  const sessions::TabRestoreService* service =
      TabRestoreServiceFactory::GetForProfile(browser_->GetProfile());
  if (!service) {
    return 0;
  }
  // New entries go to the front.
  int count = 0;
  for (const auto& entry : service->entries()) {
    if (newest && entry->id == *newest) {
      break;
    }
    ++count;
  }
  return count;
}

// Each closed tab is its own entry in the recently closed list, newest first.
void ArgonSidebarView::Reopen(int count) {
  for (int i = 0; i < count; ++i) {
    chrome::ExecuteCommand(browser_, IDC_RESTORE_TAB);
  }
}

void ArgonSidebarView::CloseLooseTabs() {
  std::vector<base::WeakPtr<tabs::TabInterface>> loose;
  for (int i = 0; i < model_->count(); ++i) {
    if (KindOf(i) == RowKind::kLoose && InSpace(i)) {
      loose.push_back(model_->GetTabAtIndex(i)->GetWeakPtr());
    }
  }
  // Closing a window's last tab closes the window; Clear only empties the space.
  // (Not IDC_NEW_TAB, which opens the command bar.)
  if (static_cast<int>(loose.size()) == model_->count()) {
    chrome::NewTab(browser_, NewTabTypes::kNewTabCommand);
  }
  const std::optional<SessionID> newest = NewestClosedEntry();
  int closed = 0;
  for (const auto& tab : loose) {
    closed += CloseTab(tab);
  }
  const int entries = ClosedEntriesSince(newest);
  if (closed && entries) {
    ShowArgonToast(browser_,
                   closed == 1 ? std::u16string(u"Cleared 1 tab")
                               : u"Cleared " + base::NumberToString16(closed) +
                                     u" tabs",
                   base::BindOnce(&ArgonSidebarView::Reopen,
                                  weak_factory_.GetWeakPtr(), entries));
  }
}

void ArgonSidebarView::NewTab() {
  chrome::ExecuteCommand(browser_, IDC_NEW_TAB);
}

BEGIN_METADATA(ArgonSidebarView)
END_METADATA
