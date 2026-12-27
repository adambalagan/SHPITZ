# SHPITZ

A multiband transient shaper (VST3, plus AU on Mac). Its window follows CHAKALAKA.

Every push builds and tests the Mac and Windows versions. Open the **Actions** tab, pick the latest run and download **SHPITZ-Mac** or **SHPITZ-Windows** at the bottom. Then follow INSTALL.txt inside.

- `Source/Spec.h`: settings, patches and colors
- `Source/Engine.h`: the sound
- `Source/Editor.cpp`: the window
- `Tests/test.cpp`: automatic checks
- `Web/`: the browser test page. `sh Web/make.sh out` builds it

Built with [JUCE](https://juce.com), which has its own licence terms if you share or sell the plugin.
