#pragma once

/** LV2 for iPlug2, which has no wrapper of its own. Stands in for IPlug_include_in_plug_hdr.h.
 *
 * The editor runs on the DSP instance through instance-access, as in the other formats, so there is one object and
 * nothing to serialise between the two. Hosts that cannot offer that show their own controls instead.
 * Ports: audio in, audio out, one control input per parameter in order, then the latency output. */

#include "IPlugPlatform.h"
#include "config.h"

#include "IPlugAPIBase.h"
#include "IPlugProcessor.h"

#include <lv2/core/lv2.h>
#include <lv2/ui/ui.h>

#include <atomic>
#include <limits>
#include <vector>

#ifdef OS_WIN
  #define EXPORT __declspec(dllexport)
#else
  #define EXPORT __attribute__((visibility("default")))
#endif
#define BUNDLE_ID ""
#define APP_GROUP_ID ""

BEGIN_IPLUG_NAMESPACE

struct InstanceInfo
{
  double mSampleRate;
  int mNumChannels;
};

class IPlugLV2 : public IPlugAPIBase, public IPlugProcessor
{
public:
  IPlugLV2(const InstanceInfo& info, const Config& config);

  // plugin
  void ConnectPort(uint32_t port, void* data);
  void Activate();
  void Run(uint32_t nFrames);

  // editor
  bool OpenEditor(LV2UI_Write_Function write, LV2UI_Controller controller, LV2UI_Widget* widget, const LV2_Feature* const* features);
  void CloseEditor();
  /** @return false once the window is gone */
  bool IdleEditor();

protected:
  /** How a parameter travels through its port, for ports that mean something else than the parameter. */
  virtual double PortToParam(int paramIdx, float value) const { return value; }
  virtual float ParamToPort(int paramIdx, double value) const { return static_cast<float>(value); }

private:
  static constexpr int kMaxBlock = 1024; // longer host blocks are split

  // IPlugAPIBase
  void BeginInformHostOfParamChange(int paramIdx) override { mTouched++; }
  void EndInformHostOfParamChange(int paramIdx) override { mTouched--; }
  void InformHostOfParamChange(int paramIdx, double normalizedValue) override;
  bool EditorResize(int width, int height) override;
  // IPlugProcessor
  bool SendMidiMsg(const IMidiMsg& msg) override { return false; }

  int FirstControlPort() const { return 2 * mNumChannels; }

  const int mNumChannels;
  std::vector<float*> mAudio;           // inputs, then outputs
  std::vector<const float*> mControls;
  std::vector<float> mLastControls;     // what the host sent last, so that only its changes are taken over
  float* mLatencyPort = nullptr;

  LV2UI_Write_Function mWrite = nullptr;
  LV2UI_Controller mController = nullptr;
  const LV2UI_Resize* mHostResize = nullptr;
  std::vector<double> mShown;           // parameter values the editor displays
  int mTouched = 0;                     // controls being dragged
};

using Plugin = IPlugLV2;
IPlugLV2* MakePlug(const InstanceInfo& info);

END_IPLUG_NAMESPACE

#include "IGraphics_include_in_plug_hdr.h"
