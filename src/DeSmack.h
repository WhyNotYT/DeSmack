#pragma once

#ifdef LV2_API
  #include "lv2/IPlugLV2.h"
#else
  #include "IPlug_include_in_plug_hdr.h"
#endif
#ifdef CLAP_API
  #include <clap/entry.h>
  #ifdef __MINGW32__ // refuses to export the constant entry point unless its definition says extern again
    #undef CLAP_EXPORT
    #define CLAP_EXPORT extern __declspec(dllexport)
  #endif
#endif
#include "History.h"
#include "SmackEngine.h"

enum EParams
{
  kStrength = 0,
  kListen,
  kBypass,
  kNumParams
};

using namespace iplug;
using namespace igraphics;

class DeSmack final : public Plugin
{
public:
  DeSmack(const InstanceInfo& info);

  void ProcessBlock(sample** inputs, sample** outputs, int nFrames) override;
  void OnReset() override;
  void OnIdle() override;

  bool ConstrainEditorResize(int& w, int& h) const override;
#ifndef OS_LINUX
  void OnParentWindowResize(int width, int height) override;
#endif

  // The bypass button is the host's own bypass in every format, so the two never disagree.
#if defined VST3_API
  Steinberg::tresult PLUGIN_API initialize(Steinberg::FUnknown* context) override;
#elif defined CLAP_API
  bool paramsInfo(uint32_t idx, clap_param_info* info) const noexcept override;
#elif defined LV2_API
  double PortToParam(int idx, float value) const override { return idx == kBypass ? value <= 0.f : value; } // the port is lv2:enabled
  float ParamToPort(int idx, double value) const override { return static_cast<float>(idx == kBypass ? value < 0.5 : value); }
#endif

private:
  SmackEngine mEngine;
  double mPreparedRate = 0.;
  IPlugQueue<PackedHop> mHops{1024}; // ~3 s; the audio thread drops hops when it is full
  History mHistory;
};
