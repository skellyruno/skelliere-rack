# Physical performance validation: diagnostic only

The `SkelliereRackUIRenderer` target supports `--rt-audit`. This is a synthetic
actual-processor harness, not a replacement for a DAW or the VST3 wrapper test.
No diagnostic callbacks are linked into the distributed plugin.

```
SkelliereRackUIRenderer --rt-audit rack.csv 192000 257 2 1200 burst rack 1
SkelliereRackUIRenderer --rt-audit control.csv 192000 257 2 1200 paced control 0
SkelliereRackUIRenderer --rt-audit device.csv 48000 256 2 1200 device rack 1
python tools/analysis/rt_audit_summary.py rack.csv control.csv --expected 1200
```

Args: CSV path, rate (32000–192000), buffer (64–1024), serial processors (1–2),
measured windows (100–100000), mode (`burst`, `paced`, `device`), workload
(`rack`, `control`), monitor (0/1; control requires 0). Warm-up 100 callbacks.
The rack uses 21 active effects, advanced modes, bounded preallocated timing
rows, synthetic input and finite-output checks. Fixed-count xorshift arithmetic
is a non-DSP control calibrated approximately to the local rack median (760
iterations per sample and instance); match load again on other CPUs. `paced`
uses absolute `sleep_until` deadlines and records wake-up delay separately;
backlog can produce multiple late releases. It is not a DAW scheduler. The
monitor consumer runs on a separate thread, or on the main thread in device mode.

`device` requests the default JUCE output driver, no input channels, silent
hardware output. Close other DAWs first. It refuses unsupported rates/buffers,
channel configurations, device restarts and unexpected callback sizes rather
than silently testing a different configuration. It saves native driver xrun
counts when exposed (unknown is -1), host timestamps when available and callback
arrival gaps (not equivalent to hardware underruns). Device mode requires a
physical audio endpoint; it cannot certify FL Studio or test ASIO if the selected
driver is not ASIO. No microphone input, audio files or personal data are needed.

On Windows, QPC ticks/frequency, process and thread IDs and thread-cycle deltas
are saved for ETW correlation. GetThreadTimes values may be coarse; the analyzer
does NOT classify these against sub-millisecond budgets. Cycle counts are not
converted to time. POSIX thread CPU times are separate from wall duration and
subject to VM clock effects. No timing result from hosted CI is a physical
real-time acceptance gate. CI checks execution, finite samples and complete CSVs.

## Physical FL Studio gate

Use the exact candidate in a **copy** of a project. Record driver, actual sample
rate and buffer, CPU, number of active instances, FL underrun counter before and
after, audible artifacts, and whether the monitor is visible. Loop identical
material for 60 seconds or more; repeat bypass and active rack at 48/96/192 kHz
only if supported. Test 128/256/512 sample buffers as supported. Keep normal
recording settings and do not disable unrelated services or change drivers
merely to obtain a passing result. Verify FL state recall and external sidechain.

Optional, local-only Windows Performance Recorder trace: in an elevated terminal,
check `wpr -status` and make sure there is no other recording; start
`wpr -start GeneralProfile -filemode`, reproduce the problem for ~60 seconds,
then `wpr -stop Skelliere-FL.etl`. In WPA inspect CPU Usage (Sampled/Precise),
DPC/ISR and hard faults where collected. Do not cancel another trace. An ETL
may expose private process paths; review locally and share only with consent.
See Microsoft's WPR commands and CPU Analysis documentation:
https://learn.microsoft.com/en-us/windows-hardware/test/wpt/wpr-command-line-options
https://learn.microsoft.com/en-us/windows-hardware/test/wpt/cpu-analysis

A pass in virtual CI does not establish zero hardware underruns. Unsupported
configurations, missing device counters, unavailable hardware, or missing ETW
events must be reported separately; no claim of physical verification without it.
