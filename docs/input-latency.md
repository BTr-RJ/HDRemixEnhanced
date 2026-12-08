# Measuring Windows input latency

Set `SSF2T_LATENCY_TRACE` to an absolute CSV path before starting the game. It records diagnostic events in memory
and writes them on a normal window close. The trace uses Windows QueryPerformanceCounter and identifies a full buffer
with `truncated=1`. Leave the variable unset for regular play.

| Event | Subject | Values |
| --- | --- | --- |
| `key_down`, `key_up` | Virtual key | Windows guest window input receipt |
| `poll_begin`, `poll_end`, `poll_failed` | Guest user slot | Returned button mask and left stick Y, or failure status |
| `fight_step_begin`, `fight_step_end` | Guest frame counter | P1 and P2 input table values around the stock step |
| `net_input_applied` | Rollback trace frame | P1 and P2 values before a new step driven by rollback |
| `guest_swap_begin`, `guest_swap_end` | | Guest VdSwap boundary |
| `guest_fence_wait_begin`, `guest_fence_wait_end` | | One guest GPU-fence block and its result |

Join the app trace to PresentMon CSV with `--qpc_time --v1_metrics`. The graphics trace shows Present entry
and duration, the beginning and completion of tracked GPU work, and when Windows reports a displayed frame.
Count earlier presents whose GPU work is pending at each Present entry to estimate queued GPU work. Track displayed
frames separately, since DWM composition can retain a completed frame. The observations cover the sampled swap chain.

For the offline crouch test, record the input injection QPC. Match receipt, the first returned down input, and the
first stock fight step with down in its input table. The next VdSwap gives an internal boundary before Windows
presentation. Desktop Duplication can time a visible pose using `LastPresentTime`. An independent GDI read times
when that pose becomes observable through screen capture. Keep physical switch-to-light latency separate.

## Presentation settings

ReXGlue's Windows presenter uses a three-buffer DXGI flip-discard swap chain. Its Present sync interval is zero.
The current Windows VSync setting controls the allow-tearing flag when the driver supports it. Confirm tearing
and the presentation mode in the ETW trace. VRR also depends on the output and driver. Three allocated buffers
and two or three queued frames are different measurements.

The current swap chain uses neither the frame-latency waitable flag nor an explicit maximum frame-latency
limit. Evaluating an optional one-frame limit requires a waitable swap chain and the wait before rendering.
An equivalent wait after polling the input can hold an older input sample. Keep any such experiment on
presentation, with the guest simulation still governed by its existing 60 Hz virtual vblank. Host refresh
periods at 60, 120, 144 and 240 Hz are approximately 16.67, 8.33, 6.94 and 4.17 ms respectively.

- [DXGI maximum frame latency](https://learn.microsoft.com/windows/win32/api/dxgi1_3/nf-dxgi1_3-idxgiswapchain2-setmaximumframelatency)
- [DXGI frame-latency waitable object](https://learn.microsoft.com/windows/win32/api/dxgi1_3/nf-dxgi1_3-idxgiswapchain2-getframelatencywaitableobject)
- [PresentMon console metrics](https://github.com/GameTechDev/PresentMon/blob/main/README-ConsoleApplication.md)
