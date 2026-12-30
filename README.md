```
______              _____            _      _____       _ _ _               _
|  _  \            /  __ \          | |    /  __ \     | (_) |             | |
| | | |__ _ _   _  | /  \/_   _  ___| | ___| /  \/ __ _| |_| |__  _ __ __ _| |_ ___  _ __
| | | / _` | | | | | |   | | | |/ __| |/ _ \ |    / _` | | | '_ \| '__/ _` | __/ _ \| '__|
| |/ / (_| | |_| | | \__/\ |_| | (__| |  __/ \__/\ (_| | | | |_) | | | (_| | || (_) | |
|___/ \__,_|\__, |  \____/\__, |\___|_|\___|\____/\__,_|_|_|_.__/|_|  \__,_|\__\___/|_|
             __/ |         __/ |
            |___/         |___/        \ | /        *   .
                                     -- (_) --    .   ( (
                                    ____/_|_\____________\_\___
```

Server plugin that measures how long day and night really last on your map, then gives you the exact
`DayTimeSpeedScale` and `NightTimeSpeedScale` for the lengths you want. No stopwatch needed.

The same settings give different day lengths on different maps, and the clock follows the server's own
ticks. The plugin measures the real thing. It only reads the clock and never changes anything, so you can
remove it once a map is dialed in.

Status: version 1.4, first release. Its measuring method was used to calibrate a live ASA cluster on 2026-12-24.

**Last maintenance release before the server API's fmt/spdlog update.** Version 1.4 works on every API version and
fork that uses the old spdlog 0.16 / fmt 4.1, and stays available under Releases. The updated API is planned to keep
loading plugins built for the old one. Once the next version of this plugin is out, 1.4 is marked as deprecated and
gets no more patches.

| Folder | Game | Server API (submodule) |
|---|---|---|
| [`ASA`](ASA/README.md) | ARK: Survival Ascended | [AsaApi](https://github.com/bushome/AsaApi) at `ASA/extern/AsaApi` |
| [`ASE`](ASE/README.md) | ARK: Survival Evolved | [AseApi, Aquatica build](https://github.com/bushome/AseApi-Aquatica) at `ASE/extern/AseApi` |

`src/CycleLogic.h`, `src/Main.cpp`, the tests and the configs are the same in both folders. Only
`src/GameClock.h` and the project files differ.
