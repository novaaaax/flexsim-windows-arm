# Compatibility notes and test results

Run locally on one HP OmniBook X with an RTX Spark N1X, 18 CPU cores, Windows 11 on Arm 26H1 (28000.3782) and NVIDIA driver 621.47. The machine was on battery. These are observations from this laptop, not a certification of other machines.

## Check your own result

1. Run `.\Setup.ps1 -CheckOnly` against your installed copy. The expected SHA-256 for `program\flexsim.dll` is `A94ABA046820C25A4D45A425C19EE1EC8F971D96C6C7EF79525914F80AB280DC`.
2. After setup, use the new launcher. Check that the Education or other expected license appears and the Start Page opens.
3. Open a trusted disposable model or start a new one. A minimal line is **Source → Queue → Processor → Sink**. Connect the output ports in order. Save under a new name.
4. Click Run. Check that the clock advances, select the queue and look for changing input and output counters. Pan or rotate the view and check that the window responds.
5. Stop, reset, run again, then close and reopen. Check Windows Application events for errors matching `FlexSimArm.exe`. The log entry `registered msctls_statusbar32` shows that the adapter recognized the intended status bar. A nonzero cleanup return is a shutdown instruction from FlexSim. It is not by itself a Windows crash report.

## Local stress workload

Each independent line used default Source, Queue, Processor and Sink objects. Every timed run began with a reset. The counts below are cumulative arrivals at all sinks per run. Repeated resets check consistency, not independent random replications.

| Lines | Fixed objects | Simulated per run | Repeats | Delivered per run |
| ---: | ---: | ---: | ---: | ---: |
| 3 | 12 | 1 hour | 6 | 1,016 |
| 64 | 256 | 24 hours | 3 | 548,508 |
| 256 | 1,024 | 6 hours | 3 | 543,937 |
| 256 | 1,024 | 15 minutes | 20 | 21,052 |

The two large desktop models matched the respective headless totals. The 64-line desktop runs took 12.35, 11.56 and 11.59 seconds for the simulation alone. At 256 lines, those times were 49.20, 23.12 and 16.59 seconds. Timing varied substantially, even when the totals matched.

## Stability and resource use

Windows logged a `RADAR_PRE_LEAK_64` warning during the larger workload. That process completed normally. A follow-up session with the source release repeated 20 resets, simulations and camera sweeps in about 97 seconds. Private process memory after each cycle ranged from 1,084 to 1,093 MiB, ending at 1,087 MiB. The process started the series with 1,534 handles and ended with 1,514. That short test showed no sustained upward trend. The warning remains worth investigating over longer sessions.

| Phase | CPU in core equivalents | Average process 3D engine | Valid 3D samples |
| --- | ---: | ---: | ---: |
| 64 lines, maximum-speed simulation | 0.99 | 0% | 30 |
| 64 lines, camera and bitmap export | 0.89 | 15.9% | 21 |
| 256 lines, maximum-speed simulation | 0.95 | 0% | 80 |
| 256 lines, camera and bitmap export | 0.99 | 18.7% | 19 |

The simulation loop used roughly one core during these runs. For the camera passes the script rotated the view, changed the selected object, requested a repaint and exported 800 × 450 bitmaps. GPU activity rose during those passes.

## Scope and caveats

- Two additional scripted live-animation trials on the 64-line model returned from the editor before the final timing marker. The host logged cleanup and no matching Windows crash event was found. The cause is unknown. Those trials are excluded from the completed runs above. The camera measurements do not establish sustained live-animation performance.
- The earlier desktop build and the source release use the same status-bar and shutdown logic. The source release adds a build check and a check for the status bar's class. The 20-cycle test exercised the source release.
- Per-process CPU time was sampled about twice per second. GPU figures use the process's Windows GPU Engine 3D counter, sampled around once per second. One impossible reading above 100% was excluded. Time spent writing bitmaps is part of the camera test. These numbers are not interactive frame rates.
- No matched native x64 system was tested. Battery power, emulation warm-up, thermal state and foreground activity can affect timings. No setting was changed globally to raise benchmark scores.
- This workload does not cover long production sessions, custom add-ins, external database connections, complex task executers, RTX rendering, VR or every license type. Back up important models.

