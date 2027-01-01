#include "DeSmack.h"
#ifdef LV2_API
  #include "lv2/IPlugLV2_src.h"
#else
  #include "IPlug_include_in_plug_src.h"
#endif
#include "IControls.h"
#include "Controls.h"
#include "resources.h"

#if defined __SSE__ || defined _M_X64
  #include <immintrin.h>
/** Flushes denormals to zero while the engine runs, then restores the host's setting. */
struct ScopedFlushDenormals
{
  const unsigned int saved = _mm_getcsr();
  ScopedFlushDenormals() { _mm_setcsr(saved | 0x8040); }
  ~ScopedFlushDenormals() { _mm_setcsr(saved); }
};
#else
struct ScopedFlushDenormals { ScopedFlushDenormals() {} };
#endif

DeSmack::DeSmack(const InstanceInfo& info)
: iplug::Plugin(info, MakeConfig(kNumParams, 1))
{
  GetParam(kStrength)->InitDouble("Strength", 50., 0., 100., 0.1, "%");
  GetParam(kListen)->InitBool("Smacks only", false);
  GetParam(kBypass)->InitBool("Bypass", false);

  mMakeGraphicsFunc = [&]() {
    return MakeGraphics(*this, PLUG_WIDTH, PLUG_HEIGHT, PLUG_FPS, GetScaleForScreen(PLUG_WIDTH, PLUG_HEIGHT));
  };

  mLayoutFunc = [&](IGraphics* g) {
    // on Linux this only selects scaling: the host window is the resize handle
    g->AttachCornerResizer(EUIResizerMode::Scale, false, theme::kTrack, theme::kDim, theme::kInk);
    g->AttachPanelBackground(theme::kBackground);
    g->EnableMouseOver(true);
    g->LoadFont("Roboto-Regular", const_cast<unsigned char*>(Roboto_Regular_ttf), sizeof(Roboto_Regular_ttf));

    constexpr float kSide = 148.f, kButton = 66.f;
    const IRECT all = g->GetBounds().GetPadded(-16.f);
    IRECT side = all.GetFromLeft(kSide);
    const ISVG logo = g->LoadSVG("logo", logo_svg, sizeof(logo_svg));
    g->AttachControl(new ISVGControl(side.ReduceFromTop(22.f).GetMidHPadded(logo.W() * 0.5f), logo));
    const IRECT buttons = side.ReduceFromBottom(58.f);
    g->AttachControl(new StrengthKnob(side.GetFromTop(144.f).GetVShifted(6.f).GetMidHPadded(72.f), kStrength, kBypass, mHistory));
    g->AttachControl(new IconButton(buttons.GetFromLeft(kButton), kListen, theme::kSmack, icons::Headphones, "Smacks only"));
    g->AttachControl(new IconButton(buttons.GetFromRight(kButton), kBypass, theme::kInk, icons::Power, "Bypass"));
    g->AttachControl(new SmackView(all.GetReducedFromLeft(kSide + 16.f), mHistory, kListen, kBypass));
  };
}

void DeSmack::OnReset()
{
  // hosts may call this from the audio thread when only processing restarts, so allocate only for a new rate
  if (GetSampleRate() != mPreparedRate)
  {
    mPreparedRate = GetSampleRate();
    mEngine.Prepare(mPreparedRate);
  }
  else
    mEngine.Reset();
  SetLatency(mEngine.Latency());
  SetTailSize(mEngine.Latency() + GetBlockSize()); // CLAP hosts stop processing on the last block, so that one has to be silent already
}

void DeSmack::ProcessBlock(sample** inputs, sample** outputs, int nFrames)
{
  const int nChans = std::min(NInChansConnected(), NOutChansConnected());
  for (int c = nChans; c < NOutChansConnected(); c++) std::fill_n(outputs[c], nFrames, 0.);
  if (nChans < 1 || mPreparedRate == 0.) return;

  // with the transport stopped and nothing coming in, leave the last picture standing
  bool show = GetTransportIsRunning();
  for (int c = 0; c < nChans && !show; c++)
    for (int s = 0; s < nFrames && !show; s++) show = std::abs(inputs[c][s]) > 1e-5;

  // Bypassed, the engine keeps running with an open mask: the latency stays the same, switching fades over a few hops,
  // and the picture still shows the smacks it would have taken out.
  const bool bypass = GetParam(kBypass)->Bool();
  const float strength = bypass ? 0.f : static_cast<float>(GetParam(kStrength)->GetNormalized()) * SmackEngine::kMaxStrength;
  const ScopedFlushDenormals ftz;
  mEngine.Process(inputs, outputs, nChans, nFrames, strength, GetParam(kListen)->Bool() && !bypass, [&](const SmackEngine::Hop& hop) {
    if (show) mHops.Push(PackedHop::From(hop));
  });
}

void DeSmack::OnIdle()
{
  PackedHop hop;
  while (mHops.Pop(hop)) mHistory.Add(hop);
}

bool DeSmack::ConstrainEditorResize(int& w, int& h) const
{
  const int w0 = w, h0 = h;
  IEditorDelegate::ConstrainEditorResize(w, h);
  w = std::min(w, h * PLUG_WIDTH / PLUG_HEIGHT);
  h = w * PLUG_HEIGHT / PLUG_WIDTH;
  return w == w0 && h == h0;
}

#ifndef OS_LINUX
void DeSmack::OnParentWindowResize(int width, int height)
{
  // iPlug2 only scales with the window on Linux; elsewhere it would add empty space around the controls
  if (auto* g = GetUI())
  {
    const float dpi = g->GetPlatformWindowScale();
    g->Resize(PLUG_WIDTH, PLUG_HEIGHT, std::min(width / dpi / PLUG_WIDTH, height / dpi / PLUG_HEIGHT), false);
  }
}
#endif

#if defined VST3_API
Steinberg::tresult PLUGIN_API DeSmack::initialize(Steinberg::FUnknown* context)
{
  using namespace Steinberg::Vst;
  const Steinberg::tresult result = IPlugVST3::initialize(context);
  if (result != Steinberg::kResultOk || !mBypassParameter) return result;

  // replace the bypass iPlug2 adds with ours; the container cannot take a single parameter out without losing the others
  std::vector<Steinberg::IPtr<Parameter>> ours;
  for (int i = 0; i < parameters.getParameterCount(); i++)
    if (Parameter* p = parameters.getParameterByIndex(i); p != mBypassParameter) ours.emplace_back(p);
  mBypassParameter = nullptr;
  parameters.removeAll();
  for (auto& p : ours)
  {
    if (p->getInfo().id == kBypass) p->getInfo().flags |= ParameterInfo::kIsBypass;
    p->addRef(); // the container takes over a reference
    parameters.addParameter(p);
  }
  return result;
}
#elif defined CLAP_API
bool DeSmack::paramsInfo(uint32_t idx, clap_param_info* info) const noexcept
{
  if (idx >= kNumParams) return false;
  const IParam* p = GetParam(idx);
  const bool stepped = p->Type() == IParam::kTypeBool; // iPlug2 sends these as they are, and the rest as 0..1
  *info = {};
  info->id = idx;
  info->flags = CLAP_PARAM_IS_AUTOMATABLE | (stepped ? CLAP_PARAM_IS_STEPPED : 0) | (idx == kBypass ? CLAP_PARAM_IS_BYPASS : 0);
  snprintf(info->name, sizeof(info->name), "%s", p->GetName());
  info->min_value = 0.;
  info->max_value = 1.;
  info->default_value = p->GetDefault(!stepped);
  return true;
}
#endif
