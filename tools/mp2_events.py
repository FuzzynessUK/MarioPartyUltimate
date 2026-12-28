"""tools/mp2_events.ps1's other half: writes the events' requests one at a time and waits for each result."""
import sys, os, time
d, log, limit, chars, gap, events = sys.argv[1], sys.argv[2], float(sys.argv[3]), sys.argv[4], float(sys.argv[5]), sys.argv[6]
os.makedirs(d, exist_ok=True)
for f in ('request.txt', 'result.txt', 'events_done'):
    if os.path.exists(os.path.join(d, f)): os.remove(os.path.join(d, f))
t0 = time.time(); ch = [int(x) for x in chars.split(',')]
out = open(log, 'w')
def say(s): out.write('%6.1f %s\n' % (time.time() - t0, s)); out.flush()
time.sleep(4)
for k, e in enumerate(events.split()):
    story = {'o': 1000, 'e': 1200}.get(e[0], 0)  # o3 / e3: board 3's opening / ending
    # e3.2: ... won by player 2 (0..3), else by player 1
    p = [int(x) for x in e.split(':')] if not story else [int(e[1:].split('.')[0]), 0, 0, 0, 0]
    winner = int(e.split('.')[1]) if story and '.' in e else 1
    board, space, act, chain, index = p[:5]; cpu = p[5] if len(p) > 5 else 1
    if board < 0: continue
    q = [1400 + board] + ch + [cpu, 1, 1, 1] + [1] * 4 + [0] * 4 + [30, 25, 20, 15] + [1, 1, 0, 0] + [0]
    q += [77, space, act, 3, 20, 2, 3] + [chain] * 4 + [index, max(index - 1, 0), index + 1, 0] + [-1] * 4 + ([1] + [int(x) for x in os.environ['MPU_EVENT_WORDS'].split(',')] if 'MPU_EVENT_WORDS' in os.environ else [0] * 5)
    if story:
        q[0] = story + board
        if story == 1200: q[17:25] = [30, 25, 20, 15, 2, 3, 1, 0]; q[33:45] = [40, 10, 20, 0, 35, 60, 20, 15, 1, 2, 5, 0]
        if story == 1200 and winner != 1: q[21 + winner] = 9
    i = int(time.time() * 1000)
    res = os.path.join(d, 'result.txt')
    if os.path.exists(res): os.remove(res)
    open(os.path.join(d, 'request.tmp'), 'w').write(' '.join(map(str, [i] + q)) + '\n')
    os.replace(os.path.join(d, 'request.tmp'), os.path.join(d, 'request.txt'))
    s = time.time(); got = None
    while time.time() - s < limit:
        if os.path.exists(res):
            t = open(res).read().split()
            if t and int(t[0]) == i: got = [int(x) for x in t[1:]]; break
        time.sleep(0.1)
    if got is None: say('%s NO RESULT after %.0f s' % (e, limit)); break
    say('%s %.1f s coins %s stars %s at %s next %s item %s status %s words %s' % (e, time.time() - s, got[1:5], got[5:9],
        list(zip(got[9:13], got[13:17])), list(zip(got[17:21], got[21:25])), got[25:29], got[29:33], got[33:38]) if not story else
        '%s %.1f s coins %s then %s' % (e, time.time() - s, got[1:5], got[5:9]))
say('done'); open(os.path.join(d, 'events_done'), 'w').write('x')
