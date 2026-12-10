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
