# Mediaplayer service roadmap

Discussion draft for vaapivideo 1.12.0. No new service is implemented yet.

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
Agree on names, ownership and state transitions before publishing a header.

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
