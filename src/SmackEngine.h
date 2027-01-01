#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

#include "../model/desmack_model.h"

/** Lip-smack remover: a small causal network looks at 32 band powers per ~2.9 ms hop and returns a gain per band.
 *
 * The network expects a 512/128 STFT at 44.1 kHz. At any other rate the window and hop keep the same duration in
 * seconds and the spectrum is read at the same 86 Hz grid, so the network always sees the same thing.
 * No allocation, locking or I/O happens in Process(). */
class SmackEngine
{
public:
  static constexpr int kBands = DESMACK_MODEL_BANDS;
  static constexpr int kMaxChans = 2;
  static constexpr float kMaxStrength = 3.5f; // beyond this only the damage grows

  /** What the network saw and did in one hop. Handed to the UI. */
  struct Hop
  {
    std::array<float, kBands> level; // dB, relative to a full-scale sine
    std::array<float, kBands> gain;  // 0..1
    float click;                     // probability that this hop is a smack
  };

  /** Allocates. Call from a non-realtime context. */
  void Prepare(double sampleRate)
  {
    const double ratio = sampleRate / kRefRate;
    mHop = std::max(16, static_cast<int>(std::lround(kRefHop * ratio)));
    mWin = mHop * kOverlap;
    mFFTSize = 1;
    while (mFFTSize < mWin * (mWin == kRefWin ? 1.0 : 1.8)) mFFTSize *= 2;

    mWindow.resize(mWin);
    for (int i = 0; i < mWin; i++)
      mWindow[i] = static_cast<float>(std::sqrt(0.5 - 0.5 * std::cos(2.0 * kPi * i / mWin)));

    mTwRe.resize(mFFTSize / 2);
    mTwIm.resize(mFFTSize / 2);
    for (int i = 0; i < mFFTSize / 2; i++)
    {
      mTwRe[i] = static_cast<float>(std::cos(2.0 * kPi * i / mFFTSize));
      mTwIm[i] = static_cast<float>(-std::sin(2.0 * kPi * i / mFFTSize));
    }

    // reference bin -> position in this FFT, and back
    const double binsPerRef = (kRefRate / kRefWin) / (sampleRate / mFFTSize);
    const int nyq = mFFTSize / 2;
    for (int k = 0; k < kRefBins; k++)
      mRefPos[k] = static_cast<float>(std::min(k * binsPerRef, static_cast<double>(nyq)));
    mBinPos.resize(nyq + 1);
    for (int k = 0; k <= nyq; k++)
      mBinPos[k] = static_cast<float>(std::min(k / binsPerRef, kRefBins - 1.0));
    mPowerScale = static_cast<float>((kRefRate / sampleRate) * (static_cast<double>(kRefWin) / mWin));

    MakeBands();

    mIn.Resize(mWin);
    mOut.Resize(mWin);
    mPower.assign(nyq + 1, 0.f);
    mFFT.Resize(mFFTSize);
    mScratch.Resize(mFFTSize);
    for (auto& s : mSpectra) s.Resize(mFFTSize);
    Reset();
  }

  void Reset()
  {
    mIn.Clear();
    mOut.Clear();
    for (auto& s : mSpectra) s.Clear();
    for (auto& e : mLevels) e.fill(0.f);
    mFill = 0;
    mFrame = 0;
    desmack_model_reset(mModel.get());
  }

  int Latency() const { return mWin + kLook * mHop; }
  int HopSize() const { return mHop; }

  /** @param strength mask exponent: 0 = untouched, 1 = as trained, up to kMaxStrength
   *  @param listen output only what is being removed
   *  @param onHop called with a const Hop& once per hop, aligned with the audio being output */
  template <typename T, typename F>
  void Process(T** inputs, T** outputs, int nChans, int nFrames, float strength, bool listen, F&& onHop)
  {
    nChans = std::min(nChans, kMaxChans);
    for (int s = 0; s < nFrames; s++)
    {
      // both channels travel through one complex FFT as real and imaginary part; the mask is real, so they stay separate
      const float l = Finite(inputs[0][s]);
      const float r = nChans > 1 ? Finite(inputs[1][s]) : 0.f;
      outputs[0][s] = static_cast<T>(mOut.re[mFill]);
      if (nChans > 1) outputs[1][s] = static_cast<T>(mOut.im[mFill]);
      mIn.re[mWin - mHop + mFill] = l;
      mIn.im[mWin - mHop + mFill] = r;

      if (++mFill == mHop)
      {
        mFill = 0;
        RunHop(nChans, strength, listen, onHop);
      }
    }
  }

private:
  static constexpr double kPi = 3.14159265358979323846;
  static constexpr double kRefRate = 44100.0;
  static constexpr int kRefWin = 512, kRefHop = 128, kOverlap = 4;
  static constexpr int kRefBins = kRefWin / 2 + 1;
  static constexpr int kLook = DESMACK_MODEL_LOOKAHEAD;
  static constexpr int kRing = kLook + 1;

  /** Split real/imaginary arrays, so the loops over them vectorise. */
  struct Spectrum
  {
    std::vector<float> re, im;
    void Resize(int n) { re.assign(n, 0.f); im.assign(n, 0.f); }
    void Clear() { std::fill(re.begin(), re.end(), 0.f); std::fill(im.begin(), im.end(), 0.f); }
  };

  template <typename T>
  static float Finite(T v) { const float f = static_cast<float>(v); return std::isfinite(f) ? f : 0.f; }

  template <typename F>
  void RunHop(int nChans, float strength, bool listen, F& onHop)
  {
    const int nyq = mFFTSize / 2, mask = mFFTSize - 1;

    // analysis
    Window(mIn.re, mFFT.re);
    Window(mIn.im, mFFT.im);
    Transform(mFFT);
    const int slot = static_cast<int>(mFrame % kRing);
    mSpectra[slot] = mFFT;

    // mean power over channels: |Z[k]|^2 + |Z[-k]|^2 = 2(|L|^2 + |R|^2)
    const float scale = mPowerScale / (2.f * nChans);
    for (int k = 0; k <= nyq; k++) mPower[k] = scale * (Power(mFFT, k) + Power(mFFT, (mFFTSize - k) & mask));

    std::array<float, kRefBins> ref;
    for (int k = 0; k < kRefBins; k++) ref[k] = Lerp(mPower.data(), nyq, mRefPos[k]);
    auto& level = mLevels[slot];
    for (int b = 0; b < kBands; b++)
    {
      const auto& w = mBands[b];
      float e = 0.f;
      for (int k = 0; k < kRefBins; k++) e += w[k] * ref[k];
      level[b] = e * mBandNorm[b];
    }

    std::array<float, kBands> gain;
    float click;
    desmack_model_run(mModel.get(), level.data(), gain.data(), &click);

    // the network answers for the hop kLook frames back
    if (mFrame >= kLook)
    {
      const int past = static_cast<int>((mFrame - kLook) % kRing);
      Hop hop;
      for (int b = 0; b < kBands; b++)
      {
        gain[b] = strength > 0.f ? std::pow(gain[b], strength) : 1.f;
        hop.gain[b] = gain[b];
        hop.level[b] = 10.f * std::log10(mLevels[past][b] + 1e-12f) - 44.24f; // full-scale sine at bin centre = (sum(window)/2)^2
      }
      hop.click = click;

      std::array<float, kRefBins> g{};
      for (int b = 0; b < kBands; b++)
        for (int k = 0; k < kRefBins; k++) g[k] += gain[b] * mBands[b][k];
      if (listen)
        for (auto& v : g) v = 1.f - v;

      const auto& X = mSpectra[past];
      for (int k = 0; k <= nyq; k++)
      {
        const float v = Lerp(g.data(), kRefBins - 1, mBinPos[k]);
        const int j = (mFFTSize - k) & mask;
        // conjugate in, conjugate out: the forward transform doubles as the inverse
        mFFT.re[k] = X.re[k] * v;
        mFFT.im[k] = -X.im[k] * v;
        mFFT.re[j] = X.re[j] * v;
        mFFT.im[j] = -X.im[j] * v;
      }
      Transform(mFFT);
      const float norm = 0.5f / mFFTSize; // squared window sums to 2 at 4x overlap
      OverlapAdd(mFFT.re, mOut.re, norm);
      OverlapAdd(mFFT.im, mOut.im, -norm);
      onHop(static_cast<const Hop&>(hop));
    }
    mFrame++;
  }

  static float Power(const Spectrum& s, int k) { return s.re[k] * s.re[k] + s.im[k] * s.im[k]; }

  /** Windowed, zero-padded copy of the input history, which then moves on by one hop. */
  void Window(std::vector<float>& in, std::vector<float>& out) const
  {
    for (int i = 0; i < mWin; i++) out[i] = in[i] * mWindow[i];
    std::fill(out.begin() + mWin, out.end(), 0.f);
    std::copy(in.begin() + mHop, in.end(), in.begin());
  }

  void OverlapAdd(const std::vector<float>& frame, std::vector<float>& out, float gain) const
  {
    std::copy(out.begin() + mHop, out.end(), out.begin());
    std::fill(out.end() - mHop, out.end(), 0.f);
    for (int i = 0; i < mWin; i++) out[i] += frame[i] * gain * mWindow[i];
  }

  /** Triangles evenly spaced on the ERB scale, which add up to 1 in every bin. */
  void MakeBands()
  {
    auto erb = [](double hz) { return 21.4 * std::log10(1. + 0.00437 * hz); };
    const double step = erb(kRefRate / 2) / (kBands + 1);
    for (auto& band : mBands) band.fill(0.f);
    mBandNorm.fill(0.f);
    for (int k = 0; k < kRefBins; k++)
    {
      const double hz = k * kRefRate / kRefWin, pos = erb(hz) / step;
      std::array<double, kBands> w;
      double sum = 0.;
      for (int b = 0; b < kBands; b++) w[b] = std::max(0., 1. - std::abs(pos - (b + 1)));
      if (hz < 100.) w[0] = 1.;
      if (pos > kBands) w[kBands - 1] = 1.;
      for (double v : w) sum += v;
      for (int b = 0; b < kBands; b++) mBandNorm[b] += mBands[b][k] = static_cast<float>(w[b] / sum);
    }
    for (auto& n : mBandNorm) n = 1.f / n;
  }

  static float Lerp(const float* v, int last, float pos)
  {
    const int i = std::min(static_cast<int>(pos), last);
    const float frac = pos - static_cast<float>(i);
    return frac > 0.f && i < last ? v[i] + frac * (v[i + 1] - v[i]) : v[i];
  }

  /** Forward complex FFT, radix-2 Stockham: self-sorting, so the inner loop is a plain run over contiguous floats. */
  void Transform(Spectrum& a)
  {
    Spectrum* src = &a;
    Spectrum* dst = &mScratch;
    for (int half = mFFTSize / 2, stride = 1; half >= 1; half /= 2, stride *= 2)
    {
      for (int p = 0; p < half; p++)
        Butterflies(src->re.data() + stride * p, src->im.data() + stride * p, dst->re.data() + 2 * stride * p, dst->im.data() + 2 * stride * p,
                    stride * half, stride, mTwRe[p * stride], mTwIm[p * stride]);
      std::swap(src, dst);
    }
    if (src != &a) std::swap(a, mScratch);
  }

  static void Butterflies(const float* __restrict xr, const float* __restrict xi, float* __restrict yr, float* __restrict yi,
                          int span, int n, float wr, float wi)
  {
    for (int q = 0; q < n; q++)
    {
      const float ar = xr[q], ai = xi[q], br = xr[q + span], bi = xi[q + span];
      const float dr = ar - br, di = ai - bi;
      yr[q] = ar + br;
      yi[q] = ai + bi;
      yr[q + n] = dr * wr - di * wi;
      yi[q + n] = dr * wi + di * wr;
    }
  }

  int mHop = kRefHop, mWin = kRefWin, mFFTSize = kRefWin, mFill = 0;
  int64_t mFrame = 0;
  float mPowerScale = 1.f;
  std::vector<float> mWindow, mPower, mBinPos, mTwRe, mTwIm;
  Spectrum mIn, mOut, mFFT, mScratch;
  std::array<Spectrum, kRing> mSpectra;
  std::array<std::array<float, kBands>, kRing> mLevels{};
  std::array<float, kRefBins> mRefPos{};
  std::array<std::array<float, kRefBins>, kBands> mBands{};
  std::array<float, kBands> mBandNorm{};

  struct FreeModel { void operator()(DesmackModel* m) const { desmack_model_destroy(m); } };
  std::unique_ptr<DesmackModel, FreeModel> mModel{desmack_model_create()};
};
