# SlotMosaic

Compare field service routes, travel time and booked revenue for one dispatch day.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j 4 && ./build/slotmosaic demo
```

![First-fit and repacked technician schedules with hatched travel buffers](docs/screenshots/schedule_mosaic.svg)

## Why the first booking matters

A 10:00 HVAC booking leaves Reed with 45 minutes between visits. The shortest
request takes 75 minutes. Moving the booking to 11:15 opens room for a 90-minute
repair and the travel on both sides.

Across the synthetic three-technician day, five appointments move and three
requests fit without extending shifts. Booked revenue rises from **$3,072.50**
to **$4,078.00**. The $1,005.50 difference assumes all visits are completed at
the quoted price. Confirm moved visits before dispatch.

![Terminal summary with service minutes, utilization, orphan gaps and revenue](docs/screenshots/terminal.png)

## Build in three steps

From a checkout on macOS or Linux, use CMake 3.22+ and a C++20 compiler.
Configuration downloads one checksum-verified nlohmann/json header for CLI I/O.
The compiled demo runs offline.

1. Configure with `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=clang++`.
2. Compile with `cmake --build build -j 4`.
3. Verify with `ctest --test-dir build --output-on-failure && ./build/slotmosaic demo`.

For ASan and UBSan, configure a separate directory with
`-DCMAKE_BUILD_TYPE=Debug -DSANITIZE=ON` and repeat the build and tests.

## Run a dispatch day

```sh
./build/slotmosaic solve --input examples/day.json --out results
```

Start with [the demo input](examples/day.json). Use integer minutes after local
midnight from 0 to 1440. All visits can move or be dropped.

| Field | Meaning |
| :--- | :--- |
| techs | Up to 64 workers with unique names, shift begin and end, and a list of skills |
| jobs | Up to 1,000 requests with unique IDs, one skill and a zero-based zone |
| early, late | Inclusive arrival window, with service ending inside the shift |
| duration, cents | Positive service minutes and quoted integer cents up to 1,000,000,000 |
| travel | Square matrix of minutes from row zone to column zone, up to 128 zones |

Names, skills and IDs accept 1–14 ASCII letters, digits, spaces or hyphens.
Travel applies between visits only. Shift edges, meal breaks and depot trips
need separate planning. Utilization is service time divided by staffed time.
An orphan gap is positive time between visits after travel shorter than every
requested job. Longer unusable gaps can remain.

The default demo folder is `slotmosaic-output/`. Each run replaces
`report.md` with a list of changed visits, `report.json` with both calendars
and unbooked requests, and `schedule_mosaic.svg` with the lane comparison.

## How the plan is selected

```mermaid
flowchart LR
    A[Shifts and requests] --> B[First fit in file order]
    A --> C[Value per minute insertion]
    B --> D[Keep better plan]
    C --> D
    D --> E[Local exchanges]
    E --> F{At most 12 jobs?}
    F -->|Yes| G[Bounded branch and bound]
    F -->|No| H[Compare calendars]
    G --> H
    H --> I[Visit ledger and SVG]
```

The solver prioritizes revenue, then billable minutes, then fewer orphan
minutes among the candidates. Only a completed search certifies maximum
revenue and minutes. Larger days and searches reaching 200,000 nodes return
a deterministic heuristic with `exact: false`. The difference in booked cents
is exact for the two schedules in either mode. See [search bounds and
assumptions](ARCHITECTURE.md).

## Solve latency

Apple M5 Pro, macOS 27.2.1 arm64, Apple Clang 21.0.0, C++20 Release with
`-O3`. Run `./build/slotbench` to measure the median of 31 timed batches
after one warmup. Each sample divides batch time by solves per batch.
Includes first fit and repacking. Excludes input generation, JSON and rendering.

| Jobs | Technicians | Search | Solves per batch | Median µs per solve |
| ---: | ----------: | :----- | ---------------: | ------------------: |
|    9 |           3 | Exact | 100 | 11.82 |
|  100 |           8 | Heuristic | 10 | 150.59 |
| 1,000 |         24 | Heuristic | 1 | 10,878.38 |

The [seeded workload](benchmarks/benchmark.cpp) uses three zones, shared and
specialist skills, one-hour arrival windows and 30–90 minute visits.
Runtime depends on feasible route combinations and shift density.

[Powered by ARG Core Solutions](https://argcoresolutions.com?utm_source=github&utm_medium=tool&utm_campaign=slotmosaic)
