# Upstream MediaPlayer API hardware validation

- Date: 2026-12-22
- Platform: yaVDR / Ubuntu Resolute
- VDR: 2.8.4
- GPU: Intel UHD 770
- Tested source: f4a31030a703b1969d19fb435336a1632764ccc6
- Upstream: dnehring7/vdr-plugin-vaapivideo@c404a34bfd82687a55238185f4e266d6cb64fdbc

## Service discovery and ABI

```text
[16862] MPAPI_TEST DISCOVERY=PASS ABI=4480 STATUS=PASS INVALID_SIZE=PASS RESULT=0 STATE=0 SESSION=0
```

## Video and transport

```text
[17155] MPAPI_TEST COMMAND=1 RESULT=0 ACCEPTED=YES
[17155] MPAPI_TEST EVENT state=1 kind=0 session=1 entry=1 position=0 duration=0
[17155] MPAPI_TEST EVENT state=2 kind=1 session=1 entry=1 position=1020 duration=30000
[17155] MPAPI_TEST VIDEO_PLAY=PASS
[17155] MPAPI_TEST COMMAND=3 RESULT=0 ACCEPTED=YES
[17155] MPAPI_TEST EVENT state=3 kind=1 session=1 entry=1 position=1020 duration=30000
[17155] MPAPI_TEST PAUSE=PASS
[17155] MPAPI_TEST COMMAND=4 RESULT=0 ACCEPTED=YES
[17155] MPAPI_TEST EVENT state=2 kind=1 session=1 entry=1 position=2020 duration=30000
[17155] MPAPI_TEST RESUME=PASS
[17155] MPAPI_TEST COMMAND=5 RESULT=0 ACCEPTED=YES
[17155] MPAPI_TEST SEEK=PASS POSITION=16020
[17155] MPAPI_TEST COMMAND=2 RESULT=0 ACCEPTED=YES
[17155] MPAPI_TEST EVENT state=0 kind=0 session=1 entry=0 position=0 duration=0
[17155] MPAPI_TEST STOP=PASS
[17155] MPAPI_TEST EVENTS=PASS COUNT=5
[17155] MPAPI_TEST FUNCTIONAL=PASS
```

## FLAC, natural EOF and return callback

```text
[17515] MPAPI_TEST EVENT state=1 kind=0 session=1 entry=1 position=0 duration=0
[17515] MPAPI_TEST EVENT state=2 kind=2 session=1 entry=1 position=990 duration=8000
[17515] MPAPI_TEST AUDIO_PLAY=PASS SESSION=1 DURATION=8000 POSITION=990
[17515] MPAPI_TEST EVENT state=1 kind=0 session=1 entry=1 position=0 duration=0
[17515] MPAPI_TEST EVENT state=0 kind=0 session=1 entry=0 position=0 duration=0
[17515] MPAPI_TEST NATURAL_EOF=PASS
[17515] MPAPI_TEST RETURN_CALLBACK=YES
[17515] MPAPI_TEST RETURN_PLUGIN=PASS
[17515] MPAPI_TEST AUDIO_FUNCTIONAL=PASS
```

Physical HDMI output was not measured.
Playlist, network stream and additional track controls remain unverified.
