# Third-party software

Soliton is built with the components below. JUCE and clap-juce-extensions are not stored in
this repository: `scripts/bootstrap.sh` fetches them, and CLAP itself arrives with the latter.
The Inter font files are in `Assets/Fonts`.

| Component | Used for | Licence |
| --- | --- | --- |
| [JUCE](https://juce.com) 8.0.13 | plug-in formats, windows, drawing, audio file reading | AGPLv3 or the commercial JUCE licence (`JUCE/LICENSE.md`) |
| [clap-juce-extensions](https://github.com/free-audio/clap-juce-extensions) | the CLAP format | MIT |
| [CLAP](https://github.com/free-audio/clap) and clap-helpers | the CLAP format | MIT |
| [Inter](https://rsms.me/inter/) | interface typeface | SIL Open Font License 1.1 (`Assets/Fonts/Inter-LICENSE.txt`) |

JUCE in turn bundles third-party code that ends up in the binary, each part under its own
licence:

| Component | Used for | Licence |
| --- | --- | --- |
| VST 3 SDK 3.8 (Steinberg) | the VST3 format | MIT |
| AudioUnitSDK (Apple) | the Audio Unit format | Apache 2.0 |
| libFLAC (Xiph.Org) | reading FLAC samples | BSD |
| libogg, libvorbis (Xiph.Org) | reading Ogg Vorbis samples | BSD |
| zlib | compression of saved sessions | zlib |
| libpng | image decoding | zlib / libpng |
| libjpeg (Independent JPEG Group) | image decoding | IJG |
| HarfBuzz | text layout | "Old MIT" |
| SheenBidi | text layout | Apache 2.0 |

`cmake/Licences.cmake` reads the licence texts from the copies of these libraries that are
actually compiled and collects them into `Soliton Licences.txt`, which is built into the
plug-in; `•••` > Licences in the plug-in's window opens it. If you change the JUCE version,
check the configure output for a warning that a text was not found.

VST is a registered trademark of Steinberg Media Technologies GmbH. Audio Units and Logic Pro
are trademarks of Apple Inc. Other product names in the documentation belong to their owners
and are mentioned only to say which hosts the plug-in works with.

Everything that makes sound in Soliton (the engine, the wavetables, the built-in samples and
the factory presets) is original to this project. No third-party audio is included.
