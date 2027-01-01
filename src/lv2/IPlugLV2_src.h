#pragma once

/** Stands in for IPlug_include_in_plug_src.h in LV2 builds. Include it once, in the plugin's main source. */

#ifdef OS_WIN
HINSTANCE gHINSTANCE = 0;

extern "C" BOOL WINAPI DllMain(HINSTANCE module, DWORD, LPVOID)
{
  gHINSTANCE = module;
  return true;
}

float GetScaleForHWND(HWND window)
{
  static const auto getDpi = reinterpret_cast<UINT(WINAPI*)(HWND)>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow"));
  return getDpi ? static_cast<float>(getDpi(window)) / USER_DEFAULT_SCREEN_DPI : 1.f;
}
#endif

BEGIN_IPLUG_NAMESPACE

IPlugLV2* MakePlug(const InstanceInfo& info) { return new PLUG_CLASS_NAME(info); }

static Config MakeConfig(int nParams, int nPresets)
{
  return Config(nParams, nPresets, PLUG_CHANNEL_IO, PLUG_NAME, PLUG_NAME, PLUG_MFR, PLUG_VERSION_HEX, PLUG_UNIQUE_ID, PLUG_MFR_ID, PLUG_LATENCY,
                PLUG_DOES_MIDI_IN, PLUG_DOES_MIDI_OUT, PLUG_DOES_MPE, PLUG_DOES_STATE_CHUNKS, PLUG_TYPE, PLUG_HAS_UI, PLUG_WIDTH, PLUG_HEIGHT,
                PLUG_HOST_RESIZE, PLUG_MIN_WIDTH, PLUG_MAX_WIDTH, PLUG_MIN_HEIGHT, PLUG_MAX_HEIGHT, BUNDLE_ID, APP_GROUP_ID);
}

END_IPLUG_NAMESPACE

#include "IGraphics_include_in_plug_src.h"
