#include "IPlugLV2.h"

#include <lv2/instance-access/instance-access.h>

#include <algorithm>
#include <cstring>

using namespace iplug;

IPlugLV2::IPlugLV2(const InstanceInfo& info, const Config& config)
: IPlugAPIBase(config, kAPICLAP) // the enum has no LV2, and nothing depends on it
, IPlugProcessor(config, kAPICLAP)
, mNumChannels(info.mNumChannels)
, mAudio(2 * info.mNumChannels, nullptr)
, mControls(config.nParams, nullptr)
, mLastControls(config.nParams, std::numeric_limits<float>::quiet_NaN())
, mShown(config.nParams, 0.)
{
  SetSampleRate(info.mSampleRate);
  SetBlockSize(kMaxBlock);
  SetChannelConnections(ERoute::kInput, 0, MaxNChannels(ERoute::kInput), false);
  SetChannelConnections(ERoute::kOutput, 0, MaxNChannels(ERoute::kOutput), false);
  SetChannelConnections(ERoute::kInput, 0, mNumChannels, true);
  SetChannelConnections(ERoute::kOutput, 0, mNumChannels, true);
}

void IPlugLV2::ConnectPort(uint32_t port, void* data)
{
  const int control = static_cast<int>(port) - FirstControlPort();
  if (control < 0)
    mAudio[port] = static_cast<float*>(data);
  else if (control < NParams())
    mControls[control] = static_cast<const float*>(data);
  else if (control == NParams())
    mLatencyPort = static_cast<float*>(data);
}

void IPlugLV2::Activate()
{
  OnParamReset(kReset);
  OnActivate(true);
  OnReset();
}

void IPlugLV2::Run(uint32_t nFrames)
{
  for (int i = 0; i < NParams(); i++)
  {
    if (!mControls[i] || *mControls[i] == mLastControls[i]) continue;
    mLastControls[i] = *mControls[i];
    GetParam(i)->Set(PortToParam(i, mLastControls[i]));
    OnParamChange(i, kHost);
  }
  if (mLatencyPort) *mLatencyPort = static_cast<float>(GetLatency());

  for (uint32_t done = 0; done < nFrames;)
  {
    const int n = static_cast<int>(std::min<uint32_t>(nFrames - done, kMaxBlock));
    float* in[2] = {};
    float* out[2] = {};
    for (int c = 0; c < mNumChannels; c++)
    {
      in[c] = mAudio[c] + done;
      out[c] = mAudio[mNumChannels + c] + done;
    }
    AttachBuffers(ERoute::kInput, 0, mNumChannels, in, n);
    AttachBuffers(ERoute::kOutput, 0, mNumChannels, out, n);
    ProcessBuffers(0.f, n);
    done += n;
  }
}

void IPlugLV2::InformHostOfParamChange(int paramIdx, double normalizedValue)
{
  mShown[paramIdx] = GetParam(paramIdx)->Value();
  if (!mWrite) return;
  const float value = ParamToPort(paramIdx, GetParam(paramIdx)->FromNormalized(normalizedValue));
  mWrite(mController, static_cast<uint32_t>(FirstControlPort() + paramIdx), sizeof(float), 0, &value);
}

bool IPlugLV2::EditorResize(int width, int height)
{
  SetEditorSize(width, height);
  if (mHostResize) mHostResize->ui_resize(mHostResize->handle, width, height);
  return true;
}

bool IPlugLV2::OpenEditor(LV2UI_Write_Function write, LV2UI_Controller controller, LV2UI_Widget* widget, const LV2_Feature* const* features)
{
  void* parent = nullptr;
  mHostResize = nullptr;
  for (; features && *features; features++)
  {
    if (!strcmp((*features)->URI, LV2_UI__parent)) parent = (*features)->data;
    if (!strcmp((*features)->URI, LV2_UI__resize)) mHostResize = static_cast<const LV2UI_Resize*>((*features)->data);
  }
  if (!parent || GetUI()) return false;

#ifdef OS_LINUX
  // the host calls IdleEditor() on its UI thread, so keep iPlug2 from starting a timer thread of its own
  if (!PrepareGraphics()) return false;
  static_cast<igraphics::IGraphicsLinux*>(GetUI())->SetHostDriven(true);
#endif
  *widget = static_cast<LV2UI_Widget>(OpenWindow(parent));
  if (!*widget) return false;

  mWrite = write;
  mController = controller;
  mTouched = 0;
  for (int i = 0; i < NParams(); i++) mShown[i] = GetParam(i)->Value();
  if (mHostResize) mHostResize->ui_resize(mHostResize->handle, GetEditorWidth(), GetEditorHeight());
  return true;
}

void IPlugLV2::CloseEditor()
{
  CloseWindow();
  mWrite = nullptr;
  mHostResize = nullptr;
}

bool IPlugLV2::IdleEditor()
{
  if (!GetUI()) return false;
  OnIdle();
  for (int i = 0; i < NParams() && !mTouched; i++)
  {
    const double value = GetParam(i)->Value();
    if (value == mShown[i]) continue;
    mShown[i] = value;
    SendParameterValueFromDelegate(i, GetParam(i)->GetNormalized(), true);
  }
#ifdef OS_LINUX
  static_cast<igraphics::IGraphicsLinux*>(GetUI())->OnDisplayTimer();
  return !CloseWindowIfRequested();
#else
  return true;
#endif
}

namespace
{
IPlugLV2* Plug(void* handle) { return static_cast<IPlugLV2*>(handle); }

LV2_Handle Instantiate(const LV2_Descriptor* descriptor, double sampleRate, const char*, const LV2_Feature* const*);

const LV2_Descriptor kPlugins[] = {
  {LV2_URI "#stereo", Instantiate,
   [](LV2_Handle h, uint32_t port, void* data) { Plug(h)->ConnectPort(port, data); },
   [](LV2_Handle h) { Plug(h)->Activate(); },
   [](LV2_Handle h, uint32_t n) { Plug(h)->Run(n); },
   nullptr,
   [](LV2_Handle h) { delete Plug(h); },
   [](const char*) -> const void* { return nullptr; }},
  {LV2_URI "#mono", Instantiate, kPlugins[0].connect_port, kPlugins[0].activate, kPlugins[0].run, nullptr, kPlugins[0].cleanup, kPlugins[0].extension_data},
};

LV2_Handle Instantiate(const LV2_Descriptor* descriptor, double sampleRate, const char*, const LV2_Feature* const*)
{
  return MakePlug({sampleRate, descriptor == &kPlugins[1] ? 1 : 2});
}

const void* EditorExtension(const char* uri)
{
  static const LV2UI_Idle_Interface idle = {[](LV2UI_Handle h) { return Plug(h)->IdleEditor() ? 0 : 1; }};
  static const LV2UI_Resize resize = {nullptr, [](LV2UI_Feature_Handle h, int width, int height) {
    Plug(h)->OnParentWindowResize(width, height);
    return 0;
  }};
  if (!strcmp(uri, LV2_UI__idleInterface)) return &idle;
  if (!strcmp(uri, LV2_UI__resize)) return &resize;
  return nullptr;
}

const LV2UI_Descriptor kEditor = {
  LV2_URI "#ui",
  [](const LV2UI_Descriptor*, const char*, const char*, LV2UI_Write_Function write, LV2UI_Controller controller, LV2UI_Widget* widget,
     const LV2_Feature* const* features) -> LV2UI_Handle {
    for (auto* f = features; f && *f; f++)
      if (!strcmp((*f)->URI, LV2_INSTANCE_ACCESS_URI) && (*f)->data)
        return Plug((*f)->data)->OpenEditor(write, controller, widget, features) ? (*f)->data : nullptr;
    return nullptr;
  },
  [](LV2UI_Handle h) { Plug(h)->CloseEditor(); },
  nullptr, // the ports are read on the audio side
  EditorExtension};
} // namespace

extern "C" {
LV2_SYMBOL_EXPORT const LV2_Descriptor* lv2_descriptor(uint32_t index) { return index < 2 ? &kPlugins[index] : nullptr; }
LV2_SYMBOL_EXPORT const LV2UI_Descriptor* lv2ui_descriptor(uint32_t index) { return index == 0 ? &kEditor : nullptr; }
}
