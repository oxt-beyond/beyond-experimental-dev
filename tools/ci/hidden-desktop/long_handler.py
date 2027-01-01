#!/usr/bin/env python3
"""For this branch only: what one handler that does not end keeps of each thing it does.

usage: long_handler.py ENGINE... (each beside the one before it)
"""
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
import window_leak_check as wlc  # noqa: E402

wlc.SCRIPT = os.path.join(HERE, 'long-handler.livecodescript')
TIMES = {'Window': 50, 'Unseen': 50, 'Picture': 50, 'Dialog': 50, 'Move': 200, 'Text': 200}


def main():
    with open(wlc.SCRIPT, encoding='utf-8') as f:
        things = [n for n in re.findall(r'^on thing(\w+)$', f.read(), re.M) if not n.endswith('Before')]
    for name in things:
        times = TIMES.get(name, 1000)
        line = '%-12s' % name
        for engine in sys.argv[1:]:
            counts, problem = wlc.rounds_of(engine, name, times, 4)
            if problem:
                line += '  | FAIL %s' % problem
                continue
            grows = wlc.growth(counts, times)
            more = sorted((n for n, g in grows.items() if g >= 0.5 and n != 'KB'), key=lambda n: -grows[n])
            line += '  | %+9.3f KB' % grows['KB'] + ''.join(', %s %+.1f' % (n, grows[n]) for n in more[:10])
        print(line, flush=True)


if __name__ == '__main__':
    main()
