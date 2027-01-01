#!/usr/bin/env bash
# Downloads iPlug2 and the plugin SDKs, at fixed versions, into deps/.
set -euo pipefail
cd "$(dirname "$0")"

iplug2=04619fa22e87946e4a01a95dff5b0c7fb4d91f2b
vst3=v3.8.1_build_84
clap=1.2.9
clap_helpers=fd5abecb9f79f7051f4397725baddd2fe7d57b7b # later ones need a newer CLAP than any release
lv2=3c57dae600a5ad8d05acd53ee3490f7d91cb7be6

# repository, version, folder
get() {
  mkdir -p "$3"
  curl -sSfL "https://github.com/$1/archive/$2.tar.gz" | tar xz --strip-components=1 -C "$3"
}

rm -rf deps
get iPlug2/iPlug2 $iplug2 deps/iPlug2
sdks=deps/iPlug2/Dependencies/IPlug
get steinbergmedia/vst3_base $vst3 $sdks/VST3_SDK/base &
get steinbergmedia/vst3_pluginterfaces $vst3 $sdks/VST3_SDK/pluginterfaces &
get steinbergmedia/vst3_public_sdk $vst3 $sdks/VST3_SDK/public.sdk &
get free-audio/clap $clap $sdks/CLAP_SDK &
get free-audio/clap-helpers $clap_helpers $sdks/CLAP_HELPERS &
get lv2/lv2 $lv2 deps/lv2 &
for job in $(jobs -p); do wait "$job"; done
touch deps/ready
