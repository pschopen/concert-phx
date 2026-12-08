# Third party notices

Concert-PHX is licensed under the GNU General Public License v3.0 or later (see `LICENSE`).
It is built with the following projects.

## Licensing of the distributed binaries

The plugins and the standalone application are linked against the **JUCE framework**, which Concert-PHX uses under
the **GNU Affero General Public License v3 (AGPLv3)**. GPLv3 section 13 allows combining GPLv3 code with AGPLv3
code; the released binaries are therefore distributed under the terms of the AGPLv3. The complete corresponding
source code is this repository together with JUCE 8.0.15, the exact release that `CMakeLists.txt` fetches
(tag `8.0.15` of <https://github.com/juce-framework/JUCE>).

## Components

| Component | Used for | License | Source |
| --- | --- | --- | --- |
| JUCE 8.0.15 | plugin framework, GUI, audio I/O | AGPLv3 (or commercial) | <https://github.com/juce-framework/JUCE> |
| VST3 SDK (bundled with JUCE) | VST3 plugin format | MIT | <https://github.com/steinbergmedia/vst3sdk> |
| LV2, lilv, serd, sord, sratom, zix (bundled with JUCE, Linux builds) | LV2 plugin format | ISC | <https://lv2plug.in> |

The license texts of the components are found in their source files and repositories.

## Trademarks

VST is a trademark of Steinberg Media Technologies GmbH. Audio Units is a trademark of Apple Inc. PhoenixVerb is a
trademark of its owner; Concert-PHX is not affiliated with or endorsed by iZotope or Exponential Audio.
