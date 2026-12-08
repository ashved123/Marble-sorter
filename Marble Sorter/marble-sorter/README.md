# Marble sorter: PROS software

PROS 4 (C++) program for the VEX V5 marble sorter. Steel is sorted by gravity
before the sensor stage. This program feeds the hopper, reads each marble at the
light station and the dark box, and routes white to bin A, wood to bin B and clear to bin C.

> Not compiled yet: there was no PROS toolchain on the machine it was written on.
> Expect a few small fixes on the first `pros make`.

## Set up

1. Install the PROS CLI (or the PROS VS Code extension).
2. Create an empty project:
   ```
   pros c new-project marble-sorter v5
   ```
3. Copy `include/sorter/`, `src/sorter/` and `src/main.cpp` from this folder into the new project.
   Replace its `src/main.cpp`.
4. Build, upload and open the terminal:
   ```
   pros mut
   ```

New PROS 4 projects already include `liblvgl`, which provides the brain-screen
LLEMU (`pros/llemu.hpp`). If the build can't find it, run `pros c apply liblvgl`.

## Layout

| File | Job |
| --- | --- |
| `include/sorter/config.hpp` | Every port, angle, speed, timing and bin assignment |
| `include/sorter/types.hpp` | `MarbleType`, `Bin`, `Reading` |
| `src/sorter/hopper.cpp` | `HopperIndexer`: motor 1 turns a quarter turn per marble, with jam retry |
| `src/sorter/detector.cpp` | `DetectorIndexer`: motor 2 through 33T:20T, stall-homes on the stop, moves in indexer degrees |
| `src/sorter/trindexer.cpp` | `Trindexer`: 3-wire servo wedge, finds its offset from the limit switch |
| `src/sorter/sensors.cpp` | `SensorStation`: flashlight, light sensor baseline and delta, both optical sensors |
| `src/sorter/classifier.cpp` | Presence check, then clear vs opaque, then nearest colour centroid. Learns from calibration, saves to SD |
| `src/sorter/sorter.cpp` | State machine and calibration mode, in its own task |
| `src/sorter/ui.cpp` | Brain screen: counts, last reading, buttons |
| `src/main.cpp` | Builds everything in `initialize()` |

## Ports (default)

| Port | Device |
| --- | --- |
| 1 | Hopper motor (motor 1) |
| 2 | Detector motor (motor 2) |
| 3 | Optical sensor, top |
| 4 | Optical sensor, side |
| A | Light sensor |
| B | Limit switch |
| C | Servo |
| D | Flashlight (2-wire plug, digital out) |

## Buttons

| Mode | Left | Centre | Right |
| --- | --- | --- | --- |
| Idle | Start | Calibrate | - |
| Running | Pause | - | Stop |
| Paused | Resume | - | Stop |
| Calibrating | - | Go | Skip this type |
| Done / Error | Start | Calibrate | Clear |

## One sorting cycle

1. Trindexer to **Block/A** (start hole closed). The hopper turns 90° and drops one marble.
2. Wait `FEED_TO_POCKET_MS` for it to reach the detector pocket at the inlet (-90°).
3. Carry it to the light station (10°) and read the light delta against the empty-pocket baseline.
4. Carry it to the dark box (90°) and read hue, saturation, brightness and proximity from both optical sensors.
5. Classify, then look up the bin in `bin_for()`:
   - **C:** trindexer to Receive (start hole open). The detector goes back to -90° and the marble drops through.
   - **A / B:** trindexer to Receive. The detector goes on to the exit (180°) and the marble drops into the wedge pocket.
     The wedge swings to +30° (A) or -30° (B), and the detector returns to the inlet meanwhile.
6. A run of 4 empty pockets in a row (one full hopper turn) ends the run. An empty pocket also happens when steel leaves through the gate.

## First run

1. Check the motor directions. On Start, the detector must push **clockwise** into its home stop.
   If it spins the wrong way, negate `DETECTOR_MOTOR_PORT`.
2. Measure `DET_HOME_STOP_DEG`, the pocket angle when it sits on the stop, so -90° lines up with the inlet.
3. Run **Calibrate**. With an SD card in the brain, the result is saved to `/usd/marble_calib.txt`
   and loaded at every boot. It runs these steps:
   - Finds the trindexer servo offset from the limit switch.
   - Takes 3 readings each of an empty pocket, clear, white, wood and (optionally) steel.
     Drop each marble into the inlet by hand when asked.
   - Fits the light thresholds, proximity threshold and colour centroids. It refuses if two classes overlap.
4. Run **Start** with a few marbles, and watch the CSV lines on the terminal to tune.
