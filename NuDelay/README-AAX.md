# NuDelay — AAX (Pro Tools native) build notes

NuDelay carries its AAX target **from its first build** (Dec 10, 2026),
per Sonny's strengthened AAX-every-build rule — every build of every
plugin ships its tree with VST3 + Standalone + AAX targets together, so
nothing is ever retrofitted later. The pattern mirrors Victor's Dec 8
NuVox/NuMic AAX trees. The AAX target is a **format addition only**: no
DSP or editor source is involved — the same `Source/` builds all three
formats.

## What is in the tree

- `CMakeLists.txt`: option `-DNUDELAY_BUILD_AAX=ON`. When on, AAX is
  appended to the format list and the build calls
  `juce_set_aax_sdk_path(...)` so JUCE uses the **real** Avid AAX SDK
  instead of the headers-only stub bundled inside JUCE. SDK location
  comes from the `AAX_SDK_PATH` cache variable or environment
  variable; configure fails loudly if AAX is on but no SDK path is
  given. Also set: `AAX_CATEGORY "AAX_ePlugInCategory_Delay"` (one-line
  change if Sonny/Marcus prefer a different Pro Tools category bin).
- `build-windows-aax.ps1`: Windows build script (VST3 + Standalone +
  AAX).
- `.github/workflows/build-windows-aax.yml` (repo root): manual GitHub
  Actions workflow; fetches the SDK from the private SDK repo at build
  time using this repo's `AAX_SDK_TOKEN` secret. **Note:** the token
  exists today only in the NuVox and NuMic repos — this repo still
  needs it added before that workflow can run.
- `.gitignore` (repo root): hard-blocks any SDK folder from being
  committed.

## The SDK is confidential

The Avid AAX SDK is licensed to Christopher McKinney / NuWorld Inc.
under the Avid developer agreement. **Never commit it to this repo,
never upload it anywhere public.** It lives in the private repo
`nuworldinc/aax-sdk-private` as a release asset and reaches the
Windows runner only through the read-only `AAX_SDK_TOKEN` secret.

## Build (Windows, VS 2022)

```powershell
.\build-windows-aax.ps1 -AaxSdkPath C:\SDKs\aax-sdk-2-10-0
# -> build-windows\NuDelay_artefacts\Release\AAX\NuDelay.aaxplugin (UNSIGNED)
```

JUCE compiles the AAX Library from the SDK's own sources
(`Libs/AAXLibrary/source/*.cpp`, `#include`d by JUCE's AAX client), so
no prebuilt AAX `.lib` is needed — the SDK's empty `Libs\Release` /
`Libs\x86_64` placeholder folders are expected and harmless on this
route.

## After the build

- **Unsigned** `.aaxplugin` loads **only in Pro Tools Developer**
  (free; license request via Avid).
- For Sonny's regular Pro Tools the plug-in must be **PACE-signed**
  (Eden tools, free through Avid, issued to NuWorld Inc. as
  publisher). Signing waits on Avid's developer approval + a physical
  iLok 2+ — it is NOT part of this build pass.
