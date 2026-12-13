# ZapCache hardware validation (fork CI only)

2026-12-10, VDR 2.8.4 / Resolute, two DVB-C frontends, Intel UHD 770.
Product commit `01e7e165223fcb61135559e725801d9d7dbca3c4`.
Upstream baseline `b4b15115f945b66aa2a48e99fe63a77b05cd6ac1`.
The original yaVDR package's source was 0cfec47, not this baseline.

The raw CI package removed yaVDR-specific packaging on upgrade: old prerm removed
audio/render group membership, and the replacement did not restore it.
DRM initialization failed. Rollback restored the original library hash and VDR.
A local test-only repack retaining the original yaVDR package and maintainer
scripts, with the patched library and dependency union, passed startup.
This is not a distributable source package. Do not install raw CI packages
over yaVDR packages.

## Hardware trace

Eight consecutive SVDRP channel changes, approximately five seconds apart,
including one direction reversal. Six successful splices, four with synchronous
audio. All six were explicitly confirmed in both VAAPIVideo logs and ZapCache
statistics. The initial switch after inactivity and the direction reversal did
not splice.

| Channel | Splice | First keyframe ms | DRM commit ms | DAC start ms | A/V lock ms | Splice delay ms |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| arte HD | no | 1299 | 1323 | 550 | 2397 | - |
| NDR FS HH HD | yes | 24 | 45 | 28 | 694 | 1760 |
| ZDFinfo HD | yes | 25 | 64 | 169 | 1145 | 320 |
| 3sat HD | yes | 54 | 81 | 59 | 748 | 1440 |
| phoenix HD | yes | 152 | 183 | 488 | 1404 | 0 |
| 3sat HD | no | 719 | 743 | 507 | 1929 | - |
| ZDFinfo HD | yes | 29 | 67 | 35 | 787 | 1620 |
| NDR FS HH HD | yes | 49 | 79 | 61 | 1004 | 2000 |

Mean first commit 86.5 ms (buffered, n=6) vs 1033 ms (no splice, n=2).
Mean A/V lock 963.7 vs 2163 ms. Mean splice delay 1190 ms.
Not a controlled A/B trial. First DRM commit is not necessarily a visible or
moving picture; the initial still can persist until the audio clock catches up.
Splice delay is not measured end-to-end live latency.

## Statistics ordering issue

ZapCache 0.4.0 at d0cc5c4 sets m_switchCached only after the buffered TS
play loop returns. ReportSwitchEvent immediately bins the elapsed time using
that flag, and only the first event counts. The hardware trace already shows
first DRM commit preceding the successful splice log on some switches.
Blindly invoking ReportSwitchEvent on the display thread can thus classify a
buffered switch as unbuffered. Deferring the callback changes the measured
time because the API accepts only an event, not the original timestamp.
Do not add misleading callbacks. Discuss timestamped/deferred classification
with upstream before enabling those statistics; frame correction callbacks
also depend on correctly opening the playback-start window.

For now collect unfiltered journal output with TRACE on and use
`python3 tests/zapcache-trace.py journal.txt`. The parser assigns splice
classification after collecting the entire switch, even when the splice marker
follows the first picture. It cannot resolve ambiguous overlapping switches
or establish absence of buffering if logs are filtered/incomplete.

Next: controlled baseline/patched builds from the same upstream revision,
identical yaVDR packaging, same channel pairs, with ZapCache off / pre-tuning
only / splicing. Measure first commit and paced playback separately, use
longer dwell than five seconds for eventual frame-correction statistics.

## Controlled A/B/C hardware comparison — 2026-12-10

CI run [48613344812](https://github.com/hotzenplotz5/vdr-plugin-vaapivideo/actions/runs/48613344812)
built both pinned revisions with VDR 2.8.4-0yavdr1~resolute, API 14. The
exact old yaVDR package was unavailable in the CI PPA; both raw artifacts were
verified and repackaged locally using the same saved yaVDR binary package
template. Both dependency sets matched. Installation, library verification,
and restoration of the previously working patched package passed. VDR was
active, ZapCache enabled, original channel 4 restored; audio/render group
membership was retained after each package upgrade. AB_TEST=PASS.

Sequence: warm up on channels 2 and 3, then switch to 4, 5, 6, 7, 6, 5, 4, 3,
with eight-second dwell times in each condition. A = baseline, ZapCache off;
B = baseline, ZapCache enabled (pre-tuning without splice); C = patched,
ZapCache enabled. Same upstream source baseline, packaging template, host,
channel sequence and trace instrumentation. Single sequential run, not a
randomized or repeated trial.

| Direction / channel | A key / commit / DAC / lock (ms) | B key / commit / DAC / lock (ms) | C key / commit / DAC / lock (ms) | C splice delay (ms) |
| --- | --- | --- | --- | ---: |
| + NDR FS HH HD | 1235 / 1263 / 532 / 2509 | 333 / 363 / 560 / 1543 | 28 / 66 / 30 / 1016 | 1680 |
| + ZDFinfo HD | 506 / 533 / 507 / 1739 | 384 / 426 / 471 / 1335 | 28 / 63 / 31 / 962 | 1540 |
| + 3sat HD | 1061 / 1093 / 433 / 1915 | 973 / 1002 / 433 / 2188 | 25 / 64 / 29 / 1009 | 1920 |
| + phoenix HD | 547 / 581 / 609 / 1464 | 753 / 784 / 601 / 1985 | 27 / 65 / 34 / 616 | 1120 |
| - 3sat HD | 688 / 712 / 695 / 1954 | 617 / 651 / 660 / 1839 | 841 / 881 / 529 / 2082 | no splice |
| - ZDFinfo HD | 847 / 892 / 523 / 1696 | 694 / 723 / 519 / 1534 | 28 / 64 / 31 / 612 | 1560 |
| - NDR FS HH HD | 511 / 540 / 655 / 1600 | 1128 / 1164 / 490 / 2356 | 28 / 67 / 32 / 450 | 1020 |
| - arte HD | 364 / 384 / 670 / 1286 | 1244 / 1283 / 504 / 2388 | 63 / 100 / 71 / 719 | 1520 |

| Mean (ms) | A (n=8) | B (n=8) | C (n=8) | C splice only (n=7) |
| --- | ---: | ---: | ---: | ---: |
| Keyframe | 719.9 | 765.8 | 133.5 | 32.4 |
| First DRM commit | 749.8 | 799.5 | 171.3 | 69.9 |
| DAC start | 578.0 | 529.8 | 98.4 | 36.9 |
| A/V lock | 1770.4 | 1896.0 | 933.3 | 769.1 |

All-switch first commit mean decreased 77.2% vs A and 78.6% vs B.
The seven splice hits (87.5%) all reported synchronous buffered audio.
The one miss was the direction reversal, consistent with next-channel-only
pre-tuning on two tuners. Mean splice delay 1480 ms (1020–1920 ms).
First-commit median for C all switches 65.5 ms. B did not demonstrate a
first-commit advantage in this small run; it does not establish that
pre-tuning never helps. First commit is not optical screen latency;
A/V lock is not an independent continuous-motion or lip-sync measurement.
No SD, timer contention, sustained frame corrections or carousel acceptance
tests in this run.

ZAP.1 native splice proven; ZAP.2 first matched hardware comparison complete.
Native statistics callbacks remain open due to the ordering issue above.
The result supports proceeding to SuiteOSD native carousel integration on its
existing feature branch, keeping ordinary channel-switch fallback and testing
OSD lifecycle, video geometry, rapid selection, recording priority and
continuous motion separately. No production branch change or upstream PR
is implied by this acceptance.

## ZAP.4 optional fresh-frame preview contract

Real-TV SuiteOSD 0.9.49-dev user feedback: excellent native carousel, very brief held picture with extremely fast zapping. Eleven successful native hero switches, four buffered, zero synchronous buffered audio, mean splice delay 500 ms. This is not a matched repeat of the earlier A/B/C benchmark.

Product candidate 79e24f58c0e3ca455789f9b57adbeb93f96810d5 adds only the optional `VaapiVideo-FrameState-v1.0` read-only main-thread service. The existing display import lock serializes reset at BeginStreamSwitch and publication on the first successful non-synthetic attached video-plane commit. The previous scanout frame remains retained by the existing renderer. No changes to the splice, decoder/audio timing, display geometry or fullscreen policy. SuiteOSD 0.9.50-dev consumes the new generation to cover the stale preview with its existing logo until a fresh commit. This proves neither page-flip arrival nor moving video; real TV acceptance was subsequently confirmed by the operator on 2026-12-10; see the SuiteOSD regression evidence.

The strict 2.8.3/2.8.4 build workflow now pins this new candidate and publishes raw zapcache2 packages. Do not install these raw upstream-package builds directly on yaVDR: use the same verified original package template and existing repack tooling, preserving the maintainer scripts and configuration. The original matched A/B package workflow and source pins remain unchanged.

## ZAP.6 independent upstream patch validation — 2026-12-10

Fork-only workflow [48640974307](https://github.com/hotzenplotz5/vdr-plugin-vaapivideo/actions/runs/48640974307) at CI head `6efb44a324cdaec9c9120b2c5f241897b031894e`: all four jobs completed successfully. Both candidates start independently from upstream `66fb7b5fb0d70289e6c690753a62c09fb51c7f86`. Splice is the diff b4b1511..01e7e16; frame-state is 01e7e16..79e24f5 with the exact two declaration lines inserted at the existing SetPrimary anchor instead of retaining splice-only context. No source changes to the accepted product branch.

| Candidate | Verified Git tree | VDR 2.8.3 job | VDR 2.8.4 job |
| --- | --- | --- | --- |
| Splice only | `21422c2bc69e0dc0cea3ce1246f516b827dbca30` | 149490098638 PASS | 149490098920 PASS |
| Frame-state only | `d42af465d0a319325cfb0a401e33edd3daed2999` | 149490098080 PASS | 149490098735 PASS |

Actual logs of all four jobs confirm INDEPENDENT_PATCH=PASS, the corresponding extracted C++ contract PASS, and INDEPENDENT_STRICT_BUILD=PASS api=14. The same candidate tree was reported for both VDR versions of each patch. Four candidate.patch artifacts are listed by GitHub as unexpired (contents not independently downloaded/rehashed in this check). These are isolated contract/build checks, not new real-TV tests. The MIT header matches ZapCache d0cc5c4 byte-for-byte (blob af81a547224dae73c626a74e406b0b19f6ddfac8), with retained Debian copyright notice. No independent PR branches or upstream PRs have been created; before publishing, ensure the branch trees match the tested tree IDs and recheck upstream HEAD.

Combined reference real-TV acceptance: see [SuiteOSD ZAP.5 regression](https://github.com/hotzenplotz5/vdr-plugin-suiteosd/blob/8f5892dcf389b56ca710d96332073488d68b310f/docs/zap-regression.md). The latest real replay start/stop, native live handoff, fullscreen and PID stability passed; pause and recording contention are still NOT_VERIFIED. No native statistics callback or prefetch timing change is implied.


## 2026-12-13 — Upstream 1.11.0 product/package refresh

Product merge `504957a2d6007788743b40e7687e93aa9b32f2cd` retains the combined ZapCache and fresh-frame changes from `79e24f58` on upstream `a448fc9df4eada7f8dcb0d2b6a69cd04db430ab6`. All local patch hunks applied with unique exact context; the upstream PR branches and historical A/B pins are unchanged. Strict 2.8.3/2.8.4 builds and the ZapCache contract now target this exact product commit. New hardware acceptance is pending. Artifacts remain raw upstream package builds: do not install them directly over yaVDR. Preserve the existing verified yaVDR template and repack procedure. No PPA publication or host installation.
