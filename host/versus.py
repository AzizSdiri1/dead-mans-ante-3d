#!/usr/bin/env python3
"""Whole online matches between two bots, each in its own process, through the real server and a bad network.
usage: host/versus.py [matches] [first seed] [picture dir]"""
import os, re, subprocess as sp, sys, concurrent.futures as cf
os.chdir(os.path.dirname(os.path.abspath(__file__)) + '/..'); N, S = [int(x) for x in (sys.argv[1:3] + ['4', '1'][len(sys.argv[1:3]):])]; D = sys.argv[3] if len(sys.argv) > 3 else None
def match(k):
    port = 7900 + k % 50; srv = sp.Popen([sys.executable, 'server/relay.py', '--quiet', '--port', str(port), '--delay', '40', '--jitter', '40', '--loss', '10']); exe = 'host/build/host_asan' if k % 2 else 'host/build/host'
    try:
        a = sp.Popen([exe, 'versus', 'Ada', str(k), f'127.0.0.1:{port}', '-'] + ([D + '/a'] if D else []), stdout=sp.PIPE, stderr=sp.STDOUT, text=True); first = a.stdout.readline(); code = first.split()[-1] if first.startswith('CODE') else None
        if not code: return k, [first + a.communicate()[0]], ''
        b = sp.Popen([exe, 'versus', 'Bob', str(k + 1000), f'localhost:{port}', code] + ([D + '/b'] if D else []), stdout=sp.PIPE, stderr=sp.STDOUT, text=True)
        with cf.ThreadPoolExecutor(2) as ex: oa, ob = ex.map(lambda p: p.communicate(timeout=80)[0], (a, b))
    finally:
        for p in ('a', 'b'):
            if p in locals(): locals()[p].kill()
        srv.kill()
    bad = [] if not a.returncode and not b.returncode else ['crash:\nA ' + oa[-900:] + '\nB ' + ob[-900:]]; get = lambda o, w: re.findall(rf'^{w} (.*)$', o, re.M)
    n = min(len(get(oa, 'LAP')), len(get(ob, 'LAP')))
    if get(oa, 'LAP')[:n] != get(ob, 'LAP')[:n]: bad.append('different bosses')
    n = min(len(get(oa, 'SHOP')), len(get(ob, 'SHOP')))
    if get(oa, 'SHOP')[:n] != get(ob, 'SHOP')[:n]: bad.append('different shops')
    f = lambda o: [re.match(r'(\d+) mine (\S+) his (\S+) result (\d)', x).groups() for x in get(o, 'DUEL')]; da, db = f(oa), f(ob); opp = {'2': '3', '3': '2', '4': '4', '-1': '-1'}
    if [(l, opp[r]) for l, m, h, r in da] != [(l, r) for l, m, h, r in db]: bad.append(f'duels disagree {da} {db}')
    ea, eb = get(oa, 'END'), get(ob, 'END')
    if ea and eb:
        wa, wb = ea[0].split(), eb[0].split()
        if {wa[1], wb[1]} != {'0', '1'} and (wa[1], wb[1]) != ('2', '2'): bad.append(f'who won? {ea} {eb}')
        if wa[3] != wb[5] or wa[5] != wb[3]: bad.append(f'lives differ {ea} {eb}')
    else: bad.append('no end')
    return k, bad, f'{len(da)} duels | {ea} | {eb}'
fails = 0
with cf.ThreadPoolExecutor(4) as ex:
    for k, bad, t in ex.map(match, range(S, S + N)): print(k, 'FAILED ' + '\n'.join(bad) if bad else 'ok', t, flush=True); fails += bool(bad)
sys.exit(fails > 0)
