#define PLUG_NAME "DeSmack"
#define PLUG_MFR "WhyNotYT"
#define PLUG_VERSION_HEX 0x00010000
#define PLUG_VERSION_STR "1.0.0"
#define PLUG_UNIQUE_ID 'DeSm'
#define PLUG_MFR_ID 'WNYT'
#define PLUG_URL_STR "https://github.com/WhyNotYT/DeSmack"
#define PLUG_EMAIL_STR ""
#define PLUG_COPYRIGHT_STR "Copyright 2026 WhyNotYT"
#define PLUG_CLASS_NAME DeSmack

#define BUNDLE_NAME "DeSmack"
#define BUNDLE_MFR "WhyNotYT"
#define BUNDLE_DOMAIN "com"

#define SHARED_RESOURCES_SUBPATH "DeSmack"

#define PLUG_CHANNEL_IO "1-1 2-2"

#define PLUG_LATENCY 1536 // 44.1 kHz; OnReset() reports the real value for the session rate
#define PLUG_TYPE 0
#define PLUG_DOES_MIDI_IN 0
#define PLUG_DOES_MIDI_OUT 0
#define PLUG_DOES_MPE 0
#define PLUG_DOES_STATE_CHUNKS 0
#define PLUG_HAS_UI 1
#define PLUG_WIDTH 720
#define PLUG_HEIGHT 280
#define PLUG_FPS 60
#define PLUG_SHARED_RESOURCES 0
#define PLUG_HOST_RESIZE 1
#define PLUG_MIN_WIDTH 540
#define PLUG_MIN_HEIGHT 210
#define PLUG_MAX_WIDTH 2160
#define PLUG_MAX_HEIGHT 840

#define VST3_SUBCATEGORY "Fx|Restoration"
#define CLAP_DESCRIPTION "Removes lip smacks and mouth clicks from voice recordings"
#define CLAP_FEATURES CLAP_PLUGIN_FEATURE_AUDIO_EFFECT, CLAP_PLUGIN_FEATURE_RESTORATION, CLAP_PLUGIN_FEATURE_MONO, CLAP_PLUGIN_FEATURE_STEREO
