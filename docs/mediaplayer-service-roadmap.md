# Mediaplayer service roadmap

Fork implementation for vaapivideo 1.12.0. The ABI remains a proposal for upstream review.

## Upstream convergence (2026-12-22)

Upstream [c404a34](https://github.com/dnehring7/vdr-plugin-vaapivideo/tree/c404a34bfd82687a55238185f4e266d6cb64fdbc) implements the player-neutral MediaPlayer-Control-v1.0 and MediaPlayer-Event-v1.0 services (4480-byte ABI). Prefer this official contract for SuiteOSD; the two VaapiVideo-Mediaplayer* draft IDs below are historical, not the target consumer contract.

Retain MP.0 transport and presentation tests. Adapt native caller tests to the official ABI, including asynchronous acceptance, session changes, event delivery, missing/corrupt input, first picture, return focus and existing replay ownership. Idle alone does not distinguish EOF, stop and failed open. Do not invent terminal outcomes in the consumer. Verify these cases on hardware before proposing upstream extensions. Preserve downstream packaging and unrelated playback changes. No provider merge or package build has yet been verified.

## MP.2 provider candidate

[Build 19](https://github.com/hotzenplotz5/vdr-plugin-vaapivideo/actions/runs/50870127070)
passed the contract job and strict Resolute builds with VDR 2.8.3 and 2.8.4
at [435a6e2](https://github.com/hotzenplotz5/vdr-plugin-vaapivideo/commit/435a6e2e262f08d4f2e1f6995e48e72e20142f6e).
These are raw build artifacts. Preserve the yaVDR packaging adaptations
before installing on a test host.

The [session registry](../src/mediaplayer-session.h) is tested directly in
[the concurrency test](../tests/mediaplayer-session.cpp). The dispatcher in
[mediaplayer.cpp](../src/mediaplayer.cpp) allows live transfer control and
checks for an occupied replay again before launch. The two checks cannot
make the VDR check and launch atomic against independent concurrent launches.
Only service-originated controls suppress the provider's browser.

The caller authorizes the path. On Linux the worker pins a regular file
using O_PATH and hands its /proc/self/fd path to FFmpeg with file-only
protocols and a limited container list (Matroska/WebM, MOV/MP4 family,
AVI, MPEG and MPEG-TS). Open failures can arrive after acceptance.
The player reports position from GetIndex. Playing requires the display
first-picture flag after stream reset. The last terminal snapshot is
published after player destruction.

Hardware gate still open. Use a native caller to check live transfer,
busy replay, first presentation, pause/resume, EOF, user stop, failed
open, stale IDs, return focus and the unchanged browser and SVDRP flows.
The MP.0 SVDRP results below predate the native service.

## Decision for the maintainer

Would you accept a small native VDR service that lets another plugin start a
local video in the existing player and check whether it actually opened?
SuiteOSD can provide the first caller and TV tests. The interface would have
no dependency on SuiteOSD, a distribution, a web API or a particular skin.

[SVDRP PLAY](../vaapivideo.cpp) already calls
[StartPlayback](../src/mediaplayer.cpp). Its 900 reply acknowledges a request.
The demux thread opens the input later. A missing file is a useful test of
the difference. The player already uses the active skin's DisplayReplay.
Keep remote keys, bookmarks, audio, subtitles and rendering in vaapivideo.

## Proposed contract for review

Use two optional service IDs. A null data pointer probes support without
starting playback. A recognized call reports the outcome in its payload.
The [draft header](../src/mediaplayer-service.h) and
[standalone caller](../tests/mediaplayer-service.cpp) are available for review.
Names and semantics remain provisional until upstream review in MP.4.

| Proposed service | Input | Output |
| --- | --- | --- |
| VaapiVideo-MediaplayerStart-v1.0 | One absolute local file path and optional display title | accepted with nonzero request ID, or invalid, busy, unavailable |
| VaapiVideo-MediaplayerStatus-v1.0 | Request ID | opening, playing, paused, ended, stopped, failed or unknown, plus optional position and duration in ms |

- Use a shared header with fixed-width fields, structure size and version.
  Copy borrowed strings before returning. Never retain caller pointers.
- Start on the VDR main thread. Reject an occupied replay control without
  shutting it down. Recheck ownership before launch. Do not block the OSD
  waiting for input or expose a second player.
- Publish playing only after the player confirms playback. Report open or
  decode failures with a stable reason. Keep a bounded snapshot of the
  active and last completed request. A stale ID must never describe a newer
  session. Use -1 for unknown times. No path or URL in status.
- Read status from a synchronized snapshot without I/O. No callbacks into
  an unloaded plugin. Use the existing skin for routine progress updates.
- The caller resolves authorized media entries. Start with regular local
  video files only. Exclude playlists, URLs, devices and FIFOs from v1.
  Leave existing SVDRP and browser behaviour unchanged.

## MP.1 integration rules

The caller probes both IDs on the named vaapivideo plugin. Use the same
native ABI and exact structure size and version. Initialize reserved fields
to zero. A false return invalidates the response. Accepted reserves an ID
in Opening. Reject a second launch as Busy. An ownership race after
acceptance becomes Failed with Busy. Check the actual regular file and
exclude playlist inputs in the provider before handing it to the player.

Opening becomes Playing on the first confirmed video presentation for
that request. Opening the container alone is insufficient. Pause and
resume alternate Paused and Playing. Trick play stays Playing. Positions
are media time and can decrease. EOF after presentation yields Ended,
explicit cancellation yields Stopped and errors yield Failed. An empty
input without a presented frame cannot succeed. Terminal results are
immutable. Discard delayed events for retired IDs.

Service launches suppress the native browser on every exit path. Preserve
the browser and SVDRP behaviour for other launches. Publish terminal status
after detaching the service control. The caller restores its saved selection
once on the main thread if still interested and no other UI or replay
owns the foreground. Never steal focus after another user action.
Invalidate pending IDs on provider shutdown or replacement.

Run from the repository root with assertions enabled.

```sh
g++ -std=c++20 -Wall -Wextra -Werror -pedantic tests/mediaplayer-service.cpp -o /tmp/mp1-contract
/tmp/mp1-contract
```

The test double simulates events and selected invalid inputs. Real file
checks, presentation evidence, locking and VDR control lifetime require MP.2.
SuiteOSD navigation requires MP.3.

## MP.0 observations on yaVDR

VDR 2.8.4, vaapivideo 1.12.0, SuiteOSD 0.9.70~dev. MKV and MP4 opened.
Corrupt and missing files failed asynchronously after SVDRP 900.
Two transport runs at b5b202a8 passed pause, resume, jumps, both trick
directions and two normal-speed intervals after each exit. An earlier
run acquired a marker only during diagnostics at 14 s. The longer
startup allowance at e954900c was tested locally. Track switching,
subtitles and the default-skin comparison remain unverified.

## Delivery and acceptance

| Step | Owner | Evidence required before moving on |
| --- | --- | --- |
| MP.0 Baseline | SuiteOSD tester | Run the same local sample via the native browser and SVDRP PLAY with the SuiteOSD skin. Record title, progress, pause, seek, audio, subtitles, stop and return to TV. Repeat with a missing file. |
| MP.1 Contract | Both maintainers | Agree on the two calls, busy policy and meaning of playing. Compile a standalone caller against the proposed header. |
| MP.2 Provider | vaapivideo fork | Reuse the existing launch and demux paths. Test null probes, invalid inputs, double start, active VDR replay, late failure, EOF, stop, stale IDs and teardown. Check normal browser and SVDRP playback for regressions. |
| MP.3 Consumer | SuiteOSD | Offer direct playback for an eligible local video only when supported. Preserve import, native recordings, mp3 and image_next. Restore selection on return. Test absent service, older plugin and another output device. |
| MP.4 Upstream review | Fork maintainer | Submit an isolated provider diff based on current upstream after approval. Include the small caller, test results and exact versions. Exclude unrelated fork patches. |
| MP.5 Optional extensions | Both maintainers | Evaluate playlists and IPTV VOD separately. Verify protocol restrictions, redirects, credential redaction, cancellation, unknown duration and non-seekable streams before enabling them. |

## First TV test report

Record VDR and plugin revisions, skin, input container and codecs, start
method, observed state sequence, remote actions and final screen. Use a
short local MKV with two audio tracks and subtitles, an MP4, a corrupt file
and a missing path. Compare the default skin and SuiteOSD with the same
inputs. Do not infer format support from the filename or a 900 reply.

No changes to live TV, timers, recording paths or IPTV channel handling.
Direct playback does not import, transcode, rename or delete the source.

## 2026-12-22: Upstream API hardware validation

The official MediaPlayer-Control-v1.0 and
MediaPlayer-Event-v1.0 interfaces replace the experimental
provider implementation.

Hardware validation on yaVDR / VDR 2.8.4 / Intel UHD 770:

- [x] Service discovery and 4480-byte ABI
- [x] Invalid structure size rejection
- [x] Status queries
- [x] H.264/AAC playback
- [x] Pause and resume
- [x] Absolute seek
- [x] Explicit stop
- [x] Event delivery
- [x] 24-bit FLAC playback
- [x] Natural EOF
- [x] returnPlugin callback
- [ ] SuiteOSD consumer integration
- [ ] Playlist and network stream validation
- [ ] Physical HDMI output validation
- [ ] Updated CI coverage for the official API

The previous experimental service headers and standalone
contract tests are retained for historical reference.
Their results do not validate the official upstream API.

Runtime test source:
tests/mediaplayer-upstream-runtime.cpp

Hardware evidence:
docs/testing/mediaplayer-upstream-20261222.md

## Optional bookmark notification (MP.7d)

MediaPlayer-Bookmark-v1.0 is a VDR service broadcast for a single local video.
It reports the bookmark decision already made by BuildBookmark at teardown.
No periodic query, new database, pathname, title or player-control ABI change.
Consumers must check the 16-byte size and correlate the nonzero session
with a previously acquired local file and current user context.
Position zero means no resume point, not necessarily EOF. Duration zero
means unknown. This is not a disk-write acknowledgement.

Delivery is best effort on the main thread, outside teardown locks.
At most eight pending decisions survive until the next hook. An earlier
Idle notification is possible and shutdown may prevent delivery.
A receiver must copy the payload synchronously and never modify it.
This local producer event is not an HTTP SSE message.

Standalone contract test: compile tests/mediaplayer-bookmark.cpp with
C++20 and pthread. Full plugin build and hardware acceptance pending.
