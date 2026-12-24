# DayCycleCalibrator (ASA)

An [AsaApi](https://github.com/bushome/AsaApi) plugin for ARK: Survival Ascended servers. It measures how long day
and night really last and works out the speed settings for the lengths you want. The other version lives in
`..\ASE`.

## How to use it

1. Set the hours you want in `config.json` and install the plugin.
2. Let the server run through one full in-game day, with its usual load.
3. Run `DayCycleCalibrator.Calibrate` (RCON, or the in-game console as an admin). For example:

   ```
   DayCycleCalibrator: measured 97% of a day; daylight (05:15 to 20:24) 4.03 h, night 1.82 h; wanted 4.00 and 2.00.
   Set DayTimeSpeedScale=0.805470 and NightTimeSpeedScale=0.789180, keep DayCycleSpeedScale=0.371267.
   Clock at each real hour of the wanted cycle: 00:00 04:26 08:20 12:07 15:54 19:42
   ```

4. Put the two values in that map's `GameUserSettings.ini` under `[ServerSettings]` and restart.
5. Run it once more after another full day to check. A big first correction may need a second pass.

Every map needs its own values.

- **`provisional`** means less than 90% of the day was measured. The gaps are filled with the average for
  that half of the day.
- **Scheduled `SetTimeOfDay` commands** are left out of the measurement. If they skip the clock forward, the
  skipped part is never seen, so coverage may stop short of 100%.
- **The list of clock times** is for keeping several maps in step with `SetTimeOfDay`: the time to set at each
  real hour, starting from midnight. It appears when the cycle is a whole number of hours that divides 24.
- Measuring starts over after a restart, or when the speed settings change.
- Maps with a fixed or unusual day cycle can't be calibrated this way.

## Build

**Shared API checkout (optional):** the project builds against `extern\AsaApi` by default. To use one shared
checkout instead, set the MSBuild property `AsaApiDir` to that folder, for example in a `Directory.Build.props`
above the repo.

Visual Studio 2026 with "Desktop development with C++" (v145 toolset). Run
`git submodule update --init --recursive`, build `AsaApi.sln`
(**Release / x64**) so `out_lib\AsaApi.lib` exists,
then build `DayCycleCalibrator.sln` (**Release / x64**). The result is `out\DayCycleCalibrator\`.

## Install

**VC++ runtime:** built with the v145 toolset and `_DISABLE_CONSTEXPR_MUTEX_CONSTRUCTOR`, so it also runs with an
older Visual C++ runtime. If the server reports a missing `msvcp140.dll` entry point, update the runtime DLLs in
`ShooterGame\Binaries\Win64` (see [ASABinaries](https://github.com/bushome/ASABinaries)).

Copy `out\DayCycleCalibrator` to `ShooterGame\Binaries\Win64\ArkApi\Plugins\` and start the server. To update a
running server, drop in `DayCycleCalibrator.dll.arkapi`.

## config.json

Comments are allowed. `config.commented.json` holds the same values with an explanation of each.

| Setting | Default | Meaning |
|---|---|---|
| `DaylightHours` | `4.0` | Real hours of daylight you want. |
| `NightHours` | `2.0` | Real hours of night you want. |
| `DaylightStart`, `DaylightEnd` | `auto` | In-game times daylight starts and ends. `auto` uses the map's own. |

## Commands

| Command | What it does |
|---|---|
| `DayCycleCalibrator.Calibrate` | Shows the measured lengths and the settings to use. Also written to the log. |
| `DayCycleCalibrator.Reload` | Reloads the config. If it has a mistake, the old settings stay. |

## Tests

`tests\logic_tests.cpp` tests `src\CycleLogic.h` without the game; the build line is at the top of the file.
