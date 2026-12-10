#!/usr/bin/env python3
"""Summarize VAAPIVideo switch traces from an unfiltered VDR journal excerpt."""
import argparse
import re
import statistics
import sys

PREFIX = re.compile(r'vdr\[(\d+)\]:\s+\[\d+\]\s+(.*)')
SWITCH = re.compile(r'switching to channel (\d+)\s+.*\((.*)\)$')
SPLICE = re.compile(r'vaapivideo/device: channel switch started with ZapCache \((\d+) ms behind live\)')
TRACE = re.compile(r'vaapivideo/[^:]+: trace \+(\d+)ms (.*)')
MILESTONES = {
    'first keyframe PES': 'key_ms',
    'first frame committed to CRTC': 'picture_ms',
    'DAC running': 'audio_ms',
    'A/V locked': 'lock_ms',
}


def parse(lines):
    rows = []
    current = None
    pid = None
    for line in lines:
        prefix = PREFIX.search(line)
        if not prefix:
            continue
        next_pid, msg = prefix.groups()
        if pid != next_pid:
            current = None
            pid = next_pid
        match = SWITCH.fullmatch(msg)
        if match:
            current = {'channel': int(match[1]), 'name': match[2], 'delay_ms': None}
            rows.append(current)
            continue
        if current is None:
            continue
        match = SPLICE.fullmatch(msg)
        if match:
            current['delay_ms'] = int(match[1])
            continue
        match = TRACE.match(msg)
        if match:
            for prefix, key in MILESTONES.items():
                if match[2].startswith(prefix):
                    current.setdefault(key, int(match[1]))
    return rows


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('journal', nargs='?', default='-', help='journalctl output or - for stdin')
    args = ap.parse_args()
    if args.journal == '-':
        rows = parse(sys.stdin)
    else:
        with open(args.journal, encoding='utf-8', errors='replace') as source:
            rows = parse(source)
    if not rows:
        ap.error('no channel switches found')
    keys = list(MILESTONES.values())
    print('channel\tname\tsplice\tdelay_ms\t' + '\t'.join(keys))
    for row in rows:
        delay = row['delay_ms']
        values = [row['channel'], row['name'], 'yes' if delay is not None else 'not observed',
                  delay if delay is not None else '-', *(row.get(k, '-') for k in keys)]
        print('\t'.join(map(str, values)))
    for cached in (True, False):
        group = [r for r in rows if (r['delay_ms'] is not None) == cached]
        print(f"\nsplice={'yes' if cached else 'not observed'} switches={len(group)}")
        for key in keys + (['delay_ms'] if cached else []):
            values = [r[key] for r in group if r.get(key) is not None]
            if values:
                print(f'{key}: n={len(values)} mean={statistics.mean(values):.1f} median={statistics.median(values):.1f} min={min(values)} max={max(values)}')
            else:
                print(f'{key}: n=0')
    print('\nTimes are trace-relative, not remote-command-to-screen latency. Missing splice markers are not proof of no buffering in incomplete or filtered logs.')


if __name__ == '__main__':
    main()
