#!/usr/bin/env python3
"""web_speed.py --engine FILE --work DIR --rounds N NAME=RUNTIME...: what the loops of web-speed.livecodescript take in Chromium
with each of these web runtimes, page after page in turns."""
import argparse, os, shutil, statistics, sys, time
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'tools', 'ci'))
import web_check
from playwright.sync_api import sync_playwright

ap = argparse.ArgumentParser()
ap.add_argument('--engine', required=True); ap.add_argument('--work', required=True); ap.add_argument('--rounds', type=int, default=6)
ap.add_argument('runtimes', nargs='+'); args = ap.parse_args()
sites = {}
for item in args.runtimes:
    name, runtime = item.split('=', 1); work = os.path.join(os.path.abspath(args.work), name); shutil.rmtree(work, ignore_errors=True); os.makedirs(work)
    runtime = os.path.abspath(runtime); version, js, wasm, html = web_check.runtime_files(runtime)
    startup = web_check.deploy(os.path.abspath(args.engine), runtime, version, work, 300, kind='tests', script=os.path.join(HERE, 'web-speed.livecodescript'))
    site = os.path.join(work, 'site'); web_check.make_standalone(runtime, js, wasm, html, startup, site, title='Speed')
    server = web_check.make_server(site)
    sites[name] = ('http://127.0.0.1:%d/%s.html' % (server.server_address[1], web_check.STACK_NAME), server)
least = {n: {} for n in sites}; middle = {n: {} for n in sites}
with sync_playwright() as p:
    browser = p.chromium.launch()
    for turn in range(args.rounds):
        for name in (list(sites) if turn % 2 == 0 else list(sites)[::-1]):
            context = browser.new_context(viewport={'width': 800, 'height': 600}); page = context.new_page(); lines = []
            page.on('console', lambda m: lines.append(m.text)); page.on('pageerror', lambda e: lines.append('ERROR %s' % e))
            page.goto(sites[name][0]); end = time.time() + 240
            while time.time() < end and not any(x.startswith('SPEED END') or x.startswith('ERROR') for x in lines): page.wait_for_timeout(100)
            for x in lines:
                w = x.split()
                if x.startswith('SPEED KIND') and len(w) == 5:
                    least[name].setdefault(w[2], []).append(float(w[3])); middle[name].setdefault(w[2], []).append(float(w[4]))
                elif not x.startswith('SPEED'): print(name, x[:300])
            context.close()
    browser.close()
names = list(sites); first = names[0]
print('%-12s' % 'ms' + ''.join('%26s' % n for n in names))
for kind in least[first]:
    row = '%-12s' % kind
    for n in names:
        a, b = min(least[n].get(kind, [0])), statistics.median(middle[n].get(kind, [0]))
        fa, fb = min(least[first][kind]), statistics.median(middle[first][kind])
        row += '  %7.2f %7.2f %+5.1f%%' % (a, b, 100 * (statistics.median(least[n].get(kind, [0])) / statistics.median(least[first][kind]) - 1))
    print(row)
for n, (u, s) in sites.items(): s.shutdown()
