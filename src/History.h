#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

#include "SmackEngine.h"

/** One engine hop packed for the trip from the audio thread to the UI. */
struct PackedHop
{
  std::array<uint8_t, SmackEngine::kBands> level;   // -110..0 dB
  std::array<uint8_t, SmackEngine::kBands> removed; // share of the band's amplitude taken out
  uint8_t click;

  static constexpr float kFloor = -110.f;

  static PackedHop From(const SmackEngine::Hop& h)
  {
    auto to8 = [](float v) { return static_cast<uint8_t>(std::clamp(v, 0.f, 1.f) * 255.f + 0.5f); };
    PackedHop p;
    for (int b = 0; b < SmackEngine::kBands; b++)
    {
      p.level[b] = to8(1.f - h.level[b] / kFloor);
      p.removed[b] = to8(1.f - h.gain[b]);
    }
    p.click = to8(h.click);
    return p;
  }
};

/** The last few seconds as the UI shows them. Main thread only. Outlives the editor, so reopening it keeps the picture. */
class History
{
public:
  static constexpr int kCols = 512, kRows = SmackEngine::kBands, kHopsPerCol = 2;

  struct Column
  {
    std::array<float, kRows> level{};   // 0..1 on screen
    std::array<float, kRows> removed{}; // 0..1
    float smack = 0.f;                  // > 0 on the column that carries a smack's marker: how strongly it was treated
  };

  void Add(const PackedHop& h)
  {
    for (int b = 0; b < kRows; b++)
    {
      mAcc.level[b] = std::max(mAcc.level[b], h.level[b] / 255.f);
      mAcc.removed[b] = std::max(mAcc.removed[b], h.removed[b] / 255.f);
    }
    mAccClick = std::max(mAccClick, h.click / 255.f);
    if (++mAccHops < kHopsPerCol) return;

    // scale the picture to the recording: loudest band of the recent past at the top, 75 dB below it at the bottom
    const float peak = *std::max_element(mAcc.level.begin(), mAcc.level.end());
    mRef = std::max({mRef - 0.0002f, peak, 0.35f});
    constexpr float range = 75.f / -PackedHop::kFloor;
    float treated = 0.f, weight = 1e-6f;
    for (int b = 0; b < kRows; b++)
    {
      mAcc.level[b] = std::clamp((mAcc.level[b] - mRef) / range + 1.f, 0.f, 1.f);
      treated += mAcc.level[b] * mAcc.removed[b];
      weight += mAcc.level[b];
    }
    treated /= weight;

    // one marker per smack, on its first column
    const bool smack = mAccClick > 0.5f;
    if (smack && !mInSmack) mAcc.smack = std::max(0.01f, treated);
    if (smack && mInSmack) At(mSmackAge).smack = std::max(At(mSmackAge).smack, treated);
    mSmackAge = mInSmack ? mSmackAge + 1 : 0;
    mInSmack = smack && mSmackAge < kCols - 1;

    mData[mCount % kCols] = mAcc;
    mCount++;
    mActivity = std::max(mActivity * 0.94f, treated);
    mAcc = {};
    mAccClick = 0.f;
    mAccHops = 0;
  }

  int64_t Count() const { return mCount; }
  float Activity() const { return mActivity; }
  /** @param age 0 = newest */
  const Column& operator[](int age) const { return mData[(mCount - 1 - age + 2 * kCols) % kCols]; }

private:
  Column& At(int age) { return mData[(mCount - 1 - age + 2 * kCols) % kCols]; }

  std::vector<Column> mData{static_cast<size_t>(kCols)};
  Column mAcc;
  float mAccClick = 0.f, mRef = 0.f, mActivity = 0.f;
  int mAccHops = 0, mSmackAge = 0;
  int64_t mCount = 0;
  bool mInSmack = false;
};
