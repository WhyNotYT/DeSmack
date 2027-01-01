// Checks the engine and the model library for what every host relies on.
#include <cmath>
#include <cstdio>
#include <limits>
#include <random>
#include <vector>

#include "../src/SmackEngine.h"

namespace
{
using Audio = std::vector<std::vector<double>>;

int failures = 0;

void Check(bool ok, const char* what, double rate, double value)
{
  printf("%s  %6.0f Hz  %s (%g)\n", ok ? "ok  " : "FAIL", rate, what, value);
  failures += !ok;
}

/** Noise with a level like speech, and short loud clicks in it. */
Audio MakeInput(double rate, int channels)
{
  std::mt19937 rng(1);
  std::normal_distribution<double> noise;
  Audio x(channels, std::vector<double>(static_cast<size_t>(rate * 2)));
  for (auto& ch : x)
    for (size_t i = 0; i < ch.size(); i++)
      ch[i] = noise(rng) * (std::fmod(i / rate, 0.3) < 0.004 ? 0.1 : 0.001);
  return x;
}

/** Runs in blocks of random size, and takes out the latency. */
Audio Run(double rate, Audio x, float strength, bool listen, unsigned seed = 1, double* removed = nullptr)
{
  SmackEngine engine;
  engine.Prepare(rate);
  const int frames = static_cast<int>(x[0].size()), latency = engine.Latency();
  for (auto& ch : x) ch.resize(frames + latency);
  std::mt19937 rng(seed);
  Audio y = x;
  for (int pos = 0; pos < frames + latency;)
  {
    const int n = std::min<int>(frames + latency - pos, 1 + rng() % 2048);
    double *in[2], *out[2];
    for (size_t c = 0; c < 2; c++) in[c] = x[std::min(c, x.size() - 1)].data() + pos, out[c] = y[std::min(c, y.size() - 1)].data() + pos;
    engine.Process(in, out, static_cast<int>(x.size()), n, strength, listen, [&](const SmackEngine::Hop& hop) {
      for (float g : hop.gain)
        if (removed) *removed = std::max(*removed, 1. - g);
    });
    pos += n;
  }
  for (auto& ch : y) ch.erase(ch.begin(), ch.begin() + latency);
  return y;
}

double MaxDifference(const Audio& a, const Audio& b)
{
  double d = 0.;
  for (size_t c = 0; c < a.size(); c++)
    for (size_t i = 0; i < a[c].size(); i++) d = std::isfinite(b[c][i]) ? std::max(d, std::abs(a[c][i] - b[c][i])) : std::numeric_limits<double>::infinity();
  return d;
}
} // namespace

int main()
{
  for (double rate : {22050., 44100., 48000., 88200., 96000., 192000.})
  {
    const Audio x = MakeInput(rate, 2);
    double removed = 0.;
    const Audio y = Run(rate, x, 1.75f, false, 1, &removed);
    Check(removed > 0.5, "clicks are found and reduced", rate, removed);

    double d = MaxDifference(x, Run(rate, x, 0.f, false));
    Check(d < 1e-6, "strength 0 only delays", rate, d);

    Audio sum = Run(rate, x, 1.75f, true);
    for (size_t c = 0; c < sum.size(); c++)
      for (size_t i = 0; i < sum[c].size(); i++) sum[c][i] += y[c][i];
    d = MaxDifference(x, sum);
    Check(d < 1e-6, "output and removed part add up to the input", rate, d);

    d = MaxDifference(y, Run(rate, x, 1.75f, false, 2));
    Check(d == 0., "block sizes do not matter", rate, d);

    const Audio mono{x[0]};
    d = MaxDifference(Run(rate, mono, 1.75f, false), {Run(rate, {x[0], x[0]}, 1.75f, false)[0]});
    Check(d < 1e-6, "mono and dual mono agree", rate, d);

    Audio broken = x;
    broken[0][1000] = std::numeric_limits<double>::quiet_NaN();
    broken[1][2000] = std::numeric_limits<double>::infinity();
    const Audio z = Run(rate, broken, 1.75f, false);
    Check(std::isfinite(MaxDifference(x, z)), "NaN and infinity in the input stay out of the output", rate, 0.);
  }
  printf(failures ? "%d failed\n" : "all passed\n", failures);
  return failures != 0;
}
