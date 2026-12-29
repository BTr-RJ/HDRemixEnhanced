# Android guest-thread shutdown — v0.70 candidate

Patch `0029-android-cooperative-guest-exit.patch` addresses the parked guest
threads observed after native exit on the Moto. The shared SDK checkout is
preserved; the candidate was linked incrementally with four replacement objects.

The historical stop policy removed blocked guest threads from its running
count and permanently parked them when they woke after the title was marked
stopped. A separate physical probe established that Android `pthread_exit`
does not unwind automatic C++ objects. The previous core exit contract could
therefore signal completion while retaining a closure and its locked mutex.

The existing `Thread::Exit` API keeps its semantics. Android guest threads use
an opt-in exception caught at their owned native entry boundary. Their wrapper
remains alive through that boundary, and a reservation counts their complete
lifetime through TLS cleanup, including suspended creation and blocking waits.
Host-thread behavior is retained. No object layouts or GGPO/EOS protocols change.

Blocking guest waits use bounded safe-point slices while preserving their
total deadline and result. Signal-and-wait signals only once. Shutdown resumes
suspended guests and waits for completed cleanup before releasing the kernel.
A slow drain emits a diagnostic while retaining resources; it neither parks
the guests permanently nor terminates the Android process by timeout.

Tests `ssf2t_android_runtime_thread_tests cooperative` and
`ssf2t_android_cooperative_wait_tests` link the patched runtime and run on the
device. The first checks scope/TLS/closure destruction and mutex release; its
legacy control exits with code 7 and reproduces the failed cleanup contract.
The second checks deadlines, polling, cancellation, return values and real
single/multiple event waits. For cross-compiled CTest execution, supply a device
runner through `CMAKE_CROSSCOMPILING_EMULATOR`; these executables cannot run
directly on the Windows host. The recorded run used the existing NDK and ADB.

Two initial-revision native exits and one final-revision exit after restoring
5,771 Arcade frames left no guest, SDL or GPU-command threads in the same
process. All 98 mandatory reconstruction checkpoints passed. Both slots and
the control settings remained unchanged. See
`validation/v070-android-cooperative-exit.json` for hashes and bounded evidence.

Online shutdown and performance regressions for this revision remain pending.
The POCO F6 report is not reproduced or closed. This evidence does not establish
leak-free host/EOS teardown, or support starting another title in the same
native runtime; the existing SDL process policy is unchanged.
