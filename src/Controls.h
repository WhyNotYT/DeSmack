#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

#include "IControls.h"
#include "History.h"

BEGIN_IPLUG_NAMESPACE
BEGIN_IGRAPHICS_NAMESPACE

/** Two voices only: cool grey is the recording, coral is a smack. */
namespace theme
{
const IColor kBackground = IColor::FromColorCode(0x191B1F);
const IColor kWell = IColor::FromColorCode(0x0F1114);
const IColor kTrack = IColor::FromColorCode(0x33373E);
const IColor kDim = IColor::FromColorCode(0x8A919C);
const IColor kInk = IColor::FromColorCode(0xE9ECF0);
const IColor kSmack = IColor::FromColorCode(0xFF6B57);
} // namespace theme

/** A caption under a control. */
inline void DrawLabel(IGraphics& g, const char* text, const IRECT& bounds, bool lit)
{
  g.DrawText(IText(13.5f, lit ? theme::kInk : theme::kDim, "Roboto-Regular"), text, bounds);
}

/** The single main control. The arc is the setting; the ring around it lights up while something is being removed. */
class StrengthKnob final : public IKnobControlBase
{
public:
  StrengthKnob(const IRECT& bounds, int paramIdx, int bypassParam, const History& history)
  : IKnobControlBase(bounds, paramIdx)
  , mHistory(history)
  , mBypassParam(bypassParam)
  {
  }

  bool IsDirty() override
  {
    // the history only advances with audio, so let the light fade on its own as well
    if (mHistory.Count() != mSeen)
    {
      mSeen = mHistory.Count();
      mGlow = std::max(mGlow * 0.93f, mHistory.Activity());
    }
    else
      mGlow *= 0.93f;
    if (std::abs(mGlow - mDrawn) > 0.004f || Bypassed() != mDrawnBypassed) return true;
    return IKnobControlBase::IsDirty();
  }

  void Draw(IGraphics& g) override
  {
    constexpr float kSweep = 135.f;
    const float cx = mRECT.MW(), cy = mRECT.MH(), r = mRECT.W() * 0.5f - 12.f;
    const float a = -kSweep + 2.f * kSweep * static_cast<float>(GetValue());
    const bool hot = mMouseIsOver || mMouseDown;
    IStrokeOptions round;
    round.mCapOption = ELineCap::Round;
    mDrawn = mGlow;
    mDrawnBypassed = Bypassed();
    const IColor ink = mDrawnBypassed ? theme::kDim.WithOpacity(0.6f) : theme::kInk;

    auto arc = [&](const IColor& c, float radius, float from, float to, float width) {
      g.PathClear();
      g.PathArc(cx, cy, radius, from, to);
      g.PathStroke(c, width, round);
    };

    const float glow = std::clamp(mGlow * 1.8f, 0.f, 1.f);
    if (glow > 0.02f)
    {
      g.FillCircle(theme::kSmack.WithOpacity(0.10f * glow), cx, cy, r + 9.f);
      arc(theme::kSmack.WithOpacity(glow), r + 8.f, -kSweep, kSweep, 2.f);
    }
    arc(theme::kTrack, r, -kSweep, kSweep, 6.f);
    if (GetValue() > 0.001) arc(ink, r, -kSweep, a, 6.f);

    g.FillCircle(IColor::FromColorCode(hot ? 0x2B2F36 : 0x24272D), cx, cy, r - 12.f);
    const float rad = (a - 90.f) * 3.14159265f / 180.f, in = r - 27.f, out = r - 18.f;
    g.PathClear();
    g.PathMoveTo(cx + in * std::cos(rad), cy + in * std::sin(rad));
    g.PathLineTo(cx + out * std::cos(rad), cy + out * std::sin(rad));
    g.PathStroke(ink, 3.f, round);

    WDL_String str;
    str.SetFormatted(8, "%.0f", GetValue() * 100.);
    g.DrawText(IText(26.f, ink, "Roboto-Regular"), str.Get(), mRECT);
    DrawLabel(g, "Strength", mRECT.GetFromBottom(16.f).GetVShifted(-5.f), hot);
  }

private:
  bool Bypassed() { return GetDelegate()->GetParam(mBypassParam)->Bool(); }

  const History& mHistory;
  const int mBypassParam;
  bool mDrawnBypassed = false;
  int64_t mSeen = 0;
  float mGlow = 0.f, mDrawn = 0.f;
};

namespace icons
{
constexpr float kLine = 2.4f;

inline void Headphones(IGraphics& g, const IColor& ink, float cx, float cy)
{
  constexpr float r = 10.f;
  IStrokeOptions round;
  round.mCapOption = ELineCap::Round;
  g.PathClear();
  g.PathMoveTo(cx - r, cy + 4.f);
  g.PathArc(cx, cy + 1.f, r, -90.f, 90.f);
  g.PathLineTo(cx + r, cy + 4.f);
  g.PathStroke(ink, kLine, round);
  g.FillRoundRect(ink, IRECT(cx - r - 2.f, cy + 2.f, cx - r + 4.f, cy + 11.f), 2.5f);
  g.FillRoundRect(ink, IRECT(cx + r - 4.f, cy + 2.f, cx + r + 2.f, cy + 11.f), 2.5f);
}

inline void Power(IGraphics& g, const IColor& ink, float cx, float cy)
{
  IStrokeOptions round;
  round.mCapOption = ELineCap::Round;
  g.PathClear();
  g.PathArc(cx, cy + 1.f, 9.f, 40.f, 320.f);
  g.PathStroke(ink, kLine, round);
  g.DrawLine(ink, cx, cy - 9.5f, cx, cy - 0.5f, nullptr, kLine);
}
} // namespace icons

/** A switch with an icon and a caption under it. Filled while it is on. */
class IconButton final : public ISwitchControlBase
{
public:
  using Icon = void (*)(IGraphics& g, const IColor& ink, float cx, float cy);

  IconButton(const IRECT& bounds, int paramIdx, const IColor& onColor, Icon icon, const char* label)
  : ISwitchControlBase(bounds, paramIdx)
  , mOnColor(onColor)
  , mIcon(icon)
  , mLabel(label)
  {
  }

  void Draw(IGraphics& g) override
  {
    const bool on = GetValue() > 0.5;
    const IRECT face = mRECT.GetReducedFromBottom(18.f);
    g.FillRoundRect(on ? mOnColor : IColor::FromColorCode(mMouseIsOver ? 0x2B2F36 : 0x24272D), face, 10.f);
    mIcon(g, on ? theme::kWell : mMouseIsOver ? theme::kInk : theme::kDim, face.MW(), face.MH());
    DrawLabel(g, mLabel, mRECT.GetFromBottom(14.f), on || mMouseIsOver);
  }

private:
  const IColor mOnColor;
  const Icon mIcon;
  const char* mLabel;
};

/** Scrolling picture of the voice, low notes at the bottom. Whatever is removed glows coral, with a dot above each smack. */
class SmackView final : public IControl
{
public:
  SmackView(const IRECT& bounds, const History& history, int listenParam, int bypassParam)
  : IControl(bounds)
  , mHistory(history)
  , mListenParam(listenParam)
  , mBypassParam(bypassParam)
  , mPixels(kCols * kRows * 4)
  {
    mIgnoreMouse = true;
    mPos = static_cast<double>(history.Count());
  }

  bool IsDirty() override
  {
    // audio arrives in blocks; chase it smoothly instead of jumping
    const double head = static_cast<double>(mHistory.Count());
    const bool bypass = GetDelegate()->GetParam(mBypassParam)->Bool();
    const bool listen = GetDelegate()->GetParam(mListenParam)->Bool() && !bypass;
    const float dim = mDim + ((listen ? 0.12f : bypass ? 0.5f : 1.f) - mDim) * 0.25f;
    const bool moved = std::abs(head - mPos) > 0.01 || std::abs(dim - mDim) > 0.002f;
    mPos = std::abs(head - mPos) > 0.02 && head - mPos < 64. ? mPos + (head - mPos) * 0.2 : head;
    mDim = dim;
    return moved || IControl::IsDirty();
  }

  void Draw(IGraphics& g) override
  {
    g.FillRoundRect(theme::kWell, mRECT, 8.f);
    const IRECT view = mRECT.GetPadded(-8.f).GetReducedFromTop(14.f);
    g.PathClipRegion(mRECT.GetPadded(-6.f));

    // newest finished column sits at the right edge; the not-yet-reached ones wait just outside it
    const float colW = view.W() / kVisible;
    const float ahead = static_cast<float>(static_cast<double>(mHistory.Count()) - mPos) * colW;
    const float left = view.R + ahead - kCols * colW;

    Paint();
    auto* vg = static_cast<NVGcontext*>(g.GetDrawContext());
    if (mImage == 0)
      mImage = nvgCreateImageRGBA(vg, kCols, kRows, NVG_IMAGE_PREMULTIPLIED, mPixels.data());
    else
      nvgUpdateImage(vg, mImage, mPixels.data());
    nvgBeginPath(vg);
    nvgRect(vg, view.L, view.T, view.W(), view.H());
    nvgFillPaint(vg, nvgImagePattern(vg, left, view.T, kCols * colW, view.H(), 0.f, mImage, 1.f));
    nvgFill(vg);

    for (int age = 0; age < kCols; age++)
    {
      const float s = mHistory[age].smack, x = left + (kCols - age - 0.5f) * colW;
      if (s <= 0.f || x < view.L || x > view.R) continue;
      const float strength = std::clamp(s * 2.5f, 0.f, 1.f);
      g.FillCircle(theme::kSmack.WithOpacity(0.35f + 0.65f * strength), x, mRECT.T + 13.f, 1.8f + 1.4f * strength);
    }
    g.PathClipRegion();
  }

private:
  static constexpr int kCols = History::kCols;
  static constexpr int kFirstBand = 3; // the lowest bands are narrower than the FFT resolves and only show rumble
  static constexpr int kRows = History::kRows - kFirstBand;
  static constexpr float kVisible = kCols - 40.f; // leaves room for columns still scrolling in

  void Paint()
  {
    for (int c = 0; c < kCols; c++)
    {
      const auto& col = mHistory[kCols - 1 - c];
      for (int row = 0; row < kRows; row++)
      {
        const int b = row + kFirstBand;
        const float v = col.level[b], shape = v * v * (3.f - 2.f * v);
        const float rem = std::clamp(col.removed[b] * 2.f - 0.15f, 0.f, 1.f);
        // smacks are often faint, so they get a much brighter curve than the voice around them
        const float voice = shape * 0.6f * (1.f - rem) * mDim, smack = std::min(1.f, 1.3f * std::sqrt(v)) * rem;
        uint8_t* p = &mPixels[((kRows - 1 - row) * kCols + c) * 4];
        const float rgb[3] = {voice * 186.f + smack * 255.f, voice * 202.f + smack * 107.f, voice * 222.f + smack * 87.f};
        const float alpha = std::clamp(voice + smack, 0.f, 1.f);
        for (int i = 0; i < 3; i++) p[i] = static_cast<uint8_t>(std::min(rgb[i], alpha * 255.f));
        p[3] = static_cast<uint8_t>(alpha * 255.f);
      }
    }
  }

  const History& mHistory;
  const int mListenParam, mBypassParam;
  std::vector<uint8_t> mPixels;
  int mImage = 0; // belongs to the drawing context, which outlives this control and frees it
  double mPos = 0.;
  float mDim = 1.f;
};

END_IGRAPHICS_NAMESPACE
END_IPLUG_NAMESPACE
