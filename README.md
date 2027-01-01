![DeSmack](docs/banner.svg)

DeSmack is an audio plugin that removes lip smacks and mouth clicks from voice recordings. A small neural network finds them and takes out only the part of the spectrum they occupy, so it also works on smacks that overlap with speech.

![The plugin removing smacks from speech](docs/screenshot.png)

## Install

Download the zip for your system from [Releases](../../releases). It contains the plugin as VST3, LV2 and CLAP, for 64-bit Linux and Windows. Copy the format your DAW uses to its folder, then rescan plugins:

|                | Linux     | Windows                              |
| -------------- | --------- | ------------------------------------ |
| `DeSmack.vst3` | `~/.vst3` | `C:\Program Files\Common Files\VST3` |
| `DeSmack.lv2`  | `~/.lv2`  | `C:\Program Files\Common Files\LV2`  |
| `DeSmack.clap` | `~/.clap` | `C:\Program Files\Common Files\CLAP` |

The Linux version needs glibc 2.34, so Ubuntu 22.04 or newer, or similar.

### The model

The network is small: 108,000 weights, two convolutions and a recurrent layer, which take a few percent of one CPU core. 

It learned from 21 hours of speech by about 275 people, in English, Cantonese, Spanish and isiXhosa. About 14,000 real smacks were found in the pauses of those recordings, and mixed back into clean speech at different volumes, so the network saw both the damaged and the clean version of the same sentence.

On voices and microphones it never heard, at the default strength, it removes 81% of the smacks between words and clearly reduces 69% (nice) of those over speech. It also softens a moment of speech about 24 times per minute. The smacks in this test were labelled automatically, so take the numbers as an estimate.

The training code, data and weights are not part of this repository. The network comes as a prebuilt library in [model](model), with a [small C interface](model/desmack_model.h).

Speech for training came from:

|                                                                                                                                                                        |              |
| ---------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ------------ |
| [SpiCE](https://spice-corpus.readthedocs.io), Khia A. Johnson et al.                                                                                                   | CC BY 4.0    |
| [VCTK](https://doi.org/10.7488/ds/2645), CSTR, University of Edinburgh                                                                                                 | CC BY 4.0    |
| [PTDB-TUG](https://www.spsc.tugraz.at/databases-and-tools/ptdb-tug-pitch-tracking-database-from-graz-university-of-technology.html), Graz University of Technology     | ODbL 1.0     |
| OpenSLR [32](https://www.openslr.org/32), [70](https://www.openslr.org/70), [71](https://www.openslr.org/71) and [83](https://www.openslr.org/83), Google and partners | CC BY-SA 4.0 |

## Build

On Linux with [podman](https://podman.io). Both systems are built in containers, and the first run downloads the SDKs.

    ./build.sh          # Linux, in dist/linux
    ./build.sh windows  # Windows, in dist/windows
    ./build.sh test     # the engine tests
    ./build.sh release  # both, with a zip of each in dist

|                                   |                                             |
| --------------------------------- | ------------------------------------------- |
| `src/SmackEngine.h`               | the signal processing, without dependencies |
| `src/DeSmack.cpp`                 | the plugin: parameters, bypass, layout      |
| `src/Controls.h`, `src/History.h` | the interface                               |
| `src/lv2`                         | an LV2 wrapper for iPlug2, which has none   |
| `model`                           | the prebuilt network                        |

The interface and the other plugin formats come from [iPlug2](https://github.com/iPlug2/iPlug2).

## License

The plugin is under the [MIT License](LICENSE). The prebuilt model is not open source: you can use and redistribute it with DeSmack and with modified versions of it, but not take it apart or use it elsewhere. See its [license](model/LICENSE).

VST is a registered trademark of Steinberg Media Technologies GmbH.
