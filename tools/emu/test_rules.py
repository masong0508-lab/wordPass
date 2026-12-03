"""Deterministic rule tests on the real ROM through the poke channel (source/debug.c).
    python3 tools/emu/test_rules.py wordPass.nds [outdir]
Prints one PASS line per scenario and exits 0; a failing scenario prints FAIL and the
exit status is the number of failures. Screenshots land in outdir (default /tmp).
"""
import sys, os, traceback
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from wp import Emu, COLS, ROWS, EMPTY, TILE, BURN, HOLE, SECRET, ST_TITLE, ST_PLAY, ST_PASSED, ST_FAIL, ST_PAUSE, ST_OPTIONS, \
    FAIL_FIRE, FAIL_SCORCH, FAIL_WORDS, Keys, keymask, load_words, POKE_SPELL, ST_STATS, ST_GUIDE, POKE_GUIDENAV, \
    LANG_CODES, LANG_NAMES, REPO, ST_LANGPICK

rom = sys.argv[1]; out = sys.argv[2] if len(sys.argv) > 2 else '/tmp'
os.makedirs(out, exist_ok=True)  # fresh CI runners do not contain the output folder
e = Emu(rom)
e.run(10)                                 # a first frame, so the DBG mirror is valid even when WP_ONLY skips the early scenarios
e.set_tutor(1)                             # no guided first shelf: its prompts own the message line (the tutorial scenario switches it on)
fails = 0
C = 3   # the column every board scenario pokes
def opt_row_y(i): return 32 + 13 * i + 6        # a touch inside row i of the options list (fixed x: it never mirrors; nine rows 13 px apart from y 32)
OPT_BACK_Y = 161

ONLY = [k for k in os.environ.get('WP_ONLY', '').split('|') if k]   # development filter: run scenarios whose name has one of these

ran = 0         # scenarios executed: a filter that matches nothing must not read as a pass

def scenario(name):
    def deco(fn):
        global fails, ran
        if ONLY and not any(k in name for k in ONLY): return
        ran += 1
        try:
            fn(); print('PASS', name)
        except Exception as ex:
            fails += 1; print('FAIL', name, '-', ex); traceback.print_exc()
        sys.stdout.flush()
    return deco

def ensure_play():
    """Back to a calm play state from wherever the last scenario left the game (a fail with no
    bookmark left lands on the title, so this may take two steps)."""
    for _ in range(3):
        g = e.state()
        if g['state'] == ST_PLAY: break
        if g['state'] == ST_FAIL: e.run(60); e.tap(e.bx + 100, 100); e.run(150)
        elif g['state'] == ST_PASSED: e.run(40); e.tap(e.bx + 100, 100); e.run(200)
        elif g['state'] == ST_TITLE: e.start_classic()
        elif g['state'] == ST_PAUSE: e.press('START', settle=30)
        elif g['state'] == ST_OPTIONS: e.press('B', settle=30)
        elif g['state'] == ST_GUIDE: e.press('B', settle=30)
    g = e.state(); assert g['state'] == ST_PLAY, f'not in play: state {g["state"]}'
    e.press('Y', settle=5)
    e.set_heat(0); e.set_burn(0, 99)          # no spontaneous ignition, no fire advance on submits
    e.set_turn(0)                             # no overtime heat
    for c in range(COLS):
        for r in range(ROWS):
            if g['cell'][c][r][1] == BURN: e.set_cell(c, r, TILE, 'e')

def pause_rows():
    """The pause menu's rows for the current mode (Daily has no RESTART). GUIDE is HOW TO PLAY."""
    return ['RESUME', 'GUIDE', 'QUIT'] if e.state()['mode'] == 1 else ['RESUME', 'RESTART', 'GUIDE', 'QUIT']

def pause_do(name, settle=30):
    """From play: open the pause menu, walk the d-pad to the row `name` and press A (twice for RESTART and
    QUIT, which ask for a second activation)."""
    e.press('START', settle=10)
    for _ in range(pause_rows().index(name)): e.press('DOWN', settle=3)
    if name == 'RESUME': e.press('A', settle=settle); return
    e.press('A', settle=3); e.press('A', settle=settle)

def to_title():
    """Pause menu, QUIT TO TITLE (from play, or whatever state) back to the title screen."""
    ensure_play()
    pause_do('QUIT')
    g = e.state(); assert g['state'] == ST_TITLE, f'pause menu QUIT did not quit: state {g["state"]}'

def fresh_shelf():
    """Pause menu, RESTART SHELF: a fresh random board (no holes, nothing revealed),
    with the shelf's own fire settings. A restart costs a bookmark, so the run is topped up first."""
    ensure_play()
    e.set_lives(3)
    pause_do('RESTART', settle=150)
    g = e.state(); assert g['state'] == ST_PLAY and g['turn'] == 0, f'restart: state {g["state"]} turn {g["turn"]}'
    return g

def clear_shelf():
    """Peel every pass letter in order (a perfect pass) with the fire held off, then tap through
    the results card. Returns the state at the start of the next shelf."""
    g = e.state(); assert g['state'] == ST_PLAY, f'clear_shelf: state {g["state"]}'
    shelf, n = g['shelf'], g['passLen']
    for i in range(1, n + 1):
        e.set_heat(0); e.set_turn(0); e.set_burn(0, 99)
        g = e.state()
        for c, r in e.burn_cells(g): e.set_cell(c, r, TILE, 'e')
        c, r = e.secret_cells(g)[i]
        assert g['cell'][c][r][1] == TILE, f'shelf {shelf} secret {i} at {(c, r)} is {g["cell"][c][r]}'
        e.peel(c, r)
        g = e.state(); assert g['state'] in (ST_PLAY, ST_PASSED), f'shelf {shelf} peel {i}: state {g["state"]} fail {g["fail"]}'
    assert g['state'] == ST_PASSED and g['found'] == [1] * n, f'shelf {shelf} not cleared: {g["state"]} {g["found"]}'
    e.run(40); e.tap(e.bx + 100, 100); e.run(20)
    g = e.state(); assert g['state'] == ST_PLAY and g['shelf'] == shelf + 1, f'after shelf {shelf}: state {g["state"]} shelf {g["shelf"]}'
    return g

def secret_rows(g): return [r for c in range(COLS) for r in range(ROWS) if g['back'][c][r]]

def col(g, c): return [g['cell'][c][r][1] for r in range(ROWS)]

def topmost_tile_row(g, c):
    for r in range(ROWS):
        if g['cell'][c][r][1] == TILE: return r
    return -1

def play_turn(pick):
    """One word chosen by pick(words, g); returns (g_before, word, path, g_after) or None."""
    g0 = e.state()
    ws = e.find_words(g0)
    if not ws: return None
    word, path = pick(ws, g0)
    e.chain(path); e.press('A')
    g1 = e.state()
    assert g1['lastWord'] == word or g1['state'] != ST_PLAY, f'{word} did not score: last {g1["lastWord"]!r}'
    return g0, word, path, g1

def shortest(ws, g): return min(ws, key=lambda w: len(w[0]))
def longest_fire_aware(ws, g):
    """Longest word, but a word through the lowest flame first when the shelf is burning."""
    burning = e.burn_cells(g)
    if burning:
        low = max(r for _, r in burning)
        through = [w for w in ws if any((c, r) in w[1] for (c, r) in burning if r == low)]
        if not through: through = [w for w in ws if any(cell in w[1] for cell in burning)]
        if through: return max(through, key=lambda w: len(w[0]))
    return max(ws, key=lambda w: len(w[0]))

# ---- title and startup -------------------------------------------------------------
@scenario('title ignores a tap outside the buttons and CLASSIC still starts')
def _():
    e.run(200)
    e.tap(160, 180); e.run(20)
    assert e.state()['state'] == ST_TITLE, 'a stray title tap started a game'
    e.tap(52, 147); e.run(150)
    assert e.state()['state'] == ST_PLAY, 'CLASSIC did not start'

@scenario('play runs at 60 fps with the poke channel in debugSync')
def _():
    fps = e.fps(); assert fps == 120, f'{fps}/120'

# ---- fire ------------------------------------------------------------------------------
@scenario('fire falls through a hole onto a tile')
def _():
    ensure_play()
    e.set_cell(C, 0, BURN, 'a'); e.set_cell(C, 1, HOLE); e.set_cell(C, 2, TILE, 'b')
    e.fire_step(); g = e.state()
    assert g['cell'][C][2] == (1, BURN), f'flame did not land on the tile: {col(g, C)}'
    assert g['cell'][C][1][1] == HOLE, 'the hole was overwritten'
    assert g['cell'][C][0][1] == TILE, 'the vacated top cell did not refill'
    assert g['fail'] == 0
    e.shot(f'{out}/rules_chimney.png')

@scenario('fire blocked by a diamond stays above it (through a hole)')
def _():
    ensure_play()
    e.set_cell(C, 0, TILE, 'e'); e.set_cell(C, 1, BURN, 'a'); e.set_cell(C, 2, HOLE); e.set_cell(C, 3, SECRET, 'b')
    e.fire_step(); g = e.state()
    assert col(g, C)[:4] == [TILE, BURN, HOLE, SECRET], f'column changed: {col(g, C)}'
    assert g['scorched'][C][2] == 0 and g['fail'] == 0
    e.set_cell(C, 1, TILE, 'e'); e.set_cell(C, 2, TILE, 'e'); e.set_cell(C, 3, TILE, 'e')

@scenario('a column poked to B,H,S keeps the hole at state 3 after a word is submitted')
def _():
    ensure_play()
    e.set_cell(C, 0, BURN, 'a'); e.set_cell(C, 1, HOLE); e.set_cell(C, 2, SECRET, 'b')
    e.set_burn(0, 1)                                   # the fire advances on this turn
    g = e.state(); ws = e.find_words(g, avoid={(C, r) for r in range(ROWS)})
    assert ws, 'no word away from the poked column'
    e.chain(ws[0][1]); before = g['score']; e.press('A')
    g = e.state(); assert g['score'] > before, f'{ws[0][0]} did not score'
    assert g['cell'][C][1][1] == HOLE, f'hole lost: {col(g, C)}'
    assert g['cell'][C][0][1] == BURN and g['cell'][C][2][1] == SECRET, f'column changed: {col(g, C)}'
    e.set_burn(0, 99)
    for r in range(3): e.set_cell(C, r, TILE, 'e')

@scenario('scorching a secret: fail 2, msg SCORCHED, PASS DESTROYED card')
def _():
    ensure_play()
    e.set_cell(C, 0, BURN, 'a'); e.set_cell(C, 1, TILE, 'b'); e.set_back(C, 1, 1)
    # frame-exact peel: L held, stylus down on the gem, step until the state flips
    e.hold('L', True); e.emu.input.touch_set_pos(*e.center(C, 1)); e.run(3)
    e.emu.input.touch_release()          # peel on release
    seen = None
    for i in range(10):
        e.run(1); g = e.state()
        if g['state'] == ST_FAIL: seen = g; break
    e.hold('L', False)
    assert seen, 'peel did not end the run'
    assert seen['fail'] == FAIL_SCORCH, f'fail {seen["fail"]}'
    assert seen['peels'] >= 1 and seen['turn'] == 1, f'the fatal peel is a turn: peels {seen["peels"]} turns {seen["turn"]}'
    assert seen['msg'] == 'SCORCHED', f'msg {seen["msg"]!r} on the fail frame'
    assert seen['cell'][C][1][1] == HOLE and seen['scorched'][C][1] == 1
    e.run(40); e.shot(f'{out}/rules_scorched.png')

# ---- words -----------------------------------------------------------------------------
@scenario('OUT OF WORDS: all-x board, one plain peel gives fail 3')
def _():
    ensure_play()
    e.set_features(shuffles=0)                 # no re-deal left: a dead board ends the shelf (the next scenarios test the re-deal)
    for c in range(COLS):
        for r in range(ROWS): e.set_cell(c, r, TILE, 'x')
    g = e.state()
    plain = [(c, r) for c in range(COLS) for r in range(ROWS) if not g['back'][c][r]]
    c, r = plain[len(plain) // 2]
    e.peel(c, r); g = e.state()
    assert g['fail'] == FAIL_WORDS, f'fail {g["fail"]} msg {g["msg"]!r}'
    assert g['state'] == ST_FAIL
    assert all(g['cell'][cc][rr][0] == 23 for cc in range(COLS) for rr in range(ROWS) if (cc, rr) != (c, r)), 'letters refilled'
    e.shot(f'{out}/rules_outofwords.png')

@scenario('SHUFFLE: a dead board is re-dealt once a shelf (+3 heat), the second dead board ends the shelf')
def _():
    ensure_play()
    e.set_features(shuffles=1, hints=2)
    g = e.state(); thr = g['heatThreshold']
    for c in range(COLS):
        for r in range(ROWS): e.set_cell(c, r, TILE, 'x')
    g = e.state()
    plain = [(c, r) for c in range(COLS) for r in range(ROWS) if not g['back'][c][r]]
    c, r = plain[len(plain) // 2]
    e.peel(c, r); g = e.state()
    assert g['state'] == ST_PLAY and g['fail'] == 0, f'the first dead board ended the shelf: state {g["state"]} fail {g["fail"]}'
    assert g['shuffles'] == 0, f'shuffles left {g["shuffles"]}'
    assert thr > 4 and g['heat'] == 1 + 3, f'heat {g["heat"]} (meter {thr}): a peel (1) and the shuffle (3) must both show, exactly'
    letters = {g['cell'][cc][rr][0] for cc in range(COLS) for rr in range(ROWS) if g['cell'][cc][rr][1] == TILE}
    assert len(letters) > 3, f'the gems were not re-dealt: letters {sorted(letters)}'
    assert g['cell'][c][r][1] == HOLE, 'the peeled cell is still a hole'
    assert g['msg'].startswith('NO WORDS: GEMS SHUFFLED'), f'message {g["msg"]!r}'
    assert g['callout'] == 'SHUFFLE!', f'callout {g["callout"]!r}'
    assert e.find_words(g), 'the re-deal left no word on the board'
    e.shot(f'{out}/rules_shuffle.png')
    e.run(20)
    for cc in range(COLS):
        for rr in range(ROWS):
            if e.state()['cell'][cc][rr][1] == TILE: e.set_cell(cc, rr, TILE, 'x')
    g = e.state()
    plain = [(cc, rr) for cc in range(COLS) for rr in range(ROWS) if g['cell'][cc][rr][1] == TILE and not g['back'][cc][rr]]
    e.peel(*plain[len(plain) // 2]); g = e.state()
    assert g['state'] == ST_FAIL and g['fail'] == FAIL_WORDS, f'the second dead board: state {g["state"]} fail {g["fail"]}'
    e.run(60)

@scenario('COMBO: words in a row without a peel pay +10% more each (to +50%), the panel and callout show it, a peel resets it')
def _():
    ensure_play()
    e.set_features(shuffles=1, hints=2, combo=0)
    scores = []
    for k in range(4):
        e.set_cell(C, 1, TILE, 'b'); e.set_cell(C, 2, TILE, 'e'); e.set_cell(C, 3, TILE, 'd')
        e.set_cell(C, 5, TILE, 'e'); e.set_cell(C, 6, TILE, 'e'); e.set_cell(C, 7, TILE, 'e')
        e.set_heat(0); e.set_burn(0, 99); e.set_turn(0)
        g = e.state()
        e.chain([(C, 1), (C, 2), (C, 3)])
        g = e.state(); preview = g['chainScore']
        before = g['score']
        e.press('A'); g = e.state()
        assert g['lastWord'] == 'bed', f'{g["lastWord"]!r}'
        gained = g['score'] - before
        want = e.word_score('bed', repeat=(k > 0), combo=k)
        assert gained == want == preview, f'word {k + 1}: gained {gained} preview {preview} want {want}'
        scores.append(gained); assert g['combo'] == k + 1, f'combo {g["combo"]}'
        if k == 2: assert g['callout'] == 'COMBO X3!', f'callout {g["callout"]!r}'
        e.run(10)
    def lit_in_row():
        px = e.pixels(); X0 = 4 if e.bx else 176
        return sum(1 for y in range(192 + 84, 192 + 92) for x in range(X0, X0 + 76) if sum(px[x, y]) > 120)
    e.set_features(shuffles=1, hints=2, combo=0); e.run(3)
    quiet = lit_in_row()
    e.set_features(shuffles=1, hints=2, combo=6)
    e.run(3); e.shot(f'{out}/rules_combo_panel.png')
    g = e.state(); assert g['combo'] == 6
    marked = lit_in_row()
    assert quiet < 5 and marked > 25, f'the COMBO X6 marker is not on the panel (lit pixels {quiet} -> {marked})'
    peel_c, peel_r = next((c, r) for c in range(COLS) for r in range(ROWS) if e.state()['cell'][c][r][1] == TILE and not e.state()['back'][c][r])
    e.peel(peel_c, peel_r); g = e.state()
    assert g['combo'] == 0 and g['bestCombo'] >= 4, f'after a peel: combo {g["combo"]} best {g["bestCombo"]}'

@scenario('STREAK: pass letters found by consecutive peels pay 100 x shelf more per step (three steps at most), a hole resets it, a word does not; pips and marker on the panel')
def _():
    g = fresh_shelf(); e.set_heat(0); e.set_burn(0, 99); e.set_turn(0)
    shelf, n = g['shelf'], g['passLen']; secrets = e.secret_cells(g)
    X0 = 4 if e.bx else 176
    def pips():
        px = e.pixels()
        return [sum(1 for y in range(192 + 38, 192 + 41) for x in range(X0 + i * 8, X0 + i * 8 + 6) if sum(px[x, y]) > 300) >= 15 for i in range(4)]
    def marker():
        px = e.pixels(); return sum(1 for y in range(192 + 84, 192 + 92) for x in range(X0, X0 + 76) if sum(px[x, y]) > 120)
    def peel_hit(i):
        e.set_heat(0); s0 = e.state()['score']; e.peel(*secrets[i]); g1 = e.state()
        return g1, g1['score'] - s0
    assert pips() == [False] * 4 and g['hitStreak'] == 0, f'a fresh shelf shows no streak: pips {pips()} streak {g["hitStreak"]}'
    g1, d = peel_hit(1)
    assert g1['hitStreak'] == 1 and g1['lastStreakBonus'] == 0 and d == 100 * shelf, f'first letter: streak {g1["hitStreak"]} bonus {g1["lastStreakBonus"]} score +{d}'
    assert pips() == [True, False, False, False] and marker() < 5, f'one pip and no marker after one letter: {pips()} {marker()}'
    g1, d = peel_hit(2)
    assert g1['hitStreak'] == 2 and g1['lastStreakBonus'] == 100 * shelf and d == 100 * shelf + 100 * shelf, f'second letter in a row: streak {g1["hitStreak"]} bonus {g1["lastStreakBonus"]} score +{d}'
    assert pips() == [True, True, False, False] and marker() > 25, f'two pips and the marker: {pips()} {marker()}'
    # a word between peels does not break it: spell BED in a column that hides no pass letter
    cc = next(c for c in range(COLS) if not any(g1['back'][c][r] for r in range(1, 4)))
    e.set_cell(cc, 1, TILE, 'b'); e.set_cell(cc, 2, TILE, 'e'); e.set_cell(cc, 3, TILE, 'd'); e.set_heat(0)
    e.chain([(cc, 1), (cc, 2), (cc, 3)]); e.press('A'); g1 = e.state()
    assert g1['lastWord'] == 'bed' and g1['hitStreak'] == 2 and g1['combo'] == 1, f'a word keeps the streak: {g1["lastWord"]!r} streak {g1["hitStreak"]} combo {g1["combo"]}'
    # the cap: the sixth letter in a row pays the same three steps as the fourth
    e.set_streak(5)
    if n > 3:
        g1, d = peel_hit(3)
        assert g1['hitStreak'] == 6 and g1['lastStreakBonus'] == 300 * shelf and d == 100 * shelf + 300 * shelf, f'capped: streak {g1["hitStreak"]} bonus {g1["lastStreakBonus"]} score +{d}'
        assert pips() == [True] * 4, f'four gold pips at the cap: {pips()}'
    # a plain hole ends it
    g1 = e.state()
    plain = next((c, r) for c in range(COLS) for r in range(ROWS) if g1['cell'][c][r][1] == TILE and not g1['back'][c][r])
    e.set_heat(0); e.peel(*plain); g1 = e.state()
    assert g1['hitStreak'] == 0 and g1['lastStreakBonus'] == 0 and g1['bestHitStreak'] >= 6, f'a hole ends the streak: {g1["hitStreak"]} best {g1["bestHitStreak"]}'
    assert pips() == [False] * 4, f'the pips go out with the streak: {pips()}'
    e.shot(f'{out}/rules_streak_panel.png')

@scenario('HINT: SELECT shows a word with the ghost drag, costs one of two hints a shelf, stops at the first touch')
def _():
    ensure_play()
    e.set_features(shuffles=1, hints=2)
    e.press('SELECT', settle=4); g = e.state()
    assert g['hints'] == 1 and g['hintReq'] == 1 and g['cue'] == 1 and g['hintLen'] >= 3, f'hints {g["hints"]} req {g["hintReq"]} cue {g["cue"]} len {g["hintLen"]}'
    assert g['msg'] == 'HINT: 1 LEFT', f'msg {g["msg"]!r}'
    e.run(40); e.shot(f'{out}/rules_hint.png')
    e.tap(e.bx + 100, 100); e.run(4)           # touching the board hides it
    g = e.state(); assert g['hintReq'] == 0 and g['cue'] == 0, f'after a touch: req {g["hintReq"]} cue {g["cue"]}'
    e.press('Y', settle=4)
    e.press('SELECT', settle=4); g = e.state(); assert g['hints'] == 0, f'second hint: {g["hints"]}'
    e.run(200); g = e.state(); assert g['hintReq'] == 0 and g['cue'] == 0, 'the hint plays once and ends'
    e.press('SELECT', settle=4); g = e.state()
    assert g['hints'] == 0 and g['msg'] == 'NO HINTS LEFT' and g['cue'] == 0, f'no hints left: {g["hints"]} {g["msg"]!r}'
    # a fresh shelf has two again
    fresh_shelf(); g = e.state(); assert g['hints'] == 2 and g['shuffles'] == 1, f'fresh shelf: hints {g["hints"]} shuffles {g["shuffles"]}'

@scenario('HINT: ten idle seconds offer one (once a shelf), and the offer costs nothing')
def _():
    ensure_play()
    e.set_features(shuffles=1, hints=2)
    e.run(620); g = e.state()
    assert g['msg'] == 'STUCK? PRESS SELECT FOR A HINT', f'idle offer {g["msg"]!r}'
    assert g['hints'] == 2, f'the offer cost a hint: {g["hints"]}'
    e.run(200)
    g = e.state(); assert g['state'] == ST_PLAY

@scenario('twin ignition: with all eight in eight a spawn lights two columns, with none one')
def _():
    ensure_play()
    for tw, want in ((8, 2), (0, 1)):
        e.set_features(shuffles=1, hints=2, combo=0, twin=tw)
        for c in range(COLS):
            for r in range(ROWS):
                if e.state()['cell'][c][r][1] == BURN: e.set_cell(c, r, TILE, 'e')
        for c in range(COLS): e.set_cell(c, 0, HOLE)
        e.set_cell(C, 1, TILE, 'b'); e.set_cell(C, 2, TILE, 'e'); e.set_cell(C, 3, TILE, 'd')
        g = e.state(); e.set_heat(g['heatThreshold'] - 1); e.set_burn(0, 99)
        e.chain([(C, 1), (C, 2), (C, 3)]); e.press('A'); g = e.state()
        burns = e.burn_cells(g)
        assert len(burns) == want and all(r == 1 for _, r in burns), f'twin {tw}: flames {burns} (want {want} in row 1)'
        for c in range(COLS): e.set_cell(c, 0, TILE, 'e')
        for c, r in burns: e.set_cell(c, r, TILE, 'e')

@scenario('Qu + I + Z scores quiz')
def _():
    ensure_play()
    e.set_cell(C, 0, TILE, 'q'); e.set_cell(C, 1, TILE, 'i'); e.set_cell(C, 2, TILE, 'z')
    e.run(10)
    path = [(C, 0), (C, 1), (C, 2)]
    e.chain(path); g = e.state()
    assert g['chain'] == path, f'chain {g["chain"]}'
    before = g['score']; e.press('A'); g = e.state()
    assert g['lastWord'] == 'quiz' and g['score'] > before, f'{g["lastWord"]!r} {g["score"]}'

@scenario('chain backtracking')
def _():
    ensure_play()
    for r in range(4): e.set_cell(C, r, TILE, 'e')
    e.run(10)
    e.chain([(C, 0), (C, 1), (C, 2)], release=False)
    assert e.state()['chainLen'] == 3
    e.chain([(C, 1)], release=False); g = e.state()
    assert g['chain'] == [(C, 0), (C, 1)], f'backtrack: {g["chain"]}'
    e.chain([(C, 0)], release=False); g = e.state()
    assert g['chain'] == [(C, 0)], f'second backtrack: {g["chain"]}'
    e.chain([(C, 1), (C, 2), (C, 3)], release=False)
    e.chain([(C, 1)], release=False); g = e.state()          # a held jump two gems back retraces the gems it crosses
    assert g['chain'] == [(C, 0), (C, 1)], f'retrace: {g["chain"]}'
    e.emu.input.touch_release(); e.run(3); e.press('Y', settle=5)

@scenario('shatter shards after an all-vowel word are ruby-dominant')
def _():
    ensure_play()
    e.set_cell(C, 0, TILE, 'e'); e.set_cell(C, 1, TILE, 'a'); e.set_cell(C, 2, TILE, 'u')
    e.run(30)
    e.chain([(C, 0), (C, 1), (C, 2)])
    assert e.state()['chainLen'] == 3
    x0, y0, x1, y1 = e.cell_rect(C, 2)       # the bottom gem: its slot stays free of refills for ~10 frames
    def sample():
        px = e.pixels(); ruby = blue = 0
        for y in range(y0, y1):
            for x in range(x0, x1):
                R, G, B = [v >> 3 for v in px[x, y]]
                if R >= 27 and B <= 20 and G <= 16: ruby += 1          # ruby shard
                elif B >= 24 and R <= 16 and G <= 22: blue += 1        # sapphire
        return ruby, blue
    k = keymask(Keys.KEY_A); e.emu.input.keypad_add_key(k)
    best = (0, 0)
    for f in range(6):
        e.run(1)
        if f == 1: e.emu.input.keypad_rm_key(k)
        s = sample()
        if s[0] > best[0]: best = s; e.shot(f'{out}/rules_shards.png')
    e.run(40)
    g = e.state(); assert g['lastWord'] == 'eau', f'eau did not score: {g["lastWord"]!r}'
    assert best[0] >= 16 and best[0] > 3 * best[1], f'ruby {best[0]} blue {best[1]} pixels'

# ---- turns, heat and refills (item 06) ---------------------------------------------------
@scenario('overtime: a 7-letter word at turn 30 still heats the shelf')
def _():
    ensure_play()
    for r, ch in enumerate('letters'): e.set_cell(C, r, TILE, ch)
    e.run(10); e.set_turn(30)
    h0 = e.state()['heat']
    e.chain([(C, r) for r in range(7)]); e.press('A'); g = e.state()
    assert g['lastWord'] == 'letters', f'last word {g["lastWord"]!r}'
    assert g['turn'] == 31 and g['overtime'] == 1, f'turn {g["turn"]} overtime {g["overtime"]}'
    assert g['heat'] >= h0 + 1, f'heat {h0} -> {g["heat"]}: no overtime heat'
    e.set_turn(0)

@scenario('fire spawns on the topmost gem: holes across row 0, the flame lands in row 1, heat resets')
def _():
    ensure_play()
    for c in range(COLS): e.set_cell(c, 0, HOLE)
    e.set_cell(C, 1, TILE, 'b'); e.set_cell(C, 2, TILE, 'e'); e.set_cell(C, 3, TILE, 'd')
    g = e.state(); e.set_heat(g['heatThreshold'] - 1); e.run(5)
    e.chain([(C, 1), (C, 2), (C, 3)]); e.press('A'); g = e.state()
    assert g['lastWord'] == 'bed' and g['state'] == ST_PLAY, f'{g["lastWord"]!r} state {g["state"]} fail {g["fail"]}'
    burns = e.burn_cells(g)
    want = 2 if g['twinEighths'] >= 1 and g['ignitions'] == 0 else 1     # the first ignition of a shelf is a twin whenever the shelf has any twin share
    assert len(burns) == want and all(r == 1 for _, r in burns), f'flames {burns} (want {want} in row 1)'
    assert g['heat'] == 0, f'heat {g["heat"]} after the spawn'
    assert all(g['cell'][c][0][1] == HOLE for c in range(COLS)), 'a hole was overwritten'
    e.shot(f'{out}/rules_spawn_row1.png')
    for c in range(COLS): e.set_cell(c, 0, TILE, 'e')
    for c, r in burns: e.set_cell(c, r, TILE, 'e')

@scenario('gems refill under a hole and never paint over it while falling')
def _():
    ensure_play()
    e.set_back(C, 0, 0)
    for r in range(4): e.set_cell(C, r, TILE, 'e')
    e.run(5); e.peel(C, 0); g = e.state()
    assert g['cell'][C][0][1] == HOLE and g['turn'] == 1, f'peel: {col(g, C)} turn {g["turn"]}'
    e.set_cell(C, 1, TILE, 'b'); e.set_cell(C, 2, TILE, 'e'); e.set_cell(C, 3, TILE, 'd'); e.run(20)
    x0, y0, x1, y1 = e.cell_rect(C, 0)
    def grab():
        px = e.pixels(); return {(x, y): px[x, y] for y in range(y0, y1) for x in range(x0, x1)}
    ref = grab()
    def longest_run(cur):
        worst = 0
        for y in range(y0, y1):
            run = 0
            for x in range(x0, x1):
                digit = x0 + 9 <= x <= x0 + 16 and y0 + 7 <= y <= y0 + 16   # the blinking back number
                if cur[x, y] != ref[x, y] and not digit: run += 1; worst = max(worst, run)
                else: run = 0
        return worst
    e.chain([(C, 1), (C, 2), (C, 3)])
    k = keymask(Keys.KEY_A); e.emu.input.keypad_add_key(k)
    worst = (0, -1)
    for f in range(16):
        e.run(1)
        if f == 1: e.emu.input.keypad_rm_key(k)
        if f == 2: e.shot(f'{out}/rules_hole_refill.png')
        run = longest_run(grab())
        if run > worst[0]: worst = (run, f)
    e.run(60); g = e.state()
    assert g['lastWord'] == 'bed', f'bed did not score: {g["lastWord"]!r}'
    assert col(g, C)[:4] == [HOLE, TILE, TILE, TILE], f'column after the refill: {col(g, C)}'
    assert worst[0] < 12, f'a gem painted over the hole: {worst[0]} px run on frame {worst[1]}'

@scenario('ten plain peels: ten turns, ten heat (or the flame it lit)')
def _():
    ensure_play()
    g = e.state(); thr = g['heatThreshold']
    done = 0
    for c in range(COLS):
        for r in (ROWS - 1, ROWS - 2):
            if done >= 10: break
            g = e.state()
            if g['cell'][c][r][1] != TILE or g['back'][c][r]: continue
            e.peel(c, r); done += 1
            g = e.state(); assert g['state'] == ST_PLAY, f'peel {done} ended the run: fail {g["fail"]}'
    g = e.state()
    assert done == 10 and g['turn'] == 10, f'{done} peels, turn {g["turn"]}'
    assert g['heat'] >= min(10, thr) - 1 or e.burn_cells(g), f'heat {g["heat"]} and no flame after ten peels'
    e.shot(f'{out}/rules_ten_peels.png')

@scenario('short words burn the shelf down within 60 turns; flames light the topmost gem and creep one row per step')
def _():
    fresh_shelf()
    e.set_burn(0, 99)                          # phase 1: still fire, check where new flames appear
    spawns = 0
    for t in range(24):
        res = play_turn(shortest)
        assert res, 'no words'
        g0, word, path, g1 = res
        if g1['state'] != ST_PLAY: break
        if g1['heat'] == 0:                    # a word adds heat, so 0 means a flame was lit
            new = [cell for cell in e.burn_cells(g1) if cell not in e.burn_cells(g0)]
            assert new, f'heat reset without a new flame on turn {g1["turn"]}'
            for c, r in new:
                above = [g1['cell'][c][rr][1] for rr in range(r)]
                assert TILE not in above, f'flame at ({c},{r}) is not the topmost gem: {above}'
            spawns += 1
    assert spawns >= 2, f'only {spawns} spawns in 24 short words'
    g = e.state(); assert g['state'] == ST_PLAY, f'phase 1 ended the run: fail {g["fail"]}'
    # phase 2: the shelf's own pace from a clean board; the lowest flame drops at most one row a turn
    g = fresh_shelf(); e.set_burn(0, g['burnEvery'])
    log = []
    for t in range(60):
        res = play_turn(shortest)
        if not res: break
        g0, word, path, g1 = res
        low0, low1 = e.lowest_fire_row(g0), e.lowest_fire_row(g1)
        log.append((g1['turn'], word, g1['heat'], low1))
        assert low1 <= low0 + 1, f'turn {g1["turn"]}: lowest flame {low0} -> {low1} ({word})'
        if g1['state'] != ST_PLAY: break
    g = e.state()
    print('   burn log:', ' '.join(f'{t}:{w}/h{h}/f{l}' for t, w, h, l in log))
    assert g['state'] == ST_FAIL and g['fail'] == FAIL_FIRE, f'state {g["state"]} fail {g["fail"]} after {g["turn"]} turns'
    assert g['turn'] <= 60
    e.shot(f'{out}/rules_burned_down.png')

@scenario('long words through the flames survive 30 turns')
def _():
    g = fresh_shelf(); e.set_burn(0, g['burnEvery'])
    for t in range(30):
        res = play_turn(longest_fire_aware)
        assert res, f'no words on turn {t}'
        g = res[3]
        assert g['state'] == ST_PLAY, f'turn {g["turn"]}: fail {g["fail"]} after {res[1]}'
    g = e.state()
    assert g['turn'] >= 30 and g['state'] == ST_PLAY, f'turn {g["turn"]} state {g["state"]}'
    print(f'   survived: turn {g["turn"]} heat {g["heat"]} flames {e.burn_cells(g)} score {g["score"]}')
    e.shot(f'{out}/rules_survived.png')

# ---- scoring (item 07) --------------------------------------------------------------------
def calm():
    """A fresh shelf with the fire held still (fresh_shelf restores the shelf's own settings)."""
    g = fresh_shelf(); e.set_heat(0); e.set_burn(0, 99); return g

def spell(path, settle=50):
    """Chain `path`, read the preview, press A; returns (preview, gain, g_after)."""
    e.chain(path); g0 = e.state()
    assert g0['chainLen'] == len(path), f'chain {g0["chain"]} for {path}'
    preview = g0['chainScore']
    e.press('A', settle=settle); g1 = e.state()
    return preview, g1['score'] - g0['score'], g1

@scenario('chainScore previews the exact gain for five words (one through a flame); ledger line stays in rows 137..143')
def _():
    calm()
    e.set_cell(C, 0, BURN, 'b'); e.set_cell(C, 1, TILE, 'e'); e.set_cell(C, 2, TILE, 'd'); e.run(5)
    spelled = []
    for i in range(5):
        e.set_heat(0)
        g = e.state(); ws = e.find_words(g)
        if i == 0: ws = [w for w in ws if (C, 0) in w[1]]
        assert ws, f'no word on turn {i}'
        word, path = ws[0]
        burn = any(g['cell'][c][r][1] == BURN for c, r in path)
        diamonds = sum(g['cell'][c][r][1] == SECRET for c, r in path)
        want = e.word_score(word, burn=burn, diamonds=diamonds, repeat=word in spelled[-8:], combo=i)     # the i-th word in a row without a peel carries the combo bonus
        preview, gain, g1 = spell(path)
        assert g1['lastWord'] == word, f'{word} did not score: {g1["lastWord"]!r}'
        assert preview == gain == want, f'{word}: preview {preview} gain {gain} want {want} (burn {burn} diamonds {diamonds})'
        if i == 0: assert burn and g1['msg'] != 'AGAIN', 'first word did not go through the flame'
        spelled.append(word)
    g = e.state(); assert g['ledgerN'] == 5, f'ledgerN {g["ledgerN"]}'
    assert g['chainScore'] == 0, 'preview with no chain'
    e.shot(f'{out}/rules_ledger.png')
    px = e.pixels(); bad = []; lit = 0
    for y in range(126, 150):
        for x in range(10, 225):
            if x % 8 == 4 and y % 8 == 4: continue           # the accent dot grid
            if sum(px[x, y]) > 60:
                if 137 <= y <= 143: lit += 1
                else: bad.append((x, y))
    assert lit > 40, f'no ledger text in rows 137..143 ({lit} px)'
    assert not bad, f'{len(bad)} lit pixels outside rows 137..143 near the ledger, first {bad[:3]}'

@scenario('a word through a revealed pass letter: PASS LINK! and x1.5')
def _():
    g = calm()
    e.set_back(C, 0, 1); e.peel(C, 0); g = e.state()
    assert g['cell'][C][0][1] == SECRET and g['found'][0] == 1, f'peel: {col(g, C)} found {g["found"]}'
    gem = e.letter(g['cell'][C][0])
    if e.words is None: e.words = load_words()
    word = next(w for w in sorted(e.words) if w.startswith(gem) and len(w) == len(gem) + 2 and 'q' not in w[len(gem):])
    e.set_cell(C, 1, TILE, word[len(gem)]); e.set_cell(C, 2, TILE, word[len(gem) + 1]); e.run(5)
    preview, gain, g1 = spell([(C, 0), (C, 1), (C, 2)])
    want = e.word_score(word, diamonds=1)
    assert g1['lastWord'] == word, f'{word} did not score: {g1["lastWord"]!r}'
    assert preview == gain == want == e.word_score(word) * 3 // 2, f'{word}: preview {preview} gain {gain} want {want}'
    assert g1['callout'] == 'PASS LINK!', f'pass-link callout {g1["callout"]!r}'
    assert g1['cell'][C][0][1] == SECRET, 'the diamond was cleared by the word'

@scenario('the same word twice: AGAIN and exactly half')
def _():
    calm()
    for r, ch in enumerate('bed'): e.set_cell(C, 1 + r, TILE, ch)
    e.run(5)
    p1, gain1, g1 = spell([(C, 1), (C, 2), (C, 3)])
    assert g1['lastWord'] == 'bed' and p1 == gain1 == e.word_score('bed'), f'first bed: {p1} {gain1} {g1["lastWord"]!r}'
    e.set_heat(0)
    for r, ch in enumerate('bed'): e.set_cell(C, 1 + r, TILE, ch)
    e.run(5)
    p2, gain2, g2 = spell([(C, 1), (C, 2), (C, 3)], settle=10)
    assert g2['msg'] == 'AGAIN', f'msg {g2["msg"]!r}'
    assert p2 == gain2 == e.word_score('bed', repeat=True, combo=1) and e.word_score('bed', repeat=True) == gain1 // 2, f'second bed: preview {p2} gain {gain2}, first {gain1}'      # exactly half, plus the second word's combo bonus
    assert g2['ledgerN'] == 2
    e.run(40)

@scenario('perfect pass: only the secrets peeled gives kind 2, +400 per shelf and the speed bonus')
def _():
    g = calm(); score0 = g['score']; shelf = g['shelf']; n = g['passLen']
    for i in range(1, n + 1):
        e.set_heat(0); g = e.state()
        c, r = e.secret_cells(g)[i]
        assert g['cell'][c][r][1] == TILE, f'secret {i} at {(c, r)} is {g["cell"][c][r]}'
        e.peel(c, r)
    g = e.state()
    assert g['state'] == ST_PASSED and g['peels'] == n, f'state {g["state"]} peels {g["peels"]} fail {g["fail"]}'
    shelfB, speed, peelB, kind = e.pass_bonus(shelf, g['turn'], g['peels'], n)
    assert kind == 2 and g['passBonusKind'] == 2 and g['peelBonus'] == 400 * shelf and g['speedBonus'] == speed, \
        f'kind {g["passBonusKind"]} peel {g["peelBonus"]} speed {g["speedBonus"]} (want {speed})'
    want = 100 * n * shelf + Emu.streak_total(shelf, n) + shelfB + speed + peelB      # every peel found a letter: the whole pass is one streak
    assert g['score'] - score0 == want, f'pass paid {g["score"] - score0}, want {want}'
    e.run(40); e.shot(f'{out}/rules_perfect.png')
    fps = e.fps(); assert fps >= 118, f'results fps {fps}/120'

# ---- content and progression (item 08) ---------------------------------------------------
@scenario('eight CLASSIC taps at different title spots give at least two shelf-1 passes, all 4-letter BINDERY')
def _():
    passes = set()
    for i in range(8):
        to_title(); e.run(3 + 7 * i)
        e.tap(e.bx + 24 + i * 8, 136 + i * 2); e.run(150)
        g = e.state()
        assert g['state'] == ST_PLAY and g['mode'] == 0, f'tap {i}: state {g["state"]} mode {g["mode"]}'
        assert g['passTheme'] == 0 and g['passLen'] == 4 and g['lives'] == 3 and g['twist'] == 0, \
            f'tap {i}: pass {g["pass"]!r} theme {g["passTheme"]} lives {g["lives"]} twist {g["twist"]}'
        passes.add(g['pass'])
    print('   shelf-1 passes:', sorted(passes))
    assert len(passes) >= 2, f'eight starts gave one pass: {passes}'

@scenario('30 Classic boards: at least 25% vowels and at most three of J/Q/X/Z')
def _():
    worst_v, worst_r = 1.0, 0
    for i in range(30):
        g = fresh_shelf()
        v, rare, n = e.letter_mix(g)
        assert v * 4 >= n, f'board {i}: {v} vowels of {n} ({g["pass"]})'
        assert rare <= 3, f'board {i}: {rare} rare letters'
        worst_v = min(worst_v, v / n); worst_r = max(worst_r, rare)
    print(f'   worst vowel share {worst_v:.2f}, most rare letters {worst_r}')

@scenario('two Daily starts: identical letters, back layer and pass; no twist')
def _():
    boards = []
    for k in range(2):
        to_title(); e.start_daily()
        g = e.state(); assert g['state'] == ST_PLAY and g['mode'] == 1, f'daily {k}: state {g["state"]} mode {g["mode"]}'
        boards.append(g)
    a, b = boards
    assert a['pass'] == b['pass'] and a['back'] == b['back'], f'pass {a["pass"]}/{b["pass"]}'
    assert [[x[0] for x in col] for col in a['cell']] == [[x[0] for x in col] for col in b['cell']], 'letters differ'
    assert a['twist'] == 0 and 5 <= a['passLen'] <= 7 and a['dailySeed'] == b['dailySeed'], f'twist {a["twist"]} len {a["passLen"]}'
    print('   daily', a['dailySeed'], a['pass'], 'theme', a['passTheme'])

@scenario('Daily refills are identical whatever the frame gap between words (run(5) vs run(90))')
def _():
    def daily_run(gap):
        to_title(); e.start_daily()
        log = []
        for i in range(4):
            e.run(gap)
            g = e.state(); assert g['state'] == ST_PLAY, f'gap {gap} word {i}: state {g["state"]} fail {g["fail"]}'
            ws = e.find_words(g); assert ws, 'no words'
            word, path = ws[0]
            e.chain(path); e.press('A', settle=50)
            g = e.state(); assert g['lastWord'] == word, f'gap {gap}: {word} did not score ({g["lastWord"]!r})'
            log.append((word, [[x for x in col] for col in g['cell']], g['heat'], e.burn_cells(g)))
        return log
    a, b = daily_run(5), daily_run(90)
    for i, (wa, wb) in enumerate(zip(a, b)):
        assert wa[0] == wb[0], f'word {i}: {wa[0]} vs {wb[0]}'
        assert wa[1] == wb[1], f'refill after word {i} ({wa[0]}) differs'
        assert wa[2:] == wb[2:], f'heat/fire after word {i} differ: {wa[2:]} vs {wb[2:]}'
    print('   daily words:', [w for w, _, _, _ in a])

@scenario('shelf 4 twist (message, holes or depth), then shelf 12: Lockdown tier 2 with the pass in rows 5..7')
def _():
    to_title(); e.start_classic()
    g = e.state(); assert g['shelf'] == 1 and g['lives'] == 3
    for _ in range(3): g = clear_shelf()
    assert g['shelf'] == 4 and g['twist'] in (1, 2, 3) and g['turn'] == 0, f'shelf {g["shelf"]} twist {g["twist"]} turn {g["turn"]}'
    name = {1: 'INK SPILL', 2: 'DAMP', 3: 'BURIED'}[g['twist']]
    assert g['msg'] == f'SHELF 4: {name}', f'intro msg {g["msg"]!r}'
    assert g['passTheme'] == 3, f'shelf 4 theme {g["passTheme"]}'
    e.run(20); e.shot(f'{out}/rules_twist_shelf4.png')
    holes = [(c, r) for c in range(COLS) for r in range(ROWS) if g['cell'][c][r][1] == HOLE]
    if g['twist'] == 1:
        assert len(holes) == 3 and all(g['back'][c][r] == 0 and 2 <= r <= 6 for c, r in holes), f'INK SPILL holes {holes}'
        assert g['passLen'] == 5
    elif g['twist'] == 3:
        assert min(secret_rows(g)) >= 5 and g['passLen'] == 6, f'BURIED rows {secret_rows(g)} len {g["passLen"]}'
        assert not holes
    else:
        assert g['burnEvery'] == 2 and g['heatThreshold'] == 6 and g['passLen'] == 5 and not holes, f'DAMP {g["burnEvery"]} {g["heatThreshold"]}'
    e.run(140); g = e.state()
    expl = {1: 'HOLES ON THE BOARD, WORK AROUND THEM', 2: 'SLOWER FIRE, BUT A SHORTER METER', 3: 'ONE LETTER LONGER, LOW DOWN'}[g['twist']][:31]
    assert g['msg'] == expl, f'the twist explanation follows the banner: {g["msg"]!r}'
    e.run(150); g = e.state()
    assert g['msg'] == f'TALES: FIND THE {g["passLen"]}-LETTER PASS', f'queued intro {g["msg"]!r}'
    print('   shelf 4:', name, g['pass'])
    twists = {}
    while g['shelf'] < 12:
        g = clear_shelf()
        if g['twist']: twists[g['shelf']] = g['twist']
        else: assert g['shelf'] % 3 != 1, f'shelf {g["shelf"]} has no twist'
    assert g['shelf'] == 12 and g['lockdown'] == 1 and g['lockTier'] == 2 and g['twist'] == 0, f'shelf 12: lock {g["lockdown"]} tier {g["lockTier"]} twist {g["twist"]}'
    assert min(secret_rows(g)) >= 5, f'shelf 12 secret rows {secret_rows(g)}'
    assert g['passTheme'] == 11 and g['passLen'] == 7, f'shelf 12 pass {g["pass"]!r} theme {g["passTheme"]}'
    assert g['lives'] == 3, f'lives {g["lives"]} after a clean climb'
    print('   twists on the way:', twists, 'shelf 12 pass', g['pass'])
    e.run(30); e.shot(f'{out}/rules_shelf12.png')
    fps = e.fps(); assert fps == 120, f'shelf 12 fps {fps}/120'

@scenario('bookmarks: a pause restart costs one and is refused on the last; three fails read 2, 1, 0 then the title')
def _():
    to_title(); e.start_classic()
    assert e.state()['lives'] == 3
    for want in (2, 1):
        pause_do('RESTART', settle=150)
        g = e.state(); assert g['state'] == ST_PLAY and g['lives'] == want and g['turn'] == 0, f'restart: state {g["state"]} lives {g["lives"]}'
    e.press('START', settle=10); e.press('DOWN', settle=3); e.press('A', settle=20)
    g = e.state(); assert g['state'] == ST_PAUSE and g['lives'] == 1 and g['msg'] == 'LAST BOOKMARK' and g['pauseArm'] == 0, f'refusal: state {g["state"]} lives {g["lives"]} msg {g["msg"]!r}'
    e.shot(f'{out}/rules_last_bookmark.png')
    e.press('START', settle=30); assert e.state()['state'] == ST_PLAY
    to_title(); e.start_classic()
    games0 = e.state()['statGames']
    for want in (2, 1, 0):
        g = e.state(); assert g['state'] == ST_PLAY and g['shelf'] == 1 and g['lives'] == want + 1
        e.set_features(shuffles=0)
        for c in range(COLS):
            for r in range(ROWS): e.set_cell(c, r, TILE, 'x')
        g = e.state()
        plain = [(c, r) for c in range(COLS) for r in range(ROWS) if not g['back'][c][r]]
        e.peel(*plain[len(plain) // 2]); g = e.state()
        assert g['state'] == ST_FAIL and g['fail'] == FAIL_WORDS and g['lives'] == want, f'fail: state {g["state"]} lives {g["lives"]}'
        assert g['statGames'] == games0 + (1 if want == 0 else 0), f'games played {g["statGames"]} (was {games0}) after fail with {want} left'
        e.run(60)
        if want == 1: e.shot(f'{out}/rules_fail_bookmarks.png')
        e.tap(e.bx + 100, 100); e.run(150)
        g = e.state()
        if want: assert g['state'] == ST_PLAY and g['lives'] == want, f'retry {want}: state {g["state"]} lives {g["lives"]}'
        else: assert g['state'] == ST_TITLE, f'third fail tap: state {g["state"]}'

# ---- persistence, Daily rules and the ledger (item 09) -------------------------------------
MODS = ['STANDARD', 'EMBER', 'DEEP', 'LONG']
def daily_draw(d, k):      # the guide's date mix (board.c dailyDraw)
    x = (d + k * 0x9E3779B9) & 0xFFFFFFFF
    x ^= x >> 16; x = (x * 0x7feb352d) & 0xFFFFFFFF
    x ^= x >> 15; x = (x * 0x846ca68b) & 0xFFFFFFFF
    x ^= x >> 16
    return x
def daily_mod(d): return daily_draw(d, 0) >> 30
def date_with_mod(mod, start=20270401):
    d = start
    while daily_mod(d) != mod: d += 1
    return d

def force_fail():
    """Every gem an x and one plain peel: OUT OF WORDS, deterministically (the shelf's re-deal is spent first)."""
    e.set_features(shuffles=0)
    for c in range(COLS):
        for r in range(ROWS): e.set_cell(c, r, TILE, 'x')
    g = e.state()
    plain = [(c, r) for c in range(COLS) for r in range(ROWS) if not g['back'][c][r]]
    e.peel(*plain[len(plain) // 2])
    g = e.state(); assert g['state'] == ST_FAIL and g['fail'] == FAIL_WORDS, f'force_fail: state {g["state"]} fail {g["fail"]}'
    e.run(60)
    return g

def force_pass():
    """Peel the pass in order with the fire held off: a perfect pass, stopping at the results card."""
    g = e.state(); n = g['passLen']
    for i in range(1, n + 1):
        e.set_heat(0); e.set_turn(0); e.set_burn(0, 99)
        g = e.state()
        for c, r in e.burn_cells(g): e.set_cell(c, r, TILE, 'e')
        c, r = e.secret_cells(g)[i]
        e.peel(c, r)
    g = e.state(); assert g['state'] == ST_PASSED, f'force_pass: state {g["state"]} fail {g["fail"]}'
    e.run(40)
    return g

def leave_result():
    e.tap(e.bx + 100, 100); e.run(30)
    g = e.state(); assert g['state'] == ST_TITLE, f'tap on a Daily result card: state {g["state"]}'
    return g

def daily_title(day, played=0, last=0, streak=0):
    """Title screen with the DS clock at `day` and the Daily records set; returns the state."""
    e.set_clock(day); e.set_daily(played, last, streak); e.run(70)
    g = e.state(); assert g['state'] == ST_TITLE and g['clockOk'] == 1 and g['dailySeed'] == day, f'daily_title: {g["state"]} {g["dailySeed"]}'
    return g

def tap_daily(wait=150):
    e.tap(e.bx + 120, 147); e.run(wait)

@scenario('Daily: one scored attempt (words counted, fail recorded), then PRACTICE records nothing')
def _():
    to_title()
    day = 20270310
    daily_title(day)
    e.shot(f'{out}/rules_daily_fresh_title.png')
    g0 = e.state(); words0, games0 = g0['statWords'], g0['statGames']
    tap_daily(30)
    g = e.state()
    assert g['state'] == ST_PLAY and g['mode'] == 1 and g['practice'] == 0 and g['dailySeed'] == day, f'daily start: {g["state"]} practice {g["practice"]}'
    assert g['dailyPlayed'] == day, f'the attempt is spent at once: dailyPlayed {g["dailyPlayed"]}'
    assert g['dailyMod'] == daily_mod(day), f'modifier {g["dailyMod"]} want {daily_mod(day)}'
    assert g['msg'] == f'ONE TRY TODAY: {MODS[daily_mod(day)]}', f'start msg {g["msg"]!r}'
    e.run(120)
    r = play_turn(shortest); assert r, 'no word to spell'
    g = e.state(); assert g['statWords'] == words0 + 1, f'scored Daily word counted: {g["statWords"]} (was {words0})'
    e.press('START', settle=10)
    g = e.state(); assert g['state'] == ST_PAUSE and pause_rows() == ['RESUME', 'GUIDE', 'QUIT'], f'Daily pause: state {g["state"]} rows {pause_rows()}'
    e.press('DOWN', settle=3); assert e.state()['pauseRow'] == 1, 'Daily pause: DOWN goes to HOW TO PLAY'
    e.press('DOWN', settle=3); assert e.state()['pauseRow'] == 2, 'Daily pause: DOWN goes to QUIT'
    e.press('DOWN', settle=3); assert e.state()['pauseRow'] == 0, 'Daily pause has no RESTART row: DOWN wraps to RESUME'
    e.shot(f'{out}/rules_daily_pause.png')
    e.press('START', settle=30); assert e.state()['state'] == ST_PLAY
    score = e.state()['score']
    g = force_fail()
    assert g['statGames'] == games0 + 1 and g['streak'] == 1 and g['dailyLast'] == day, f'record: games {g["statGames"]} streak {g["streak"]} last {g["dailyLast"]}'
    assert g['dailyLastScore'] == score, f'last score {g["dailyLastScore"]} want {score}'
    leave_result()
    g = daily_title(day, played=day, last=day, streak=1)
    e.shot(f'{out}/rules_daily_practice_title.png')
    # the second run today is practice: same board, announced, never recorded
    words1, games1, last1 = g['statWords'], g['statGames'], g['dailyLastScore']
    tap_daily(30)
    g = e.state()
    assert g['state'] == ST_PLAY and g['practice'] == 1 and g['msg'] == 'PRACTICE RUN: NOT SCORED', f'practice: {g["state"]} {g["practice"]} {g["msg"]!r}'
    e.run(120)
    r = play_turn(shortest); assert r, 'no word to spell'
    g = e.state(); assert g['statWords'] == words1, f'a practice word was counted: {g["statWords"]} (was {words1})'
    e.shot(f'{out}/rules_daily_practice_play.png')
    force_fail(); leave_result()
    g = e.state()
    assert g['statGames'] == games1 and g['streak'] == 1 and g['dailyLastScore'] == last1 and g['dailyLast'] == day, \
        f'practice recorded: games {g["statGames"]} streak {g["streak"]} last score {g["dailyLastScore"]}'

@scenario('Daily streak: next day +1 (results card shows it), a skipped day or a date in the past resets to 1')
def _():
    to_title()
    d1, d2, d4 = 20270310, 20270311, 20270314
    daily_title(d2, played=d1, last=d1, streak=1)
    tap_daily()
    g = e.state(); assert g['practice'] == 0 and g['dailyPlayed'] == d2, f'next day starts scored: practice {g["practice"]}'
    games0 = g['statGames']
    g = force_pass()
    assert g['streak'] == 2 and g['dailyLast'] == d2 and g['statGames'] == games0 + 1, f'next day: streak {g["streak"]} games {g["statGames"]}'
    e.shot(f'{out}/rules_daily_result_streak.png')
    leave_result()
    daily_title(d2, played=d2, last=d2, streak=2); e.shot(f'{out}/rules_daily_title_streak.png')
    # a practice pass the same day: the card says so and nothing changes
    tap_daily()
    g = force_pass(); assert g['practice'] == 1
    e.shot(f'{out}/rules_daily_result_practice.png')
    leave_result()
    g = e.state(); assert g['streak'] == 2 and g['statGames'] == games0 + 1, f'practice pass recorded: streak {g["streak"]}'
    # two days missed
    daily_title(d4, played=d2, last=d2, streak=2); tap_daily(); force_fail(); leave_result()
    g = e.state(); assert g['streak'] == 1 and g['dailyLast'] == d4, f'missed days: streak {g["streak"]} last {g["dailyLast"]}'
    # the clock moves back before the last scored date: that date is behind the record, so it is practice and records nothing
    daily_title(d1, played=d2, last=d4, streak=5); tap_daily()
    g = e.state(); assert g['practice'] == 1, f'a date before the last scored one must be practice: {g["practice"]}'
    force_fail(); leave_result()
    g = e.state(); assert g['streak'] == 5 and g['dailyLast'] == d4, f'clock set back: streak {g["streak"]} last {g["dailyLast"]} (nothing recorded)'
    # the clock set back and forward again does not re-open a played date
    daily_title(d4, played=d1, last=d4, streak=5); tap_daily()
    g = e.state(); assert g['practice'] == 1, f'the last scored date must stay played after the clock was set back: {g["practice"]}'
    pause_do('QUIT')
    # walking away from a scored Daily forfeits it: the score so far stands and the attempt stays spent
    daily_title(d2, played=d1, last=d1, streak=1); tap_daily()
    assert e.state()['practice'] == 0
    pause_do('QUIT')
    g = e.state(); assert g['state'] == ST_TITLE and g['dailyPlayed'] == d2 and g['dailyLast'] == d2 and g['streak'] == 2, \
        f'quit Daily: {g["state"]} played {g["dailyPlayed"]} last {g["dailyLast"]} streak {g["streak"]}'

@scenario('records: the best Daily is one all-time record (a later, lower Daily changes neither it nor NEW BEST), a failed shelf with a bookmark left records nothing')
def _():
    to_title()
    dA, dB, dC = 20270320, 20270321, 20270322
    def scored_daily(day, score, last):
        daily_title(day, played=last, last=last, streak=1); tap_daily(30)
        g = e.state(); assert g['state'] == ST_PLAY and g['practice'] == 0, f'scored Daily {day}: state {g["state"]} practice {g["practice"]}'
        e.run(120); e.set_score(score)
        g = force_fail(); r = e.records(); leave_result()
        return g, r
    top = e.records()['bestDaily'] + 3775          # earlier scenarios may already have left a record
    g, r = scored_daily(dA, top, 0)
    assert r['bestDaily'] == top and g['newBest'] == 1, f'first Daily: best {r["bestDaily"]} newBest {g["newBest"]}'
    base = r['bestDaily']; baseDate = r['bestDailyDate']
    g, r = scored_daily(dB, 100, dA)
    assert r['bestDaily'] == base and r['bestDailyDate'] == baseDate, f'a lower Daily overwrote the record: {r["bestDaily"]} on {r["bestDailyDate"]} (was {base} on {baseDate})'
    assert g['newBest'] == 0, 'a lower Daily flashed NEW BEST'
    assert r['dailyLastScore'] == 100, f'the last score is still kept: {r["dailyLastScore"]}'
    g, r = scored_daily(dC, 0, dB)
    assert r['bestDaily'] == base and r['bestDailyDate'] == baseDate and g['newBest'] == 0, f'a zero-point Daily changed the record: {r}'
    g, r = scored_daily(dC + 1, base + 500, dC)
    assert r['bestDaily'] == base + 500 and r['bestDailyDate'] == dC + 1 and g['newBest'] == 1, f'a better Daily must take the record and its date: {r} newBest {g["newBest"]}'
    # Classic: a shelf failed with a bookmark left is retried from its start score, so it records nothing
    ensure_play(); fresh_shelf(); e.set_lives(3)
    bc0 = e.records()['bestClassic']
    e.set_score(bc0 + 5000)
    g = force_fail()
    assert g['lives'] == 2, f'the failed shelf costs a bookmark: lives {g["lives"]}'
    assert e.records()['bestClassic'] == bc0 and g['newBest'] == 0, f'a rolled-back fail credited the record: {e.records()["bestClassic"]} (was {bc0}) newBest {g["newBest"]}'
    e.tap(e.bx + 100, 100); e.run(150)
    g = e.state(); assert g['state'] == ST_PLAY and g['score'] < bc0 + 5000, f'retry: state {g["state"]} score {g["score"]}'
    # the last bookmark: the run is over and the score counts
    e.set_lives(1); e.set_score(bc0 + 5000)
    g = force_fail()
    assert e.records()['bestClassic'] == bc0 + 5000 and g['newBest'] == 1, f'the last-bookmark fail must record: {e.records()["bestClassic"]} newBest {g["newBest"]}'
    e.tap(e.bx + 100, 100); e.run(150)

@scenario('Daily needs a real clock: tap and SELECT are ignored with SET THE DS CLOCK FOR DAILY')
def _():
    to_title()
    e.set_clock(19990101); e.run(70)
    g = e.state(); assert g['state'] == ST_TITLE and g['clockOk'] == 0, f'clock: {g["state"]} ok {g["clockOk"]}'
    e.shot(f'{out}/rules_daily_noclock_title.png')
    e.tap(e.bx + 120, 147, settle=10)
    g = e.state(); assert g['state'] == ST_TITLE and g['msg'] == 'SET THE DS CLOCK FOR DAILY', f'tap: {g["state"]} {g["msg"]!r}'
    e.run(6); e.shot(f'{out}/rules_daily_noclock_msg.png')
    e.run(150); assert e.state()['msg'] == '', 'the clock message should fade'
    e.press('SELECT', settle=10)
    g = e.state(); assert g['state'] == ST_TITLE and g['msg'] == 'SET THE DS CLOCK FOR DAILY', f'SELECT: {g["state"]} {g["msg"]!r}'
    g0 = e.state()
    e.run(200)
    e.tap(e.bx + 52, 147); e.run(150)
    assert e.state()['state'] == ST_PLAY and e.state()['mode'] == 0, 'Classic must not depend on the clock'
    to_title()
    e.set_clock(0); e.run(70)
    assert e.state()['clockOk'] == 1, 'the real clock should be accepted again'

@scenario('Daily modifiers: STANDARD, EMBER (meter 9, fire every turn), DEEP (pass in rows 5..7), LONG (7-letter pass)')
def _():
    to_title()
    for mod in range(4):
        day = date_with_mod(mod)
        daily_title(day)
        e.shot(f'{out}/rules_daily_mod_{MODS[mod].lower()}_title.png')
        e.set_daily(day, 0, 0)
        tap_daily()
        g = e.state()
        assert g['state'] == ST_PLAY and g['practice'] == 1 and g['dailyMod'] == mod, f'{MODS[mod]}: state {g["state"]} mod {g["dailyMod"]}'
        if mod == 0: assert g['heatThreshold'] == 6 and g['burnEvery'] == 2, f'STANDARD: {g["heatThreshold"]}/{g["burnEvery"]}'
        if mod == 1: assert g['heatThreshold'] == 9 and g['burnEvery'] == 1, f'EMBER: {g["heatThreshold"]}/{g["burnEvery"]}'
        if mod == 2: assert min(secret_rows(g)) >= 5 and g['heatThreshold'] == 9 and g['burnEvery'] == 1, f'DEEP rows {secret_rows(g)}'
        if mod == 3: assert 6 <= g['passLen'] <= 8 and g['heatThreshold'] == 8 and g['burnEvery'] == 2, f'LONG: pass {g["pass"]!r} meter {g["heatThreshold"]} every {g["burnEvery"]}'
        print(f'   {day} {MODS[mod]}: {g["pass"]} theme {g["passTheme"]} len {g["passLen"]}')
        e.run(40); e.shot(f'{out}/rules_daily_mod_{MODS[mod].lower()}_play.png')
        to_title()
    e.set_clock(0); e.set_daily(0, 0, 0)

@scenario('THE LEDGER: X and a tap on the BEST line open it, B / X / any tap close it; OPTIONS and CLASSIC unaffected')
def _():
    to_title()
    g = e.state(); assert g['statWords'] > 0 and g['statGames'] > 0, 'earlier scenarios should have left some stats'
    e.press('X', settle=20)
    g = e.state(); assert g['state'] == ST_STATS, f'X: state {g["state"]}'
    e.shot(f'{out}/rules_ledger.png')
    fps = e.fps(); assert fps == 120, f'ledger fps {fps}/120'
    e.press('B', settle=20); assert e.state()['state'] == ST_TITLE, 'B did not leave the ledger'
    e.press('X', settle=20); e.press('X', settle=20); assert e.state()['state'] == ST_TITLE, 'X did not leave the ledger'
    e.tap(e.bx + 86, 185); assert e.state()['state'] == ST_STATS, 'tap on the BEST line did not open the ledger'
    e.tap(e.bx + 20, 20); assert e.state()['state'] == ST_TITLE, 'a tap did not leave the ledger'
    e.tap(e.bx + 86, 150, settle=10); assert e.state()['state'] == ST_TITLE, 'a tap between the buttons opened something'
    e.tap(e.bx + 86, 178); g = e.state(); assert g['state'] == ST_OPTIONS, f'OPTIONS (to y 179) lost to the ledger: {g["state"]}'
    e.press('B', settle=30); assert e.state()['state'] == ST_TITLE
    e.tap(e.bx + 86, 181); assert e.state()['state'] == ST_STATS, 'y 181 should be the ledger'
    e.press('B', settle=20)
    e.tap(e.bx + 52, 147); e.run(150); assert e.state()['state'] == ST_PLAY, 'CLASSIC no longer starts'

# ---- options and the left-hand title --------------------------------------------------
@scenario('options HAND row: optRow 3, hand flips; left-hand title keeps the top screen inside its frame')
def _():
    ensure_play()
    pause_do('QUIT')
    assert e.state()['state'] == ST_TITLE, 'the pause menu did not quit to the title'
    e.tap(86, 170); e.run(10)
    g = e.state(); assert g['state'] == ST_OPTIONS and g['optRow'] == 0, f'options: {g["state"]} {g["optRow"]}'
    e.tap(130, opt_row_y(3)); e.run(10)           # rows are 13 px apart from y 32: HAND is row 3 (the right half steps forward)
    g = e.state(); assert g['optRow'] == 3, f'optRow {g["optRow"]}'
    assert g['settings']['hand'] == 1, 'HAND did not flip'
    e.set_hand(True)
    e.tap(86, OPT_BACK_Y); e.run(30)              # BACK: the options list never mirrors, so it is where it was
    g = e.state(); assert g['state'] == ST_TITLE and g['optRow'] == 3, f'back: {g["state"]} {g["optRow"]}'
    e.shot(f'{out}/rules_lefthand_title.png')
    px = e.pixels()
    lit = [(y, px[250, y]) for y in range(60, 151) if sum(px[250, y]) > 48]
    assert not lit, f'top screen column 250 has {len(lit)} lit pixels, first {lit[0]}'
    e.tap(e.bx + 52, 147); e.run(150)
    assert e.state()['state'] == ST_PLAY, 'mirrored CLASSIC did not start'

@scenario('options SPELLING row: BOTH -> AMERICAN -> BRITISH -> BOTH, and the screen shows each')
def _():
    ensure_play()
    pause_do('QUIT')
    assert e.state()['state'] == ST_TITLE, 'the pause menu did not quit to the title'
    e.tap(e.bx + 86, 170); e.run(10)
    g = e.state(); assert g['state'] == ST_OPTIONS and g['spelling'] == 0, f'options: {g["state"]} spelling {g["spelling"]}'
    seen = []
    for i in range(3):
        e.tap(130, opt_row_y(7)); e.run(10)              # SPELLING is row 7; the right half steps forward
        g = e.state(); assert g['optRow'] == 7, f'optRow {g["optRow"]}'
        seen.append(g['spelling'])
        e.shot(f'{out}/rules_options_spelling_{g["spelling"]}.png')
    assert seen == [1, 2, 0], f'spelling cycle {seen}'
    e.tap(40, opt_row_y(7)); e.run(10)                    # the left half steps back: BOTH -> BRITISH
    assert e.state()['spelling'] == 2, 'the left half of the row should step back'
    e.tap(40, opt_row_y(7)); e.run(10); assert e.state()['spelling'] == 1
    e.tap(40, opt_row_y(7)); e.run(10); assert e.state()['spelling'] == 0
    e.tap(86, OPT_BACK_Y); e.run(30)
    assert e.state()['state'] == ST_TITLE, 'BACK did not leave the options'

@scenario('poke channel sets SPELLING (the rejection rules themselves are in make check)')
def _():
    to_title(); e.start_classic()
    g = e.state(); assert g['state'] == ST_PLAY
    e.poke(POKE_SPELL, 1); e.run(4)
    assert e.state()['spelling'] == 1, 'POKE_SPELL did not set AMERICAN'
    e.poke(POKE_SPELL, 0); e.run(4)
    assert e.state()['spelling'] == 0


@scenario('left-hand layout: title with a Daily streak and THE LEDGER stay inside the board strip')
def _():
    assert e.bx == 82, 'the HAND scenario above leaves the game left-handed'
    to_title()
    daily_title(20270320, played=0, last=20270319, streak=3)
    e.shot(f'{out}/rules_left_title_streak.png')
    e.press('X', settle=20)
    assert e.state()['state'] == ST_STATS, 'X in the left-hand layout'
    e.run(20); e.shot(f'{out}/rules_left_ledger.png')
    px = e.pixels()
    lit = [(x, y) for y in range(192, 384) for x in range(0, 82) if sum(px[x, y]) > 120]
    assert not lit, f'ledger drew {len(lit)} lit pixels left of the mirrored strip, first {lit[0]}'
    e.tap(e.bx + 20, 20); assert e.state()['state'] == ST_TITLE
    daily_title(20270320, played=20270320, last=20270320, streak=3)
    e.shot(f'{out}/rules_left_title_practice.png')
    e.set_clock(0); e.set_daily(0, 0, 0)

# ---- chain input grammar (item 10) -------------------------------------------------------
def touch(x, y, frames=5):
    e.emu.input.touch_set_pos(x + e.bx, y); e.run(frames)
def untouch(frames=8):
    e.emu.input.touch_release(); e.run(frames)
def to_play_calm():
    if e.state()['state'] != ST_PLAY: to_title(); e.start_classic()
    return calm()
def set_hand(left):
    """Be on the title with the HAND option (and the harness mapping) set to `left`."""
    e.run(5)
    to_title()
    if bool(e.state()['settings']['hand']) != left:
        e.tap(e.bx + 86, 170); e.run(10)              # OPTIONS
        e.tap(130, opt_row_y(3)); e.run(10)           # HAND row (row 3)
        e.tap(86, OPT_BACK_Y); e.run(20)              # BACK (the options list is fixed: the hand does not move it)
        assert bool(e.state()['settings']['hand']) == left, 'HAND did not flip'
    e.set_hand(left)

def check_chain_input(tag):
    g = to_play_calm()
    for c in range(COLS):
        for r in range(ROWS): e.set_cell(c, r, TILE, 'e')
    for r, l in enumerate('bed'): e.set_cell(C, r, TILE, l)
    # Keep input grammar independent of a random refill's dead-board rescue.
    # Repetitive-refill search latency has its own real-ROM cohesion cases.
    for r, letter in enumerate('cat', start=4): e.set_cell(0, r, TILE, letter)
    e.run(3)
    # a wider hit area: the old rectangle dead-zoned x 22..24 of a cell; the 12 px circle takes it
    ox, oy = e.center(0, 0)
    e.tap(ox + 10, oy - 1); g = e.state()
    assert g['chain'] == [(0, 0)], f'{tag}: a tap near the right edge of (0,0): {g["chain"]}'
    e.press('Y', settle=5)
    e.tap(30 + e.bx, 14); assert e.state()['chainLen'] == 0, f'{tag}: the gap between hexes must be dead'
    # a stroke down column 3, then tap an earlier gem: the chain is cut back to it
    for r in range(4):
        x, y = e.center(C, r); touch(x - e.bx, y)
    untouch()
    g = e.state(); assert g['chain'] == [(C, 0), (C, 1), (C, 2), (C, 3)], f'{tag}: stroke {g["chain"]}'
    x, y = e.center(C, 1); e.tap(x, y)
    g = e.state(); assert g['chain'] == [(C, 0), (C, 1)], f'{tag}: tap an earlier gem should cut back: {g["chain"]}'
    # a fast stylus: one jump over two gems still chains them, and never restarts mid-drag
    e.press('Y', settle=5)
    x, y = e.center(C, 0); touch(x - e.bx, y)
    x, y = e.center(C, 3); touch(x - e.bx, y)
    g = e.state(); assert g['chain'][:1] == [(C, 0)] and g['chainLen'] == 4, f'{tag}: fast drag {g["chain"]}'
    # past a hole the stylus has no gem to bridge through: the held chain is kept and the gem flashes red
    untouch(); e.press('Y', settle=5)
    e.set_cell(C, 6, HOLE, 'a'); e.run(3)
    x, y = e.center(C, 4); touch(x - e.bx, y)
    x, y = e.center(C, 7); touch(x - e.bx, y, 4)
    g = e.state(); assert g['chain'] == [(C, 4), (C, 5)], f'{tag}: a held gem past a hole must not restart or bridge: {g["chain"]}'
    e.shot(f'{out}/rules_nope_{tag}.png')
    px = e.pixels(); x0, y0, x1, y1 = e.cell_rect(C, 7)
    red = px[x0, (y0 + y1) // 2]
    assert red[0] > 200 and red[1] < 150 and red[2] < 80, f'{tag}: no red nope outline at {(x0, (y0 + y1) // 2)}: {red}'
    untouch(20)
    g = e.state(); assert g['chain'] == [(C, 4), (C, 5)], f'{tag}: chain lost on release {g["chain"]}'
    e.set_cell(C, 6, TILE, 'e')
    # a tap far away on a fresh stroke restarts
    e.tap(*e.center(6, 6))
    g = e.state(); assert g['chain'] == [(6, 6)], f'{tag}: a tap elsewhere should restart: {g["chain"]}'
    # a valid word: gold ring on the tail, tail tap submits, and the stylus does not start a new chain
    e.press('Y', settle=5)
    for r in range(3):
        x, y = e.center(C, r); touch(x - e.bx, y)
    untouch()
    g = e.state(); assert g['chainLen'] == 3 and g['chainScore'] > 0, f'{tag}: bed should be valid: {g["chain"]} {g["chainScore"]}'
    e.run(20); e.shot(f'{out}/rules_tailring_{tag}.png')
    sc = g['score']
    x, y = e.center(C, 2); e.tap(x, y, hold=8)
    g = e.state(); assert g['lastWord'] == 'bed' and g['score'] > sc, f'{tag}: tail tap did not submit: {g["lastWord"]!r} {g["score"]}'
    assert g['chainLen'] == 0, f'{tag}: a new chain started under the submit tap: {g["chain"]}'
    assert e.fps() == 120, 'fps'

@scenario('chain input (left hand): wide hit circles, cut back, bridge, no restart mid-drag, red nope, tail-tap submit')
def _():
    set_hand(True)
    e.start_classic()
    check_chain_input('left')

@scenario('chain input (right hand): the same grammar on the right-handed board')
def _():
    set_hand(False)
    e.start_classic()
    check_chain_input('right')

# ---- peek input and readability (item 11) -----------------------------------------------
def check_peek(tag):
    px0 = 42 if e.bx else 214                              # the PEEK button's centre x in this layout
    fresh_shelf(); e.set_heat(0); e.set_burn(0, 99); e.set_turn(0)
    g = e.state()
    for c, r in e.burn_cells(g): e.set_cell(c, r, TILE, 'e')
    # plain gems (nothing hidden behind them) in rows 1..6 of column C and its neighbour: peeling them cannot finish or fail the shelf
    plain = [r for r in range(1, 7) if not g['back'][C][r]]
    assert len(plain) >= 3, f'{tag}: column {C} hides too much'
    ra, rb, rc = plain[0], plain[-1], plain[len(plain) // 2]
    x, y = e.center(C, ra)
    # arm, slide off, release: nothing peels
    e.hold('L', True); e.emu.input.touch_set_pos(x, y); e.run(4)
    g = e.state(); assert g['armed'] == 1 and (g['armC'], g['armR']) == (C, ra) and g['peek'] == 1, f'{tag}: arm {g["armed"]} {(g["armC"], g["armR"])}'
    e.shot(f'{out}/rules_armed_{tag}.png')
    e.emu.input.touch_set_pos(*e.center(C, rb)); e.run(3)
    assert e.state()['armed'] == 0, f'{tag}: sliding to another gem must disarm'
    e.emu.input.touch_release(); e.run(5)
    g = e.state(); assert g['peels'] == 0 and g['cell'][C][ra][1] == TILE, f'{tag}: a disarmed release peeled'
    # arm and let go of the shoulder: disarmed, nothing peels
    e.emu.input.touch_set_pos(x, y); e.run(4); e.hold('L', False)
    assert e.state()['armed'] == 0, f'{tag}: releasing the shoulder must disarm'
    e.emu.input.touch_release(); e.run(5)
    assert e.state()['peels'] == 0, f'{tag}: shoulder release peeled'
    # arm and release on the gem: it peels
    e.hold('L', True); e.emu.input.touch_set_pos(x, y); e.run(4); e.emu.input.touch_release(); e.run(6)
    g = e.state(); assert g['peels'] == 1 and g['cell'][C][ra][1] == HOLE and g['armed'] == 0, f'{tag}: release did not peel: peels {g["peels"]} armed {g["armed"]}'
    e.hold('L', False); e.run(20)
    # X latches peek for exactly one peel
    e.press('X', settle=5); assert e.state()['peek'] == 1, f'{tag}: X did not latch peek'
    e.press('X', settle=5); assert e.state()['peek'] == 0, f'{tag}: X did not unlatch'
    e.press('X', settle=5)
    x2, y2 = e.center(C, rc); e.tap(x2, y2, hold=5, settle=8)
    g = e.state(); assert g['peels'] == 2 and g['peek'] == 0, f'{tag}: latched peel should be one-shot: peels {g["peels"]} peek {g["peek"]}'
    # the panel button toggles it too
    e.tap(px0, 182); assert e.state()['peek'] == 1, f'{tag}: PEEK button did not latch'
    e.run(10); e.shot(f'{out}/rules_peekon_{tag}.png')
    e.tap(px0, 182); assert e.state()['peek'] == 0, f'{tag}: PEEK button did not unlatch'
    # readability: numbered holes and scorch-risk marks under a flame
    g = e.state()
    e.set_cell(0, 0, BURN, 'a'); e.set_cell(5, 2, BURN, 'a'); e.set_burn(0, 99); e.set_heat(0)
    e.hold('L', True); e.run(20)
    e.shot(f'{out}/rules_peek_read_{tag}.png')
    assert e.fps() == 120, f'{tag}: peek fps'
    e.hold('L', False); e.run(10)

@scenario('peek input (left hand): arm on touch, peel on release, latch by X and the button, readable layer')
def _():
    set_hand(True); e.start_classic()
    check_peek('left')

@scenario('peek input (right hand): arm on touch, peel on release, latch by X and the button, readable layer')
def _():
    set_hand(False); e.start_classic()
    check_peek('right')

# ---- button-only play (item 15) ----------------------------------------------------------
def goto(c, r):
    """Move the d-pad cursor to (c, r)."""
    for _ in range(20):
        g = e.state()
        if (g['curC'], g['curR']) == (c, r): return
        k = 'LEFT' if g['curC'] > c else 'RIGHT' if g['curC'] < c else 'UP' if g['curR'] > r else 'DOWN'
        e.press(k, hold=3, settle=3)
    raise AssertionError(f'cursor stuck at {(g["curC"], g["curR"])} going to {(c, r)}')

def check_dpad(tag):
    g = fresh_shelf(); e.set_heat(0); e.set_burn(0, 99); e.set_turn(0)
    for c, r in e.burn_cells(g): e.set_cell(c, r, TILE, 'e')
    g = e.state(); assert (g['curC'], g['curR'], g['curOn']) == (3, 3, 0), f'{tag}: cursor init {(g["curC"], g["curR"], g["curOn"])}'
    e.press('RIGHT', settle=3); g = e.state()
    assert (g['curC'], g['curR'], g['curOn']) == (4, 3, 1), f'{tag}: RIGHT {(g["curC"], g["curR"], g["curOn"])}'
    for _ in range(8): e.press('LEFT', hold=3, settle=2)
    for _ in range(10): e.press('UP', hold=3, settle=2)
    g = e.state(); assert (g['curC'], g['curR']) == (0, 0), f'{tag}: the cursor must clamp at the corner: {(g["curC"], g["curR"])}'
    for _ in range(9): e.press('RIGHT', hold=3, settle=2)
    for _ in range(10): e.press('DOWN', hold=3, settle=2)
    g = e.state(); assert (g['curC'], g['curR']) == (COLS - 1, ROWS - 1), f'{tag}: far clamp {(g["curC"], g["curR"])}'
    for r, l in enumerate('bed'): e.set_cell(C, r, TILE, l)
    e.run(3)
    # A chains under the cursor, on the tail it submits
    goto(C, 0); e.press('A', settle=3)
    e.press('DOWN', settle=3); e.press('A', settle=3); e.press('DOWN', settle=3); e.press('A', settle=3)
    g = e.state(); assert g['chain'] == [(C, 0), (C, 1), (C, 2)], f'{tag}: A chain {g["chain"]}'
    e.run(10); e.shot(f'{out}/rules_cursor_{tag}.png')
    # B steps back one gem, a long hold clears, Y clears
    e.press('B', hold=3, settle=3); assert e.state()['chainLen'] == 2, f'{tag}: B should step back one'
    e.press('A', settle=3)                      # the cursor is on (C,2): not the tail now, adjacent: chains again
    assert e.state()['chainLen'] == 3, f'{tag}: A on the next gem'
    e.hold('B', True); e.run(30); e.hold('B', False); e.run(3)
    assert e.state()['chainLen'] == 0, f'{tag}: holding B should clear the chain'
    e.press('A', settle=3); e.press('UP', settle=3); e.press('A', settle=3); e.press('UP', settle=3); e.press('A', settle=3)
    assert e.state()['chainLen'] == 3
    e.press('Y', settle=3); assert e.state()['chainLen'] == 0, f'{tag}: Y should clear'
    # a word: chain it with A and submit it with A on the tail
    goto(C, 0); e.press('A', settle=3); e.press('DOWN', settle=3); e.press('A', settle=3); e.press('DOWN', settle=3); e.press('A', settle=3)
    sc = e.state()['score']
    e.press('A', settle=40)
    g = e.state(); assert g['lastWord'] == 'bed' and g['score'] > sc and g['chainLen'] == 0, f'{tag}: A on the tail should submit: {g["lastWord"]!r} {g["score"]}'
    # a far gem: not adjacent, the chain is kept
    goto(C, 4); e.press('A', settle=3)
    goto(0, 7); e.press('A', settle=3)
    g = e.state(); assert g['chain'] == [(C, 4)], f'{tag}: A on a far gem must not restart: {g["chain"]}'
    e.press('Y', settle=3)
    # peek: X latches, A on the cursor peels it at once
    g = e.state()
    plain = [r for r in range(1, 7) if not g['back'][C][r] and g['cell'][C][r][1] == TILE]
    goto(C, plain[0]); e.press('X', settle=3); assert e.state()['peek'] == 1
    e.run(8); e.shot(f'{out}/rules_cursor_peek_{tag}.png')
    e.press('A', settle=20)
    g = e.state(); assert g['peels'] == 1 and g['cell'][C][plain[0]][1] == HOLE and g['peek'] == 0, f'{tag}: A should peel the cursor gem: peels {g["peels"]} peek {g["peek"]}'
    # a touch hands the board back to the stylus
    e.tap(*e.center(0, 0)); assert e.state()['curOn'] == 0, f'{tag}: a touch should hide the cursor'
    e.press('Y', settle=3)
    assert e.fps() == 120, f'{tag}: fps'

@scenario('d-pad play (left hand): cursor moves and clamps, A chains and submits, B steps back, X + A peels')
def _():
    set_hand(True); e.start_classic()
    check_dpad('left')

@scenario('d-pad play (right hand): cursor moves and clamps, A chains and submits, B steps back, X + A peels')
def _():
    set_hand(False); e.start_classic()
    check_dpad('right')

# ---- panel and HUD (item 12) ------------------------------------------------------------
def lit_extent(px, x0, y0, x1, y1, thr=250):
    """(leftmost, rightmost) x of the lit pixels in the rectangle, or None."""
    xs = [x for y in range(y0, y1) for x in range(x0, x1) if sum(px[x, y]) > thr]
    return (min(xs), max(xs)) if xs else None

def px5(px, x, y): return tuple(v >> 3 for v in px[x, y])
def count_color(px, x0, y0, x1, y1, rgb, tol=2):
    """Pixels of the screenshot rectangle within `tol` (5-bit units) of the colour `rgb`."""
    n = 0
    for y in range(y0, y1):
        for x in range(x0, x1):
            c = px5(px, x, y)
            if abs(c[0] - rgb[0]) <= tol and abs(c[1] - rgb[1]) <= tol and abs(c[2] - rgb[2]) <= tol: n += 1
    return n
FIRE1_C, FIRE2_C, GOLD_LT_C, ACCENT1_C = (31, 12, 2), (31, 24, 4), (31, 29, 18), (6, 28, 24)
def panel_x(): return 4 if e.bx else 176
def lit_outside_panel(px, y0=192, y1=384, thr=60):
    """Lit pixels in the margins around the panel text: the 76 px panel is x 176..251 right-handed, 4..79 left-handed."""
    if e.bx: xs = list(range(0, 4)) + [80, 81]
    else: xs = [252, 253, 254, 255]
    return [(x, y) for y in range(y0, y1) for x in xs if sum(px[x, y]) > thr]

def spell_cells(word, c=C, r0=0):
    for i, ch in enumerate(word): e.set_cell(c, r0 + i, TILE, ch)
    e.run(3); return [(c, r0 + i) for i in range(len(word))]

def check_panel(tag):
    g = calm(); X = panel_x()
    # the pause button: a tap pauses (and only inside the button), START resumes
    e.tap(X + 50, 12, settle=10); assert e.state()['state'] == ST_PLAY, f'{tag}: a tap beside the pause button paused'
    e.tap(X + 70, 12, settle=10); g = e.state(); assert g['state'] == ST_PAUSE, f'{tag}: the pause button did not pause: {g["state"]}'
    e.press('START', settle=20); assert e.state()['state'] == ST_PLAY
    # the 12 x 12 box answers to two more pixels on every side (its corners at X+62..X+77 by 4..19; the touch reads a pixel loose at the far edge), and not to a third
    for (tx, ty) in ((X + 62, 4), (X + 76, 18), (X + 62, 18), (X + 76, 4)):
        e.tap(tx, ty, settle=10); assert e.state()['state'] == ST_PAUSE, f'{tag}: the pause margin ({tx},{ty}) did not pause'
        e.press('START', settle=20); assert e.state()['state'] == ST_PLAY
    for (tx, ty) in ((X + 60, 12), (X + 70, 2), (X + 70, 22)):
        e.tap(tx, ty, settle=10); assert e.state()['state'] == ST_PLAY, f'{tag}: ({tx},{ty}) is outside the pause button and paused'
    # worst-case text: a six-digit score, a nine-letter pass with some letters found, a long turn count
    e.set_score(999999); e.set_pass(9, 0b101010101); e.set_turn(150); e.run(10)
    e.shot(f'{out}/rules_panel_worst_{tag}.png'); px = e.pixels()
    bad = lit_outside_panel(px); assert not bad, f'{tag}: panel text reaches the margin: {len(bad)} lit px, first {bad[:3]}'
    ext = lit_extent(px, 165, 27, 256, 37)         # the top screen's HUD score: drawn at x 170 (its leftmost lit pixel; the rest of the row holds the fire meter)
    assert ext and ext[0] == 170, f'{tag}: the HUD score spans x {ext}, expected to start at 170'
    # the tracker: found slots are filled diamonds (white), the others gold outlines
    found_px = count_color(px, X, 192 + 42, X + 72, 192 + 52, (31, 31, 31), 1)
    outline_px = count_color(px, X, 192 + 42, X + 72, 192 + 52, (16, 11, 2), 1)
    assert found_px > 5 * 30 and outline_px > 4 * 20, f'{tag}: tracker found {found_px} outline {outline_px}'
    assert count_color(px, X + 72, 192 + 42, X + 76, 192 + 52, (31, 31, 31), 4) == 0, f'{tag}: the tracker runs past x+72'
    # a valid chain previews its value, multiplier and heat
    e.set_score(0); e.set_turn(0); e.set_pass(4, 0); e.press('Y', settle=5)
    path = spell_cells('bread'); e.chain(path); e.run(8)
    g = e.state(); assert g['chainScore'] == 160 and g['chainLen'] == 5, f'{tag}: bread {g["chainScore"]}'
    px = e.pixels()
    assert count_color(px, X, 192 + 84, X + 40, 192 + 91, GOLD_LT_C, 2) > 15, f'{tag}: no +160 line'
    assert count_color(px, X + 50, 192 + 84, X + 76, 192 + 91, ACCENT1_C, 2) > 8, f'{tag}: no X2 multiplier'
    assert count_color(px, X + 28, 192 + 94, X + 76, 192 + 101, FIRE2_C, 2) > 20, f'{tag}: no +1 HEAT preview'
    e.shot(f'{out}/rules_panel_preview_{tag}.png')
    e.press('Y', settle=5)
    path = spell_cells('letters'); e.chain(path); e.run(8)
    px = e.pixels()
    assert count_color(px, X + 28, 192 + 94, X + 76, 192 + 101, ACCENT1_C, 2) > 20, f'{tag}: a 7-letter word should preview NO HEAT'
    assert not lit_outside_panel(px), f'{tag}: preview text reaches the margin'
    e.press('Y', settle=5)
    # fire: pips for the turns to the next fire step, and the label blinks FIRE / NEXT on the last one
    e.set_cell(C, 6, BURN, 'a'); e.set_burn(0, 3); e.run(6)
    px = e.pixels()
    assert count_color(px, X + 30, 192 + 112, X + 76, 192 + 117, FIRE1_C, 1) >= 3 * 25, f'{tag}: three filled pips expected'
    e.set_burn(2, 3); e.run(6); px = e.pixels()
    filled = count_color(px, X + 30, 192 + 112, X + 50, 192 + 117, FIRE1_C, 1)
    assert 20 <= filled <= 26, f'{tag}: one turn left should leave one filled pip, got {filled} px'
    seen = set()
    for i in range(24):
        e.run(2); px = e.pixels()
        seen.add(count_color(px, X, 192 + 111, X + 24, 192 + 118, FIRE1_C, 1) > 5)   # NEXT is FIRE1, FIRE is FIRE2
    assert seen == {True, False}, f'{tag}: the last turn must blink NEXT, saw {seen}'
    e.shot(f'{out}/rules_panel_fire_{tag}.png')
    e.set_burn(0, 99); e.set_cell(C, 6, TILE, 'e')
    # OVERTIME: past turn 24 the label blinks and a valid chain previews the number only
    e.set_turn(40)
    path = spell_cells('bed'); e.chain(path); e.press('A', settle=30)
    g = e.state(); assert g['overtime'] == 1 and g['turn'] == 41, f'{tag}: turn {g["turn"]} overtime {g["overtime"]}'
    e.set_heat(0); path = spell_cells('bead', r0=3); e.chain(path); e.run(4)
    lit_seen = set()
    for i in range(24):
        e.run(2); px = e.pixels()
        lit_seen.add(count_color(px, X, 192 + 94, X + 48, 192 + 101, FIRE1_C, 1) > 15)
    assert True in lit_seen, f'{tag}: no OVERTIME label'
    px = e.pixels(); assert not lit_outside_panel(px), f'{tag}: OVERTIME with a heat preview reaches the margin'
    assert count_color(px, X + 56, 192 + 94, X + 76, 192 + 101, FIRE2_C, 2) > 8, f'{tag}: the short heat number is missing next to OVERTIME'
    e.shot(f'{out}/rules_panel_overtime_{tag}.png')
    e.press('Y', settle=5); e.set_turn(0)
    # pressed buttons look pressed, then let go
    e.tap(X + 38, 130, hold=4, settle=0); assert e.state()['pressBits'] & 1, f'{tag}: SUBMIT not pressed'
    e.run(12)
    for (tx, ty) in ((X + 1, 120), (X + 74, 120), (X + 3, 141), (X + 72, 141), (X + 38, 141)):    # the whole 76 x 24 button answers: its top and bottom rows (the board's wide hit circles own the bottom corners)
        e.tap(tx, ty, hold=4, settle=0); assert e.state()['pressBits'] & 1, f'{tag}: SUBMIT not pressed at ({tx},{ty})'
        e.run(12)
    for (tx, ty) in ((X + 38, 118), (X + 38, 145)):                    # just outside it (the gap above CLEAR at y 150)
        e.tap(tx, ty, hold=4, settle=0); assert not e.state()['pressBits'] & 1, f'{tag}: SUBMIT pressed outside it at ({tx},{ty})'
        e.run(12)
    e.run(12); e.tap(X + 38, 158, hold=4, settle=0); assert e.state()['pressBits'] & 2, f'{tag}: CLEAR not pressed'
    e.run(12); e.tap(X + 38, 182, hold=4, settle=0); assert e.state()['pressBits'] & 4, f'{tag}: PEEK not pressed'
    e.run(12); e.tap(X + 38, 182, settle=0)  # unlatch the peek again
    e.run(20); assert e.state()['pressBits'] == 0, f'{tag}: a button stayed pressed'
    assert e.fps() == 120, f'{tag}: panel fps'

@scenario('panel HUD (left hand): pause button, tracker, chain value, heat preview, fire pips, OVERTIME; nothing past the margins')
def _():
    set_hand(True); e.start_classic()
    check_panel('left')

@scenario('panel HUD (right hand): pause button, tracker, chain value, heat preview, fire pips, OVERTIME; nothing past the margins')
def _():
    set_hand(False); e.start_classic()
    check_panel('right')

def check_callouts(tag):
    g = calm()
    # A five-letter word: GOOD! pops over the board; a newly earned clue may
    # take the top message while the spatial reward is explained.
    path = spell_cells('bread'); e.chain(path); e.press('A', settle=3)
    g = e.state(); assert (g['msg'] == 'GOOD!' or g['msg'].startswith('NEW CLUE:')) and g['callout'] == 'GOOD!' and g['calloutLife'] > 30, f'{tag}: msg {g["msg"]!r} callout {g["callout"]!r} life {g["calloutLife"]}'
    px = e.pixels()
    assert count_color(px, e.bx + 20, 192 + 70, e.bx + 150, 192 + 100, GOLD_LT_C, 2) > 60, f'{tag}: no gold callout over the board'
    e.shot(f'{out}/rules_callout_good_{tag}.png')
    e.run(50); assert e.state()['calloutLife'] == 0, f'{tag}: the callout never ended'
    # a word that is no word: red rims on the chained gems and the callout; the full reason stays in msg
    e.press('Y', settle=5)
    path = spell_cells('xxx'); e.chain(path); e.press('A', settle=2)
    g = e.state(); assert g['msg'] == 'NOT IN THE LIBRARY' and g['callout'] == 'NOT A WORD', f'{tag}: msg {g["msg"]!r} callout {g["callout"]!r}'
    px = e.pixels(); x0, y0, x1, y1 = e.cell_rect(C, 1)
    rim = count_color(px, x0, y0 - 2, x1, y1, FIRE1_C, 3)
    assert rim > 10, f'{tag}: the rejected chain should flash red ({rim} px)'
    e.shot(f'{out}/rules_callout_invalid_{tag}.png')
    e.run(60); assert e.state()['calloutLife'] == 0
    e.press('Y', settle=5)
    # peeling a pass letter calls it out in accent
    e.set_back(C, 1, 1); e.set_cell(C, 1, TILE, 'e'); e.set_cell(C, 0, TILE, 'e'); e.set_heat(0); e.set_burn(0, 99); e.run(5)
    e.hold('L', False); e.press('X', settle=3)
    x, y = e.center(C, 1); e.tap(x, y, hold=5, settle=2)
    g = e.state(); assert g['callout'] == 'PASS LETTER!' and g['found'][0] == 1, f'{tag}: callout {g["callout"]!r} found {g["found"]}'
    e.run(6); e.shot(f'{out}/rules_callout_pass_{tag}.png')
    e.run(50)
    # scorch: SCORCHED pops at 3x in fire colours
    e.set_cell(C, 4, BURN, 'a'); e.set_cell(C, 5, TILE, 'b'); e.set_back(C, 5, 0); e.set_back(C, 1, 0)
    e.press('X', settle=3); x, y = e.center(C, 5); e.tap(x, y, hold=5, settle=2)
    g = e.state()
    if g['state'] == ST_PLAY:
        assert g['callout'] == 'SCORCHED', f'{tag}: callout {g["callout"]!r}'
        e.run(4); e.shot(f'{out}/rules_callout_scorched_{tag}.png')

@scenario('board callouts (right hand): length tags, NOT A WORD with red rims, PASS LETTER!, SCORCHED')
def _():
    set_hand(False); e.start_classic()
    check_callouts('right')

@scenario('board callouts (left hand): the same, mirrored strip')
def _():
    set_hand(True); e.start_classic()
    check_callouts('left')

@scenario('HUD top row: mode label, a 20-letter chain stays left of the fire meter, long words and the last word fit')
def _():
    set_hand(False); e.start_classic()
    g = calm(); e.set_pass(9, 0b110011001); e.run(40)             # the found letters pop for 24 frames
    px = e.pixels()
    assert count_color(px, 16, 36, 60, 43, ACCENT1_C, 2) > 25, 'no CLASSIC label under the logo'
    # the plaque of nine letters ends before the meter column at x 222
    assert count_color(px, 221, 60, 236, 87, (31, 31, 31), 1) == 0, 'the nine-letter pass runs into the fire meter'
    e.shot(f'{out}/rules_top_label.png')
    for word in ('lophophores', 'livingnesses', 'kindheartednesses', 'lymphogranulomatoses'):
        e.press('Y', settle=5)
        path = [(0, r) for r in range(8)] + [(1, r) for r in range(7, -1, -1)] + [(2, r) for r in range(8)]
        for (c, r), ch in zip(path, word): e.set_cell(c, r, TILE, ch)
        e.run(3); e.chain(path[:len(word)]); e.run(10)
        g = e.state(); assert g['chainLen'] == len(word) and g['chainScore'] > 0, f'{word}: {g["chainLen"]} {g["chainScore"]}'
        e.shot(f'{out}/rules_top_chain_{len(word)}.png'); px = e.pixels()
        hot = [(x, y) for y in range(100, 122) for x in range(222, 242) if sum(px[x, y]) > 300]
        assert not hot, f'{word}: the chain word reaches the fire meter column, first {hot[:3]}'
        left = [(x, y) for y in range(100, 122) for x in range(10, 12) if sum(px[x, y]) > 300]   # just inside the plaque border (x 8..9)
        assert not left, f'{word}: the chain word reaches the plaque border, first {left[:3]}'
        assert count_color(px, 60, 122, 200, 136, (31, 24, 4), 5) > 30 or count_color(px, 60, 122, 200, 136, (31, 28, 14), 6) > 30, f'{word}: no +value under the word'
        e.press('A', settle=70)
        px = e.pixels()
        hot = [(x, y) for y in range(100, 116) for x in range(222, 242) if sum(px[x, y]) > 300]
        assert not hot, f'{word}: the last word reaches the fire meter column'
    e.press('Y', settle=5)

# ---- overlays: pause menu, results tally, fail card, title (item 13) -----------------------
def pause_row_y(i): return 88 + 16 * i + 6          # a touch inside the i-th 16 px row of the pause menu

def check_pause(tag):
    fresh_shelf(); e.set_lives(3)
    x = e.bx + 86
    # a held chain is dropped when the menu opens, and the menu starts on RESUME
    spell_cells('bed'); e.chain([(C, 0), (C, 1), (C, 2)]); assert e.state()['chainLen'] == 3
    e.press('START', settle=10); g = e.state()
    assert g['state'] == ST_PAUSE and g['chainLen'] == 0 and g['pauseRow'] == 0, f'{tag}: pause: state {g["state"]} chain {g["chainLen"]} row {g["pauseRow"]}'
    e.shot(f'{out}/rules_pause_{tag}.png')
    # START and B both resume; SELECT does nothing any more
    e.press('B', settle=20); assert e.state()['state'] == ST_PLAY, f'{tag}: B did not resume'
    e.press('START', settle=10); e.press('SELECT', settle=10); assert e.state()['state'] == ST_PAUSE and e.state()['lives'] == 3, f'{tag}: SELECT must do nothing in the pause menu'
    e.press('START', settle=20); assert e.state()['state'] == ST_PLAY, f'{tag}: START did not resume'
    # the d-pad walks the rows and wraps
    e.press('START', settle=10); rows = []
    for k in 'DOWN', 'DOWN', 'DOWN', 'DOWN', 'UP': e.press(k, settle=3); rows.append(e.state()['pauseRow'])
    assert rows == [1, 2, 3, 0, 3], f'{tag}: pause rows {rows}'
    # a tap on another row only highlights it; a tap on the highlighted row arms QUIT, a second one within 90 frames quits
    e.tap(x, pause_row_y(0), settle=6); g = e.state()
    assert g['state'] == ST_PAUSE and g['pauseRow'] == 0, f'{tag}: a tap on RESUME while QUIT was lit must only highlight: {g["state"]} {g["pauseRow"]}'
    e.tap(x, pause_row_y(3), settle=6); g = e.state()
    assert g['state'] == ST_PAUSE and g['pauseRow'] == 3 and g['pauseArm'] == 0, f'{tag}: tap on QUIT highlights it: row {g["pauseRow"]} arm {g["pauseArm"]}'
    e.tap(x, pause_row_y(3), settle=6); g = e.state()
    assert g['state'] == ST_PAUSE and g['pauseArm'] > 60, f'{tag}: the first QUIT activation must only arm: state {g["state"]} arm {g["pauseArm"]}'
    e.shot(f'{out}/rules_pause_quit_{tag}.png')
    e.run(95); assert e.state()['pauseArm'] == 0, f'{tag}: the confirmation never expired'
    e.tap(x, pause_row_y(3), settle=6); assert e.state()['state'] == ST_PAUSE, f'{tag}: after the timeout one tap must arm again, not quit'
    e.press('UP', settle=3); assert e.state()['pauseArm'] == 0, f'{tag}: moving the highlight must disarm'
    e.press('DOWN', settle=3); e.press('A', settle=3); e.press('A', settle=30)
    g = e.state(); assert g['state'] == ST_TITLE, f'{tag}: the second activation did not quit: {g["state"]}'
    e.start_classic(); e.set_lives(3)
    # RESTART costs a bookmark and is guarded too; a tap on the highlighted RESUME resumes
    e.press('START', settle=10); e.press('DOWN', settle=3); e.press('A', settle=3)
    g = e.state(); assert g['state'] == ST_PAUSE and g['lives'] == 3 and g['pauseArm'] > 0, f'{tag}: RESTART must ask first: lives {g["lives"]} arm {g["pauseArm"]}'
    e.shot(f'{out}/rules_pause_restart_{tag}.png')
    e.press('A', settle=150); g = e.state()
    assert g['state'] == ST_PLAY and g['lives'] == 2 and g['turn'] == 0, f'{tag}: restart: state {g["state"]} lives {g["lives"]}'
    e.press('START', settle=10); e.tap(x, pause_row_y(0), settle=20)
    assert e.state()['state'] == ST_PLAY, f'{tag}: a tap on the lit RESUME row did not resume'
    # the last bookmark cannot be spent
    e.set_lives(1); e.press('START', settle=10); e.press('DOWN', settle=3); e.press('A', settle=10)
    g = e.state(); assert g['state'] == ST_PAUSE and g['msg'] == 'LAST BOOKMARK' and g['lives'] == 1 and g['pauseArm'] == 0, f'{tag}: last bookmark: {g["msg"]!r} lives {g["lives"]}'
    e.shot(f'{out}/rules_pause_last_{tag}.png')
    e.press('START', settle=20)
    assert e.fps() == 120, f'{tag}: pause fps'

@scenario('pause menu (right hand): rows, d-pad and taps, guarded QUIT and RESTART, START and B resume, the chain is dropped')
def _():
    set_hand(False); e.start_classic()
    check_pause('right')

@scenario('pause menu (left hand): the same, mirrored')
def _():
    set_hand(True); e.start_classic()
    check_pause('left')

def pass_by_peeling():
    """Peel the pass in order with the fire held off; the last peel is a stylus lift whose frame we stop on."""
    g = e.state(); n = g['passLen']
    for i in range(1, n + 1):
        e.set_heat(0); e.set_turn(0); e.set_burn(0, 99)
        g = e.state()
        for c, r in e.burn_cells(g): e.set_cell(c, r, TILE, 'e')
        c, r = e.secret_cells(g)[i]
        if i < n: e.peel(c, r); continue
        e.hold('L', True); e.emu.input.touch_set_pos(*e.center(c, r)); e.run(4); e.emu.input.touch_release()
        for _ in range(8):
            e.run(1)
            if e.state()['state'] == ST_PASSED: break
    e.hold('L', False)
    g = e.state(); assert g['state'] == ST_PASSED, f'pass_by_peeling: state {g["state"]} fail {g["fail"]}'
    return g

def long_word_path(word):
    path = [(0, r) for r in range(8)] + [(1, r) for r in range(7, -1, -1)] + [(2, r) for r in range(8)]
    for (c, r), ch in zip(path, word): e.set_cell(c, r, TILE, ch)
    e.run(3); return path[:len(word)]

def card_text_inside(tag, px, cy, what):
    """No lit pixel on the two columns just inside the card's inner border, over the rows of the card."""
    bad = []
    for y in range(cy + 6, cy + 148):
        for x in (e.bx + 14, e.bx + 157):
            if sum(px[x, 192 + y]) > 150: bad.append((x, y))
    assert not bad, f'{tag}: {what}: text reaches the card border, first {bad[:3]}'

def check_results(tag):
    calm(); e.set_lives(3)
    # a 20-letter best word, so the card is checked at its widest
    e.chain(long_word_path('lymphogranulomatoses')); e.press('A', settle=60)
    e.set_heat(0); e.set_turn(0); e.set_burn(0, 99)
    assert e.state()['lastWord'].startswith('lymphogranulo'), f'{tag}: the long word did not score'
    g = pass_by_peeling()
    total = 1000 * g['shelf'] + g['speedBonus'] + g['peelBonus']
    entry = g['score'] - total
    assert g['shownScore'] == entry, f'{tag}: the HUD must show the score before the bonuses on entry: {g["shownScore"]} want {entry}'
    series = [g['shownScore']]; flash = set(); shots = {}
    for f in range(110):
        e.run(1); g = e.state(); series.append(g['shownScore'])
        px = e.pixels(); flash.add(px5(px, e.bx + 11 + 40, 192 + 22)[2] >= 30)    # the card's top border: gold, white for four frames at the end
        if f in (8, 20, 35, 100): e.shot(f'{out}/rules_results_{tag}_{f}.png')
    assert all(b >= a for a, b in zip(series, series[1:])), f'{tag}: the tally went backwards: {series[:40]}'
    assert series[3] == entry, f'{tag}: the count must wait for the diamonds (frame 18): {series[:22]}'
    assert series[-1] == g['score'] == entry + total, f'{tag}: the tally did not arrive: {series[-1]} want {g["score"]}'
    start = next(i for i, v in enumerate(series) if v > entry); end = next(i for i, v in enumerate(series) if v == g['score'])
    assert 10 <= end - start <= 80, f'{tag}: the tally took {end - start} frames'
    assert True in flash and False in flash, f'{tag}: the card border should flash white when the tally ends'
    card_text_inside(tag, px, 22, 'results card')            # the last frame of the loop: card settled, tally done
    # a tap before the tally ends advances and snaps the HUD to the real score
    g = e.state(); assert g['state'] == ST_PASSED
    e.tap(e.bx + 100, 100); g = e.state()
    assert g['state'] == ST_PLAY and g['shelf'] == 2 and g['shownScore'] == g['score'], f'{tag}: after the tap: state {g["state"]} shown {g["shownScore"]} score {g["score"]}'
    # and one that lands mid-count
    e.set_heat(0); e.set_turn(0); e.set_burn(0, 99)
    pass_by_peeling(); e.run(31)                          # a tap only counts after frame 30, and a shelf-2 tally runs to about frame 50
    g = e.state(); assert g['shownScore'] < g['score'], f'{tag}: still counting at frame ~32: {g["shownScore"]} / {g["score"]}'
    e.tap(e.bx + 100, 100, settle=4); g = e.state()
    assert g['state'] == ST_PLAY and g['shownScore'] == g['score'], f'{tag}: a mid-count tap must land on the real score: {g["shownScore"]} / {g["score"]}'
    assert e.fps() == 120, f'{tag}: results fps'

@scenario('results card (right hand): the score counts up behind the bonus rows, diamonds light one by one, a tap snaps it')
def _():
    set_hand(False); e.start_classic()
    check_results('right')

@scenario('results card (left hand): the same, mirrored')
def _():
    set_hand(True); e.start_classic()
    check_results('left')

def check_fail(tag):
    calm(); e.set_lives(3)
    e.chain(long_word_path('lymphogranulomatoses')); e.press('A', settle=60)
    e.set_heat(0); e.set_turn(0); e.set_burn(0, 99); e.set_score(1234567)
    g = force_fail()                                     # OUT OF WORDS, 60 frames in
    assert g['state'] == ST_FAIL and g['lives'] == 2, f'{tag}: fail: state {g["state"]} lives {g["lives"]}'
    e.run(80); e.shot(f'{out}/rules_fail_{tag}.png'); px = e.pixels()
    card_text_inside(tag, px, 22, 'classic fail card')
    assert count_color(px, e.bx + 14, 192 + 22 + 100, e.bx + 150, 192 + 22 + 125, ACCENT1_C, 2) > 80, f'{tag}: no RETRY FROM line in accent'
    # a tap before 45 frames does nothing; after it retries on the same shelf
    # (force_fail already waited 60 + 80 frames)
    e.tap(e.bx + 100, 100); g = e.state()
    assert g['state'] == ST_PLAY and g['lives'] == 2 and g['shelf'] == 1, f'{tag}: retry: state {g["state"]} lives {g["lives"]}'
    # the run over: last bookmark, FINAL and RUN OVER, a tap goes to the title
    e.set_lives(1); e.set_heat(0); e.set_turn(0); e.set_burn(0, 99)
    force_fail(); e.run(60); e.shot(f'{out}/rules_fail_over_{tag}.png'); px = e.pixels()
    card_text_inside(tag, px, 22, 'run-over card')
    assert count_color(px, e.bx + 14, 192 + 22 + 105, e.bx + 150, 192 + 22 + 125, FIRE2_C, 2) > 30, f'{tag}: no RUN OVER in fire colours'
    e.tap(e.bx + 100, 100); e.run(20)
    assert e.state()['state'] == ST_TITLE, f'{tag}: the run-over tap did not reach the title'
    e.start_classic()

@scenario('fail card (right hand): reason, the pass revealed, stats with a 20-letter best word, bookmarks, RUN OVER; nothing past the border')
def _():
    set_hand(False); e.start_classic()
    check_fail('right')

@scenario('fail card (left hand): the same, mirrored')
def _():
    set_hand(True); e.start_classic()
    check_fail('left')

def check_title(tag):
    if e.state()['state'] == ST_OPTIONS: e.press('B', settle=30)     # set_hand's BACK tap can miss when the hand just flipped
    assert e.state()['state'] == ST_TITLE, f'{tag}: not on the title'
    e.run(200)
    e.shot(f'{out}/rules_title_{tag}.png')
    black = (1, 1, 2)
    rain = 0; band_bad = []
    for k in range(40):
        e.run(13); px = e.pixels()
        # the band is solid black around the logo gems: rows 31..37 and 64..72 hold nothing, whatever rains behind it
        for y in list(range(31, 37)) + list(range(65, 72)):
            for x in range(e.bx + 10, e.bx + 165):
                if px5(px, x, 192 + y) != black: band_bad.append((x, y))
        # rain: lit pixels in the strip above the band and in the side gutters
        for y in range(3, 29):
            for x in range(e.bx + 4, e.bx + 170):
                if sum(px[x, 192 + y]) > 200: rain += 1
    assert not band_bad, f'{tag}: the gem rain or something else crosses the band: {len(band_bad)} px, first {band_bad[:3]}'
    assert rain > 30, f'{tag}: no gem rain above the band ({rain} lit px in 40 samples)'
    px = e.pixels()
    assert count_color(px, e.bx + 8, 192 + 30, e.bx + 165, 192 + 31, (16, 11, 2), 1) > 100 and count_color(px, e.bx + 8, 192 + 73, e.bx + 165, 192 + 74, (16, 11, 2), 1) > 100, f'{tag}: the gold rules at y 30 and 73 are missing'
    assert e.fps() == 120, f'{tag}: title fps with the gem rain'
    # the hit rects did not move
    e.tap(e.bx + 52, 147); e.run(150); assert e.state()['state'] == ST_PLAY, f'{tag}: CLASSIC no longer starts'

@scenario('title (right hand): logo band with gold rules, gem rain behind it, buttons where they were')
def _():
    set_hand(False); check_title('right')

@scenario('title (left hand): the same, mirrored')
def _():
    set_hand(True); check_title('left')

# ---- options, onboarding and accessibility (item 14) ---------------------------------------
def open_options():
    """From the title (whatever the hand): the options screen, optRow 0."""
    e.tap(e.bx + 86, 170); e.run(10)
    g = e.state(); assert g['state'] == ST_OPTIONS, f'OPTIONS did not open: {g["state"]}'

def region_diff(a, b, x0, y0, x1, y1):
    return [(x, y) for y in range(y0, y1) for x in range(x0, x1) if a[x, y] != b[x, y]]

def check_options(tag):
    to_title(); open_options()
    # the list is fixed: flipping HAND mirrors the title and the board, never the options (the row you just tapped stays under the stylus)
    e.tap(130, opt_row_y(3)); e.run(12)
    g = e.state(); hand0 = g['settings']['hand']; assert g['optRow'] == 3
    e.set_hand(bool(hand0)); e.shot(f'{out}/rules_options_hand{hand0}_{tag}.png'); a = e.pixels()
    e.tap(130, opt_row_y(3)); e.run(12)
    g = e.state(); assert g['settings']['hand'] == 1 - hand0, f'{tag}: HAND did not flip back'
    e.set_hand(bool(1 - hand0)); e.shot(f'{out}/rules_options_hand{1 - hand0}_{tag}.png'); b = e.pixels()
    moved = region_diff(a, b, 0, 196, 73, 384)            # labels, highlight, frame: x 0..73 (the value column differs by its text)
    assert not moved, f'{tag}: the options list moved when HAND flipped: {len(moved)} px differ, first {moved[:3]}'
    lit = [(x, y) for y in range(192, 384) for x in range(174, 256) if sum(a[x, y]) > 90 or sum(b[x, y]) > 90]
    assert not lit, f'{tag}: something is drawn right of the options strip: {lit[:3]}'
    # left half steps back, right half steps forward, whatever the hand; THEME wraps onto CLEAR
    e.tap(40, opt_row_y(0)); e.run(8)
    g = e.state(); assert g['settings']['theme'] == 4 and g['optRow'] == 0, f'{tag}: left half of THEME: {g["settings"]}'
    e.tap(130, opt_row_y(0)); e.run(8); assert e.state()['settings']['theme'] == 0, f'{tag}: right half of THEME'
    # the chevron on the tapped side flashes white for six frames, then settles to the accent colour
    y = opt_row_y(1) - 4
    def flash(side_x, other_x, tap_x):
        """Tap row 1 on the given side and watch its chevrons for the next ten frames: the tapped side flashes white, the other never does."""
        e.tap(tap_x, opt_row_y(1), hold=2, settle=0)
        seen = other = 0
        for _ in range(10):
            px = e.pixels()
            if count_color(px, side_x, 192 + y, side_x + 7, 192 + y + 9, (31, 31, 31), 1) >= 4: seen += 1
            if count_color(px, other_x, 192 + y, other_x + 7, 192 + y + 9, (31, 31, 31), 1) >= 4: other += 1
            e.run(1)
        e.run(8); px = e.pixels()
        assert count_color(px, side_x, 192 + y, side_x + 7, 192 + y + 9, (31, 31, 31), 1) == 0, f'{tag}: the chevron flash never ended'
        return seen, other
    seen, other = flash(148, 75, 130)
    assert 2 <= seen <= 7 and other == 0, f'{tag}: the right chevron should flash white for about six frames (right {seen} left {other})'
    seen, other = flash(75, 148, 40)
    assert 2 <= seen <= 7 and other == 0, f'{tag}: the left chevron should flash white on a left tap (left {seen} right {other})'
    # d-pad: UP and DOWN move the row, LEFT and RIGHT step the value, A steps forward
    e.press('DOWN', settle=4); assert e.state()['optRow'] == 2
    e.press('RIGHT', settle=4); assert e.state()['settings']['theme'] == 0 and e.state()['optRow'] == 2
    for i in range(OPT_ROWS_N):
        while e.state()['optRow'] != i: e.press('DOWN', settle=4)
        e.run(8); px = e.pixels()
        over = [(x, y) for y in range(128, 150) for x in list(range(0, 8)) + list(range(249, 256)) if sum(px[x, y]) > 250]   # the accent dot grid is dimmer than any text
        assert not over, f'{tag}: help text for row {i} reaches the plaque border: {over[:3]}'
        if i == 0:
            e.shot(f'{out}/rules_options_row0_{tag}.png')
        if i in (2, 7): e.shot(f'{out}/rules_options_row{i}_{tag}.png')
    while e.state()['optRow'] != 2: e.press('DOWN', settle=4)
    e.press('LEFT', settle=4); assert e.state()['settings'] is not None and e.state()['optRow'] == 2
    e.press('DOWN', settle=4); e.press('DOWN', settle=4)
    # the sample board: a ruby gem, the numbered hole, the burning gem's light plate, the lit chain rim, the ghost
    e.press('DOWN', settle=4); e.run(8); px = e.pixels()
    bx0, by0 = 56, 70
    ruby = px5(px, bx0 + 19, by0 + 12)
    assert ruby[0] >= 14 and ruby[0] > 2 * max(ruby[1], 1) and ruby[2] < ruby[0], f'{tag}: the first sample gem should be a ruby, got {ruby}'
    assert count_color(px, bx0, by0 + 22, bx0 + 24, by0 + 44, (6, 28, 24), 2) > 20, f'{tag}: the numbered hole (accent rim) is missing'
    assert count_color(px, bx0 + 24, by0 + 22 + 11, bx0 + 48, by0 + 22 + 11 + 22, (31, 22, 4), 1) > 60, f'{tag}: the burning gem has no light plate'
    assert count_color(px, bx0 + 48, by0 + 20, bx0 + 72, by0 + 22 + 22, (31, 31, 31), 1) > 40, f'{tag}: the chained gem has no white rim'
    # CLEAR gets its own line of help, still inside the plaque
    while e.state()['optRow'] != 0: e.press('DOWN', settle=4)
    e.tap(40, opt_row_y(0)); e.run(8); assert e.state()['settings']['theme'] == 4
    e.run(10); px = e.pixels(); e.shot(f'{out}/rules_options_clear_{tag}.png')
    assert count_color(px, 40, 141, 216, 148, (6, 28, 24), 2) > 40, f'{tag}: no CLEAR: COLOUR-BLIND SAFE line'
    over = [(x, y) for y in range(128, 150) for x in list(range(0, 8)) + list(range(249, 256)) if sum(px[x, y]) > 250]   # the accent dot grid is dimmer than any text
    assert not over, f'{tag}: the CLEAR help reaches the border'
    e.tap(130, opt_row_y(0)); e.run(8); assert e.state()['settings']['theme'] == 0
    assert e.fps() == 120, f'{tag}: options fps (the sample board is drawn in the top slices)'
    e.tap(86, OPT_BACK_Y); e.run(30)
    assert e.state()['state'] == ST_TITLE, f'{tag}: BACK did not leave'

OPT_ROWS_N = 9

@scenario('options (right hand): a fixed list, left/right halves, chevron flash, the sample board and help inside the plaque')
def _():
    set_hand(False); check_options('right')

@scenario('options (left hand): the same list, in the same place')
def _():
    set_hand(True); check_options('left')

def set_theme(n):
    """Pick a theme through the options screen (from the title or play)."""
    to_title(); open_options()
    while e.state()['settings']['theme'] != n: e.tap(130, opt_row_y(0)); e.run(6)
    e.tap(86, OPT_BACK_Y); e.run(30)

@scenario('CLEAR theme: yellow vowels, blue consonants, magenta rare letters; burning gems keep a light plate and a dark letter')
def _():
    set_hand(False); set_theme(4); e.start_classic()
    calm()
    for c in range(COLS):
        for r in range(ROWS): e.set_cell(c, r, TILE, 'a')
    e.set_cell(0, 0, TILE, 'r'); e.set_cell(0, 1, TILE, 'j'); e.set_cell(0, 2, TILE, 'b'); e.set_cell(0, 3, TILE, 'g')
    e.set_cell(2, 5, BURN, 'm'); e.set_cell(4, 3, BURN, 'q'); e.run(10)
    e.shot(f'{out}/rules_clear_play.png'); px = e.pixels()
    def body(c, r):
        x0, y0, x1, y1 = e.cell_rect(c, r); return px5(px, x0 + 5, y0 + 11)
    v, cons, rare, soft, other = body(3, 3), body(0, 0), body(0, 1), body(0, 2), body(0, 3)
    assert v[0] >= 20 and v[1] >= 16 and v[2] <= 12, f'CLEAR vowel should be yellow: {v}'
    assert cons[2] >= 20 and cons[0] <= 6, f'CLEAR consonant should be blue: {cons}'
    assert rare[0] >= 14 and rare[2] >= 14 and rare[1] <= 14, f'CLEAR rare letter should be magenta: {rare}'
    assert soft[1] >= 8 and soft[0] <= 4 and soft[2] >= 6, f'CLEAR soft letter should be teal: {soft}'
    assert max(other) <= 14 and abs(other[0] - other[2]) <= 4, f'CLEAR other letter should be grey: {other}'
    # the fire cue: the plate behind a burning letter is the light colour, the glyph is dark, a FIRE2 bar caps the gem
    for (c, r) in ((2, 5), (4, 3)):
        x0, y0, x1, y1 = e.cell_rect(c, r)
        assert count_color(px, x0 + 4, y0 + 3, x0 + 20, y0 + 20, (31, 22, 4), 1) > 90, f'burning ({c},{r}): no light plate'
        assert count_color(px, x0 + 4, y0 + 3, x0 + 20, y0 + 20, (10, 0, 0), 1) > 15, f'burning ({c},{r}): no dark glyph'
        assert count_color(px, x0 + 3, y0 + 1, x0 + 21, y0 + 3, (31, 24, 4), 1) > 20, f'burning ({c},{r}): no bar across the top'
    set_theme(0)

def msg_of(prefix): return e.state()['msg'].startswith(prefix)

def check_tutor(tag):
    """Follow the word/clue/reveal loop; only a complete password finishes the lesson."""
    left = e.bx == 82
    peek = 'HOLD R:' if left else 'HOLD L:'
    e.set_tutor(0); e.start_classic(); e.set_lives(3)
    e.run(260)                                              # the shelf intro (180 frames) runs out, then the prompt stays
    g = e.state(); assert g['tutorStep'] == 0 and g['msgTimer'] == -1 and g['msg'].startswith('SPELL A WORD:'), f'{tag}: step 0: {g["tutorStep"]} {g["msgTimer"]} {g["msg"]!r}'
    e.run(300); assert msg_of('SPELL A WORD:') and e.state()['msgTimer'] == -1, f'{tag}: the prompt must be sticky'
    e.shot(f'{out}/rules_tutor_0_{tag}.png')
    e.set_heat(0); e.set_burn(0, 99); e.set_turn(0)
    path = spell_cells('bed'); e.chain(path); e.press('A', settle=10)
    g = e.state(); assert g['tutorStep'] == 1 and g['msg'].startswith('NEW CLUE:') and g['msgTimer'] > 0, f'{tag}: the first word must explain its clue reward: {g["msg"]!r}'
    e.run(160); g = e.state(); assert g['msg'].startswith(peek) and g['msgTimer'] == -1, f'{tag}: after the first word: step {g["tutorStep"]} {g["msg"]!r}'
    e.shot(f'{out}/rules_tutor_1_{tag}.png')
    # a callout takes the line for its moment, then the prompt returns
    e.set_heat(0); path = spell_cells('bread'); e.chain(path); e.press('A', settle=4)
    g = e.state(); assert g['msg'].startswith('NEW CLUE:') and g['msgTimer'] > 0, f'{tag}: the earned clue should override the prompt: {g["msg"]!r}'
    e.run(160); g = e.state(); assert g['msg'].startswith(peek) and g['msgTimer'] == -1, f'{tag}: the prompt did not come back: {g["msg"]!r} {g["msgTimer"]}'
    # the first peel: a hole says what its number means (zero the back layer, give (C, 3) exactly one pass-letter neighbour)
    e.set_heat(0); e.set_burn(0, 99)
    for c in range(COLS):
        for r in range(ROWS): e.set_back(c, r, 0)
    nc, nr = e.neighbors(C, 3)[0]; e.set_back(nc, nr, 1)
    target = (C, 3); e.set_cell(C, 3, TILE, 'e'); e.run(5)
    e.peel(*target); g = e.state()
    assert g['peels'] == 1 and g['tutorStep'] == 2 and g['msgTimer'] > 0 and g['msg'].startswith('1: A PASS LETTER TOUCHES'), f'{tag}: hole message: step {g["tutorStep"]} {g["msg"]!r}'
    e.shot(f'{out}/rules_tutor_hole_{tag}.png')
    e.run(250); g = e.state(); assert g['tutorStep'] == 2 and g['msg'].startswith('USE CLUES') and g['msgTimer'] == -1, f'{tag}: after the hole message: {g["msg"]!r}'
    # The first found letter updates progress and leaves the objective active.
    e.set_back(C, 6, 1); e.set_cell(C, 6, TILE, 'e'); e.set_heat(0); e.set_burn(0, 99); e.run(5)
    e.peel(C, 6); g = e.state()
    assert g['found'][0] == 1 and g['tutorStep'] == 3 and g['msg'].startswith('FOUND 1/'), f'{tag}: progress: step {g["tutorStep"]} found {g["found"]} {g["msg"]!r}'
    assert g['tutorDone'] == 0, f'{tag}: one found letter must not complete the guide'
    e.shot(f'{out}/rules_tutor_rest_{tag}.png')
    e.run(250); g = e.state()
    assert g['tutorStep'] == 3 and g['tutorDone'] == 0 and g['msgTimer'] == -1, f'{tag}: progress guidance must stay until the shelf clears: {g["tutorStep"]} {g["tutorDone"]}'
    # Returning players can reach the goal directly from the password tracker.
    before = e.state(); e.tap(panel_x() + 35, 55, settle=25)
    g = e.state(); assert g['state'] == ST_GUIDE and g['guidePage'] == 0 and g['guideFrom'] == ST_PAUSE, f'{tag}: tracker must open goal help'
    for key in ('score', 'turn', 'peels', 'heat', 'found'):
        assert g[key] == before[key], f'{tag}: opening goal help changed {key}'
    e.press('B', settle=5); e.press('START', settle=10)
    assert e.state()['state'] == ST_PLAY and e.state()['tutorDone'] == 0
    for i in range(2, g['passLen'] + 1):
        e.set_heat(0); e.set_turn(0); e.set_burn(0, 99)
        e.set_back(5, i, i); e.set_cell(5, i, TILE, 'e'); e.peel(5, i)
    g = e.state()
    assert g['state'] == ST_PASSED and g['tutorStep'] == 4 and g['tutorDone'] == 1, f'{tag}: only the complete password finishes the guide'
    # once done, a new game has no prompts, and the old nudge is back as a fallback
    to_title(); e.start_classic(); e.run(260)
    g = e.state(); assert g['tutorStep'] == 4 and g['msg'] == '', f'{tag}: a finished guide must stay off: {g["tutorStep"]} {g["msg"]!r}'

@scenario('guided first shelf (right hand): word clue, peek, hole, progress, goal help and complete password')
def _():
    set_hand(False); check_tutor('right')

@scenario('guided first shelf (left hand): the same, with HOLD R in the prompts')
def _():
    set_hand(True); check_tutor('left')

@scenario('guided first shelf: a first peel that finds a pass letter, and a shelf cleared mid-guide ends it')
def _():
    set_hand(False)
    e.set_tutor(0); e.start_classic(); e.set_lives(3); e.run(260); e.set_heat(0); e.set_burn(0, 99); e.set_turn(0)
    path = spell_cells('bed'); e.chain(path); e.press('A', settle=10); assert e.state()['tutorStep'] == 1
    g = e.state(); c, r = e.secret_cells(g)[1]
    for cc, rr in e.burn_cells(g): e.set_cell(cc, rr, TILE, 'e')
    e.peel(c, r); g = e.state()
    assert g['found'][0] == 1 and g['msg'] == 'A PASS LETTER! PEEL AROUND IT' and g['tutorStep'] == 2, f'secret first: step {g["tutorStep"]} {g["msg"]!r}'
    e.run(250); g = e.state()
    assert g['tutorStep'] == 3 and g['msg'].startswith('FOUND 1/') and g['tutorDone'] == 0, f'after the first-peel message show unfinished password progress: {g["tutorStep"]} {g["msg"]!r}'
    # Clearing the complete password finishes the guide.
    for i in range(2, g['passLen'] + 1):
        e.set_heat(0); e.set_turn(0); e.set_burn(0, 99)
        g = e.state()
        for cc, rr in e.burn_cells(g): e.set_cell(cc, rr, TILE, 'e')
        c, r = e.secret_cells(g)[i]; e.peel(c, r)
    g = e.state(); assert g['state'] == ST_PASSED and g['tutorDone'] == 1 and g['tutorStep'] == 4, f'cleared: {g["state"]} done {g["tutorDone"]} step {g["tutorStep"]}'
    assert g['msgTimer'] != -1, 'no sticky prompt may survive into the results card'
    e.run(40); e.tap(e.bx + 100, 100); e.run(20)
    e.set_tutor(1)

@scenario('title tip cards: LEFT/RIGHT and L/R flip them, the dots follow, they turn by themselves every 420 frames')
def _():
    set_hand(False); to_title(); e.run(10)
    i0 = e.state()['tipIndex']
    e.press('RIGHT', settle=8); assert e.state()['tipIndex'] == (i0 + 1) % 3, 'RIGHT should show the next card'
    e.press('LEFT', settle=8); e.press('LEFT', settle=8); assert e.state()['tipIndex'] == (i0 + 2) % 3, 'LEFT twice wraps backwards'
    e.press('R', settle=8); e.press('L', settle=8); e.press('L', settle=8); assert e.state()['tipIndex'] == (i0 + 1) % 3, 'L and R flip as well'
    shots = []
    for k in range(3):
        i = e.state()['tipIndex']; e.run(12); e.shot(f'{out}/rules_tip_{i}.png'); px = e.pixels()
        for j in range(3):                                 # the dot of the card on show is a filled gold square, the others outlines
            lit = sum(1 for yy in (171, 172) for xx in (118 + j * 8 + 1, 118 + j * 8 + 2) if sum(px[xx, yy]) > 300)   # the frame colour varies: judge by brightness
            assert (lit >= 4) == (j == i), f'tip card {i}: dot {j} lit {lit}'
        over = [(x, y) for y in range(40, 168) for x in list(range(0, 11)) + list(range(246, 256)) if sum(px[x, y]) > 300 and not (x in (8, 9, 246, 247))]
        assert not over, f'tip card {i}: text reaches the plaque border, first {over[:3]}'
        e.press('RIGHT', settle=8)
    j = e.state()['tipIndex']
    e.run(430); assert e.state()['tipIndex'] == (j + 1) % 3, f'the card should turn by itself after about 420 frames: {j} -> {e.state()["tipIndex"]}'
    e.press('RIGHT', settle=8); k = e.state()['tipIndex']; e.run(300); e.press('RIGHT', settle=8)
    assert e.state()['tipIndex'] == (k + 1) % 3, 'a flip restarts the 420 frame timer'

@scenario('side-aware hints: HOLD L on the right-handed panel and title, HOLD R when left-handed')
def _():
    for left in (False, True):
        set_hand(left); e.start_classic(); calm(); e.run(8)
        X = panel_x(); px = e.pixels()
        # the sixth glyph of "HOLD ?: PEEK" is L or R at panel x + 30: R has a pixel on the right of its second row, L has none
        lit = sum(px[X + 34, 192 + 74 + 1]) > 100
        assert lit == left, f'{"left" if left else "right"}-handed panel hint: glyph at the third column lit={lit}'
        assert count_color(px, X, 192 + 74, X + 24, 192 + 81, (13, 13, 16), 2) > 20, 'the hint text is missing'
        e.shot(f'{out}/rules_hint_{"left" if left else "right"}.png')
        to_title(); e.run(20); e.shot(f'{out}/rules_title_hint_{"left" if left else "right"}.png')
        px = e.pixels()
        # "DRAG TO SPELL. L PEEKS": the L or R is the 16th character, at x BX(86 - 65 + 90); R has a pixel in the right column of its second row, L none
        lit = sum(px[e.bx + 115, 192 + 96 + 1]) > 100
        assert lit == left, f'title tagline for the {"left" if left else "right"} hand: lit={lit}'
    set_hand(False)

# ---- the in-game guide (item 19) ---------------------------------------------------------------
GUIDE_PAGES = 8
def guide_dot(i): return (79 + 14 * i, 178)           # the page dots (centres), 14 apart on the bottom row
GUIDE_PREV, GUIDE_NEXT = (18, 178), (238, 178)         # the 24 x 20 buttons in the bottom corners
def guide_back(left): return (26, 13) if left else (230, 13)   # BACK takes the stylus-side corner
GD_BACK_W = 47                                                  # source/gfx.c GD_BACK_W
def guide_back_check(tag, left):
    """The guide's BACK label (the widest 41 px) keeps two clear columns inside its outline and nothing lit beside it."""
    px = e.pixels(); bx = 6 if left else 256 - 6 - GD_BACK_W; rows = range(192 + 8, 192 + 20)
    inside = ui_lit(px, [bx + 1, bx + 2, bx + GD_BACK_W - 3, bx + GD_BACK_W - 2], rows)
    assert not inside, f'{tag}: the BACK label touches its outline: {inside[:3]}'
    outside = ui_lit(px, [bx - 2, bx - 1, bx + GD_BACK_W, bx + GD_BACK_W + 1], rows)
    assert not outside, f'{tag}: lit pixels beside the BACK button: {outside[:3]}'
    assert ui_lit(px, range(bx + 3, bx + GD_BACK_W - 3), rows), f'{tag}: no BACK label drawn'

def guide_open_from_title():
    e.tap(e.bx + 137, 15, settle=20)
    g = e.state(); assert g['state'] == ST_GUIDE and g['guideFrom'] == ST_TITLE and g['guidePage'] == 0, f'GUIDE did not open: {g["state"]} from {g["guideFrom"]} page {g["guidePage"]}'

def guide_margins(tag, page, ticks=60, step=1):
    """Watch a whole four second loop of both screens (a screenshot per tick) and fail on any lit pixel where text must
    not be: the touch screen's body keeps clear of the frame and the buttons, the top screen's captions and diagrams
    clear of the plaque border and of everything outside it."""
    bad = []
    for k in range(ticks):
        e.run(4 * step); px = e.pixels()
        for y in range(0, 192):                                   # top screen: nothing outside the plaque, nor in the two columns inside its border
            for x in list(range(0, 8)) + list(range(248, 256)) + ([10, 11, 244, 245] if 10 <= y < 182 else []):
                if sum(px[x, y]) > 200: bad.append(('top', x, y, k))
        for x in range(0, 256):                                   # ... nor in the rows above and below it, nor just inside its border
            for y in list(range(0, 8)) + list(range(184, 192)) + ([10, 11, 180, 181] if 10 <= x < 246 else []):
                if sum(px[x, y]) > 200: bad.append(('top', x, y, k))
        if bad: break
        if k % 10 == 0:                                           # the touch screen's text is static: a sample is enough
            for y in range(192 + 28, 192 + 164):
                for x in list(range(2, 12)) + list(range(243, 254)):
                    if sum(px[x, y]) > 200: bad.append(('touch', x, y - 192, k))
            for y in (192 + 165, 192 + 166, 192 + 167):
                for x in range(2, 254):
                    if sum(px[x, y]) > 200: bad.append(('touch', x, y - 192, k))
        if bad: break
    assert not bad, f'{tag} page {page + 1}: text out of bounds, first {bad[:4]}'

def check_guide(left):
    tag = 'left' if left else 'right'
    set_hand(left); to_title(); e.set_tutor(1); e.run(20)
    guide_open_from_title(); g = e.state()
    # eight pages with the NEXT button; every page screenshotted, animated, inside its bounds, at 60 fps
    prev = None
    for page in range(GUIDE_PAGES):
        g = e.state(); assert g['guidePage'] == page, f'{tag}: expected page {page}, on {g["guidePage"]}'
        e.run(50); e.shot(f'{out}/rules_guide_{tag}_{page + 1}.png'); a = e.pixels()
        e.run(36); b = e.pixels()
        moved = sum(1 for y in range(30, 160) for x in range(10, 246) if a[x, y] != b[x, y])
        assert moved > 20, f'{tag} page {page + 1}: the top-screen diagram does not move ({moved} px changed)'
        assert e.fps() == 120, f'{tag} page {page + 1}: fps {e.fps()}'
        guide_margins(tag, page)
        if page < GUIDE_PAGES - 1: e.tap(*GUIDE_NEXT, settle=10)
    # BACK sits on the stylus side: the other corner does nothing
    other = guide_back(not left)
    e.tap(*other, settle=10); assert e.state()['state'] == ST_GUIDE, f'{tag}: the far corner must not leave the guide'
    e.tap(*guide_back(left), settle=15); g = e.state(); assert g['state'] == ST_TITLE, f'{tag}: BACK did not return to the title: {g["state"]}'
    e.set_hand(left)

@scenario('guide (right hand): GUIDE opens it, eight animated pages with NEXT, 60 fps, nothing outside its bounds, BACK returns')
def _():
    check_guide(False)

@scenario('guide (left hand): the same; BACK and the page counter swap corners')
def _():
    check_guide(True)
    set_hand(False)

@scenario('guide navigation: d-pad, L/R, PREV, NEXT, the dots and A flip pages (wrapping); B, START and BACK return; B on the title opens it')
def _():
    set_hand(False); to_title(); e.set_tutor(1); e.run(20)
    guide_open_from_title()
    def page(): return e.state()['guidePage']
    e.press('RIGHT', settle=8); assert page() == 1, f'RIGHT: {page()}'
    e.press('LEFT', settle=8); assert page() == 0, f'LEFT: {page()}'
    e.press('LEFT', settle=8); assert page() == GUIDE_PAGES - 1, f'LEFT wraps to the last page: {page()}'
    e.press('RIGHT', settle=8); assert page() == 0, f'RIGHT wraps to the first page: {page()}'
    e.press('R', settle=8); e.press('R', settle=8); assert page() == 2, f'R: {page()}'
    e.press('L', settle=8); assert page() == 1, f'L: {page()}'
    e.tap(*GUIDE_NEXT, settle=8); assert page() == 2, f'NEXT: {page()}'
    e.tap(*GUIDE_PREV, settle=8); e.tap(*GUIDE_PREV, settle=8); assert page() == 0, f'PREV: {page()}'
    e.tap(*GUIDE_PREV, settle=8); assert page() == GUIDE_PAGES - 1, f'PREV on the first page wraps: {page()}'
    for i in (3, 0, 7, 5, 1):
        e.tap(*guide_dot(i), settle=8); assert page() == i, f'dot {i}: {page()}'
    e.tap(*guide_dot(7), settle=8); e.tap(128 - 4, 130, settle=8); assert page() == 7 and e.state()['state'] == ST_GUIDE, 'a tap on the text does nothing'
    e.press('A', settle=15); g = e.state(); assert g['state'] == ST_TITLE, f'A on the last page closes the guide: {g["state"]}'
    guide_open_from_title(); e.press('A', settle=8); assert page() == 1, f'A reads on: {page()}'
    e.press('B', settle=15); assert e.state()['state'] == ST_TITLE, 'B returns to the title'
    e.press('B', settle=15); g = e.state(); assert g['state'] == ST_GUIDE and g['guideFrom'] == ST_TITLE and g['guidePage'] == 0, f'B on the title opens the guide on its first page: {g["state"]} page {g["guidePage"]}'
    e.press('START', settle=15); assert e.state()['state'] == ST_TITLE, 'START returns to the title'
    # the other title buttons are untouched by the new corner
    e.tap(e.bx + 86, 170, settle=10); assert e.state()['state'] == ST_OPTIONS; e.press('B', settle=20)
    e.press('X', settle=10); assert e.state()['state'] == ST_STATS; e.press('B', settle=20)
    assert e.state()['state'] == ST_TITLE

@scenario('guide cue: the GUIDE button pulses and the tip line says NEW HERE? until tutorDone, then both rest')
def _():
    for left in (False, True):
        set_hand(left); to_title(); e.run(20)
        def sample(n=14):
            seen = set()
            for _ in range(n):
                px = e.pixels(); seen.add((px[e.bx + 130, 192 + 7], px[e.bx + 120, 192 + 15])); e.run(3)
            return seen
        def cue_text():
            px = e.pixels(); return sum(1 for y in range(156, 168) for x in range(40, 216) if sum(px[x, y]) > 250)
        e.set_tutor(0); e.run(8)
        assert e.state()['tutorDone'] == 0
        pulsing = sample(); assert len(pulsing) >= 4, f'{"left" if left else "right"}: the GUIDE button should pulse until tutorDone: {len(pulsing)} colours'
        assert cue_text() > 60, 'NEW HERE? TAP GUIDE is missing from the title tip card'
        def tip_pixels():
            return e.emu.screenshot().convert("RGB").crop((40,156,216,168)).tobytes()
        before = tip_pixels()
        e.shot(f'{out}/rules_guide_cue_{"left" if left else "right"}.png')
        e.set_tutor(1); e.run(8)
        assert len(sample()) == 1, f'{"left" if left else "right"}: the GUIDE button should rest once the guide is done'
        after = tip_pixels()
        assert after != before, 'the NEW HERE cue should change after tutorDone'
        assert cue_text() > 60, 'the unlocked Word Hunt shortcut should replace the training cue'
        e.set_tutor(0); e.run(8)
        assert tip_pixels() == before, 'the training cue should return when training is reset'
    set_hand(False)

@scenario('guide from the pause menu: HOW TO PLAY row, B and START return to the pause menu, the shelf is untouched')
def _():
    for left in (False, True):
        set_hand(left); e.start_classic(); calm(); e.set_lives(3)
        x = e.bx + 86
        g0 = e.state()
        e.press('START', settle=10); assert pause_rows() == ['RESUME', 'RESTART', 'GUIDE', 'QUIT']
        e.shot(f'{out}/rules_pause_guide_{"left" if left else "right"}.png')
        e.press('DOWN', settle=3); e.press('DOWN', settle=3); e.press('A', settle=15)
        g = e.state(); assert g['state'] == ST_GUIDE and g['guideFrom'] == ST_PAUSE and g['guidePage'] == 0, f'the pause row did not open the guide: {g["state"]} from {g["guideFrom"]}'
        e.press('RIGHT', settle=8); e.press('RIGHT', settle=8); assert e.state()['guidePage'] == 2
        e.run(40); e.shot(f'{out}/rules_guide_from_pause_{"left" if left else "right"}.png')
        e.press('B', settle=15); g = e.state(); assert g['state'] == ST_PAUSE and g['pauseRow'] == 2, f'B returns to the pause menu on its HOW TO PLAY row: {g["state"]} row {g["pauseRow"]}'
        for k in ('score', 'turn', 'lives', 'peels', 'chainLen', 'heat'): assert g[k] == g0[k], f'the guide changed {k}: {g0[k]} -> {g[k]}'
        assert g['cell'] == g0['cell'], 'the guide changed the board'
        # a tap: the first tap on the row lights it (it is already lit), so one tap opens; START returns
        e.tap(x, pause_row_y(2), settle=15); assert e.state()['state'] == ST_GUIDE, 'a tap on the lit HOW TO PLAY row opens the guide'
        e.press('START', settle=15); assert e.state()['state'] == ST_PAUSE, 'START in the guide returns to the pause menu'
        e.tap(240, 100, settle=5)                       # a tap in the pause menu away from the rows does nothing
        assert e.state()['state'] == ST_PAUSE
        assert e.fps() == 120, 'pause fps after the guide'
        e.press('START', settle=20); assert e.state()['state'] == ST_PLAY, 'RESUME after the guide'
        # a Daily pause menu has no RESTART: GUIDE is its second row
        to_title(); e.set_clock(20260115); e.set_daily(0, 0, 0)
        e.press('SELECT', settle=120); assert e.state()['mode'] == 1
        e.press('START', settle=10); assert pause_rows() == ['RESUME', 'GUIDE', 'QUIT']
        e.press('DOWN', settle=3); e.press('A', settle=15); g = e.state()
        assert g['state'] == ST_GUIDE and g['guideFrom'] == ST_PAUSE, f'Daily pause GUIDE row: {g["state"]}'
        e.press('B', settle=15); assert e.state()['state'] == ST_PAUSE
        e.press('START', settle=20); assert e.state()['state'] == ST_PLAY
        to_title(); e.set_clock(0)
    set_hand(False)

# ---- the guide's and the guided shelf's motion (amendment to item 19) -----------------------------
def top_bytes():
    """The diagram region of the top screen (inside the plaque, under the header rule) as raw bytes."""
    return e.emu.screenshot().convert('RGB').crop((12, 28, 244, 164)).tobytes()

def body_lit():
    """Lit pixels in the touch screen's text area (the words of the page)."""
    px = e.pixels()
    return sum(1 for y in range(192 + 29, 192 + 165) for x in range(12, 244) if sum(px[x, y]) > 150)

@scenario('guide animation: every page moves frame to frame, the loop closes exactly after 64 ticks, 60 fps on every page')
def _():
    set_hand(False); to_title(); e.set_tutor(1); e.run(20)
    guide_open_from_title()
    for page in range(GUIDE_PAGES):
        e.tap(*guide_dot(page), settle=40)
        assert e.state()['guidePage'] == page
        seq = []
        for k in range(64): e.run(4); seq.append(top_bytes())
        again = []
        for k in range(64): e.run(4); again.append(top_bytes())
        distinct = len(set(seq)); changes = sum(1 for a, b in zip(seq, seq[1:]) if a != b)
        assert distinct >= 12 and changes >= 20, f'page {page + 1}: the diagram barely moves: {distinct} distinct pictures, {changes} changes over 64 ticks'
        bad = [k for k in range(64) if seq[k] != again[k]]
        assert not bad, f'page {page + 1}: the loop does not close: pictures differ after exactly 256 frames at ticks {bad[:6]}'
        assert e.fps() == 120, f'page {page + 1}: fps {e.fps()}'
    # screenshots of the start, middle and end of each loop, in both hands, for reading
    for left in (False, True):
        if left: e.press('B', settle=20); set_hand(True); to_title(); e.run(20); guide_open_from_title()
        for page in range(GUIDE_PAGES):
            e.tap(*guide_dot(page), settle=2)
            for name, frames in (('start', 14), ('mid', 100), ('end', 110)):
                e.run(frames); e.shot(f'{out}/rules_guide_anim_{"left" if left else "right"}_{page + 1}_{name}.png')
    e.press('B', settle=20); set_hand(False)

@scenario('guide text: the words type in line by line, any key or tap finishes them at once, a page flip starts again')
def _():
    set_hand(False); to_title(); e.set_tutor(1); e.run(20)
    guide_open_from_title(); e.run(100)
    full = body_lit(); assert full > 300, f'the page shows no text: {full}'
    e.tap(*GUIDE_NEXT, settle=0); e.run(9); early = body_lit()
    assert early < full * 0.3, f'the words should still be typing in 9 frames after a flip: {early} of {full}'
    e.run(120); assert body_lit() > 300
    e.tap(*GUIDE_NEXT, settle=0); e.run(100); full2 = body_lit()
    e.tap(*GUIDE_NEXT, settle=0); e.run(10); half = body_lit()
    e.press('X', hold=2, settle=3); e.run(3); skipped = body_lit()           # X does nothing in the guide but finish the typing
    assert e.state()['state'] == ST_GUIDE
    assert skipped > half * 1.6 and skipped > 300, f'a key press must finish the typing at once: {half} -> {skipped}'
    e.run(120); assert abs(body_lit() - skipped) < 20, 'the skipped page should be the finished page'
    e.press('B', settle=20)

@scenario('guide buttons: PREV and NEXT pulse until one is used, the dots show the page and ring on a flip')
def _():
    set_hand(False); to_title(); e.set_tutor(1); e.run(20)
    e.poke(POKE_GUIDENAV)                        # as on a fresh boot: the buttons have not been used yet
    guide_open_from_title(); e.run(90)
    def nav_colours():
        seen = set()
        for _ in range(16):
            px = e.pixels(); seen.add(px[6, 192 + 175]); e.run(3)
        return seen
    first = nav_colours()
    assert len(first) >= 3, f'the nav buttons should pulse before first use: {len(first)} colours'
    e.tap(*GUIDE_NEXT, settle=100)
    assert len(nav_colours()) == 1, 'the nav buttons should rest after being used once'
    e.press('B', settle=20)
    guide_open_from_title(); e.run(90)
    assert len(nav_colours()) == 1, 'the pulse stays off for the session once used'
    e.press('B', settle=20)

def cue_ring_pixels(x0, y0, x1, y1):
    px = e.pixels()
    return sum(1 for y in range(192 + y0, 192 + y1) for x in range(x0, x1) if sum(px[x, y]) > 360)

@scenario('guided shelf cues: a ghost drag once after idle seconds, a ring and pointer on the tail gem, the PEEK button, the armed cell')
def _():
    for left in (False, True):
        set_hand(left); to_title(); e.set_tutor(0); e.start_classic(); e.set_lives(3)
        tag = 'left' if left else 'right'
        assert e.state()['cue'] == 0, 'no cue in the first seconds'
        # the ghost drag: after about three idle seconds, once, tracing a real word of three or more gems
        n = 0
        while e.state()['cue'] != 1 and n < 700: e.run(4); n += 4
        g = e.state(); assert g['cue'] == 1 and g['hintLen'] >= 3, f'{tag}: no ghost drag after idling ({g["cue"]}, hint {g["hintLen"]})'
        assert g['tutorStep'] == 0 and g['chainLen'] == 0
        e.run(10); e.shot(f'{out}/rules_cue_ghost_{tag}.png'); assert e.fps(60) == 60, f'{tag}: fps during the ghost drag'
        assert e.state()['cue'] == 1
        e.run(60 + 3 * 18); assert e.state()['cue'] == 0, f'{tag}: the ghost drag should end by itself'
        e.run(500); assert e.state()['cue'] == 0, f'{tag}: the ghost drag shows once per shelf'
        # touching during a fresh ghost cancels it at once
        fresh_shelf(); e.set_tutor(0); e.set_lives(3); n = 0
        while e.state()['cue'] != 1 and n < 700: e.run(4); n += 4
        assert e.state()['cue'] == 1
        e.emu.input.touch_set_pos(*e.center(0, 0)); e.run(3)
        assert e.state()['cue'] == 0, f'{tag}: a touch must stop the ghost drag'
        e.emu.input.touch_release(); e.run(5)
        # a valid chain: no cue while the stylus is down, a ring and a pointer on the tail gem once it lifts
        fresh_shelf(); e.set_tutor(0); e.set_heat(0); e.set_burn(0, 99); e.set_turn(0)
        path = spell_cells('bed'); e.chain(path, release=False); e.run(6)
        g = e.state(); assert g['chainLen'] == 3 and g['cue'] == 0, f'{tag}: no cue under a held chain: {g["cue"]}'
        e.emu.input.touch_release(); e.run(14)
        g = e.state(); assert g['cue'] == 2, f'{tag}: the tail gem of a valid chain should be pointed at: {g["cue"]}'
        e.shot(f'{out}/rules_cue_tail_{tag}.png'); assert e.fps() == 120, f'{tag}: fps with the tail cue'
        c, r = path[-1]; x0, y0, x1, y1 = e.cell_rect(c, r)
        ring = cue_ring_pixels(x0 - 4, y0 - 6 - 192, x1 + 4, y1 + 4 - 192)
        e.press('A', settle=10)                       # the word scores: the cue stops the moment it is done
        g = e.state(); assert g['tutorStep'] == 1, f'{tag}: the word did not score'
        assert g['cue'] == 3, f'{tag}: the PEEK button should be pointed at now: {g["cue"]}'
        e.run(10); e.shot(f'{out}/rules_cue_peek_{tag}.png'); assert e.fps() == 120, f'{tag}: fps with the PEEK cue'
        X = panel_x()
        assert cue_ring_pixels(X - 3, 172, X + 80, 192) > 40, f'{tag}: no ring drawn around the PEEK button'
        e.hold('L', True); e.run(8)
        assert e.state()['cue'] == 0, f'{tag}: the PEEK cue should stop once peek is held'
        e.emu.input.touch_set_pos(*e.center(C, 2)); e.run(10)
        g = e.state(); assert g['armed'] == 1 and g['cue'] == 4, f'{tag}: the armed cell should be pointed at: armed {g["armed"]} cue {g["cue"]}'
        e.shot(f'{out}/rules_cue_armed_{tag}.png'); assert e.fps() == 120, f'{tag}: fps with the armed cue'
        e.emu.input.touch_release(); e.run(30); e.hold('L', False); e.run(10)
        g = e.state(); assert g['cue'] == 3 and g['tutorStep'] >= 2, f'{tag}: after the peel guidance must continue toward the password: {g["cue"]} step {g["tutorStep"]}'
        # a finished guide shows no cues at all
        to_title(); e.set_tutor(1); e.start_classic(); e.run(500)
        assert e.state()['cue'] == 0, f'{tag}: a finished guide must not point at things'
    set_hand(False)

@scenario('guided prompt: a sticky prompt slides in and settles instead of popping')
def _():
    set_hand(False); to_title(); e.set_tutor(0); e.start_classic(); e.set_lives(3); e.run(260)
    e.set_heat(0); e.set_burn(0, 99); e.set_turn(0)
    path = spell_cells('bed'); e.chain(path); e.press('A', settle=2)
    n = 0
    while not (e.state()['msgTimer'] == -1 and e.state()['msg'].startswith('HOLD')) and n < 400: e.run(1); n += 1
    assert n < 400, 'the peek prompt never came'
    def left_edge():
        px = e.pixels(); xs = [x for y in range(163, 175) for x in range(12, 244) if sum(px[x, y]) > 120]
        return min(xs) if xs else None, max(xs) if xs else None
    seen = []
    for _ in range(14): seen.append(left_edge()); e.run(2)
    e.run(60); settled = left_edge()
    xs = [a for a, b in seen if a is not None]
    assert xs and max(xs) >= settled[0] + 4, f'the prompt should start off to the right of its place: edges {seen} settled {settled}'
    assert len(set(xs)) >= 3, f'the prompt should glide through several positions: {xs}'
    assert settled[1] <= 242, f'the settled prompt touches the border: {settled}'
    e.shot(f'{out}/rules_prompt_slide.png')

# ---- ten languages (item 21) ----------------------------------------------------------------------
import struct as _struct
LANG_DIR = os.path.join(REPO, 'data', 'lang')
def read_pools(code):
    """data/lang/<code>/pools.bin (WPP1): (theme names, words[theme][length] as lists)."""
    b = open(os.path.join(LANG_DIR, code, 'pools.bin'), 'rb').read()
    assert b[:4] == b'WPP1'; n = _struct.unpack_from('<I', b, 4)[0]
    names, counts = [], []
    for t in range(n):
        o = 8 + 20 * t; names.append(b[o:o + 8].split(b'\0')[0].decode()); counts.append(_struct.unpack_from('<6H', b, o + 8))
    pos = 8 + 20 * n; words = []
    for t in range(n):
        per = {}
        for k in range(6):
            ln = 4 + k; per[ln] = [b[pos + i * ln:pos + (i + 1) * ln].decode() for i in range(counts[t][k])]; pos += counts[t][k] * ln
        words.append(per)
    return names, words
def read_letters(code):
    """data/lang/<code>/letters.bin (WPL1): (tile weights, letter values, qu flag, vowel mask)."""
    b = open(os.path.join(LANG_DIR, code, 'letters.bin'), 'rb').read()
    assert b[:4] == b'WPL1' and len(b) == 68
    return list(b[16:42]), list(b[42:68]), b[4] & 1, _struct.unpack_from('<I', b, 12)[0]
LANG_WORDS = {'es': 'casa', 'fr': 'chat', 'de': 'haus', 'it': 'casa', 'pt': 'gato', 'nl': 'huis', 'sv': 'hus', 'pl': 'dom', 'da': 'hus', 'fi': 'talo'}
LOAD_MS = {}

def lang_title(idx):
    """To the title in language idx (loading happens on the title)."""
    to_title(); e.set_language(idx)
    g = e.state(); assert g['state'] == ST_TITLE and g['language'] == idx, f'language {idx}: state {g["state"]} language {g["language"]}'
    LOAD_MS[LANG_CODES[idx]] = g['loadMs']
    assert g['loadMs'] < 2000, f'{LANG_CODES[idx]} took {g["loadMs"]} ms to load (limit 2000)'

@scenario('languages: the NitroFS filesystem holds all ten, every language loads in under two seconds, the title shows its name')
def _():
    set_hand(False); to_title()
    g = e.state(); assert g['langMask'] & 0x7FF == 0x7FF, f'languages on the ROM filesystem: {g["langMask"] & 0x7FF:011b}'
    e.set_language(0); e.shot(f'{out}/rules_lang_title_en.png')
    for i in range(1, 11):
        lang_title(i); e.run(40)
        assert e.fps() == 120, f'{LANG_CODES[i]}: title fps'
        e.shot(f'{out}/rules_lang_title_{LANG_CODES[i]}.png')
        px = e.pixels()      # the tag is lit inside its box (x 16..108, y 7..24)
        lit = sum(1 for y in range(199, 216) for x in range(18, 106) if sum(px[x, y]) > 250)
        assert lit > 30, f'{LANG_CODES[i]}: the language tag looks empty ({lit} lit px)'
    print('   load ms:', ' '.join(f'{c}={LOAD_MS[c]}' for c in LANG_CODES[1:]))
    lang_title(0); assert e.state()['language'] == 0
    e.set_language(99); assert e.state()['language'] == 0, 'an unknown language must read as English'

def lang_shelf(idx, tag='right'):
    """Start a Classic shelf in language idx and check the pass and the tiles."""
    code = LANG_CODES[idx]
    lang_title(idx); e.start_classic(); e.set_heat(0); e.set_burn(0, 99)
    g = e.state(); assert g['state'] == ST_PLAY and g['language'] == idx
    names, words = read_pools(code); weights, values, qu, vowels = read_letters(code)
    assert g['pass'] in words[g['passTheme']][g['passLen']], f'{code}: pass {g["pass"]!r} is not in theme {names[g["passTheme"]]} at length {g["passLen"]}'
    tiles = {g['cell'][c][r][0] for c in range(COLS) for r in range(ROWS)}
    bad = [chr(97 + l) for l in tiles if weights[l] == 0]
    assert not bad, f'{code}: tiles use letters the language has no tile for: {bad}'
    return g, names

@scenario('languages: switch by poke, start a shelf, the pass is in that language\'s pool and the tiles use its letters (all ten)')
def _():
    set_hand(False)
    for i in range(1, 11):
        g, names = lang_shelf(i)
        # the bag keeps dealing its letters: refill the whole board a few times through words, then look again
        weights = read_letters(LANG_CODES[i])[0]
        e.run(30); assert e.fps() == 120, f'{LANG_CODES[i]}: play fps'
        # peek and results card later; here the plaque and HUD
        e.shot(f'{out}/rules_lang_shelf_{LANG_CODES[i]}.png')
    lang_title(0)

@scenario('languages: a known word spelled through the real touch path scores and enters the ledger (all ten)')
def _():
    set_hand(False)
    for i in range(1, 11):
        code = LANG_CODES[i]; word = LANG_WORDS[code]
        lang_shelf(i); e.set_heat(0); e.set_burn(0, 99); e.set_turn(0)
        path = spell_cells(word, c=C, r0=1)
        sc = e.state()['score']
        e.chain(path); g = e.state()
        assert g['chainLen'] == len(word) and g['chainScore'] > 0, f'{code}: {word} did not chain / has no value: {g["chainLen"]} {g["chainScore"]}'
        want = g['chainScore']
        e.tap(*e.center(*path[-1]), settle=40)                 # tap the tail gem: the submit
        g = e.state()
        assert g['lastWord'] == word and g['score'] == sc + want and g['ledgerN'] == 1, f'{code}: {word}: lastWord {g["lastWord"]!r} score {g["score"]} (+{g["score"] - sc}, wanted +{want}) ledger {g["ledgerN"]}'
        # a made-up word is refused and costs nothing
        bad = word[0] + 'zq' + word[-1] if code in ('es', 'fr', 'de', 'it', 'pt') else word[0] + 'zx' + word[-1]
        path = spell_cells(bad, c=C + 1 if C < 6 else C - 1, r0=1); sc = e.state()['score']; e.chain(path); e.press('A', settle=20)
        g = e.state(); assert g['score'] == sc and g['lastWord'] == word, f'{code}: {bad} should not score'
    lang_title(0)

@scenario('languages: the score of a word uses the language\'s own letter values (Spanish Z and Polish W against English)')
def _():
    set_hand(False)
    lang_shelf(1); e.set_turn(0); e.set_heat(0); e.set_burn(0, 99)
    weights, values, qu, vowels = read_letters('es')
    path = spell_cells('casa', c=C, r0=0); e.chain(path)
    got = e.state()['chainScore']
    want = Emu.word_score([ord(ch) - 97 for ch in 'casa'])
    # chainScore = letter values (Spanish table) x 1 x 10 for a 4-letter word
    es_val = sum(values[ord(ch) - 97] for ch in 'casa') * 10
    assert got == es_val, f'es casa preview {got}, the Spanish table says {es_val} (English would say {want})'
    e.emu.input.touch_release(); e.run(5)
    lang_title(0)

@scenario('languages: the options row cycles through every language (right half forward, left back), SPELLING reads ENGLISH ONLY, BACK keeps it')
def _():
    set_hand(False); to_title(); e.set_language(0); open_options()
    for _ in range(8): e.press('DOWN', settle=3)
    assert e.state()['optRow'] == 8, f'optRow {e.state()["optRow"]}'
    seq = []
    for i in range(1, 11):
        e.tap(130, opt_row_y(8), settle=10)
        n = 0
        while e.state()['language'] != i and n < 400: e.run(5); n += 5      # the load blocks for a moment
        g = e.state(); assert g['language'] == i and g['state'] == ST_OPTIONS, f'row tap {i}: language {g["language"]} state {g["state"]}'
        e.run(30); e.shot(f'{out}/rules_lang_options_{LANG_CODES[i]}.png')
        px = e.pixels()
        assert e.fps() == 120, f'{LANG_CODES[i]}: options fps'
        # nothing of the value text reaches the row's chevrons: the row is label | < value > inside x 12..160
        row_y = 192 + 32 + 13 * 8
        over = [(x, y) for y in range(row_y, row_y + 13) for x in range(162, 170) if sum(px[x, y]) > 250]
        assert not over, f'{LANG_CODES[i]}: the LANGUAGE row reaches past the list: {over[:3]}'
        # SPELLING in another language: a note without chevrons, and a tap changes nothing
        e.tap(130, opt_row_y(7), settle=10)
        assert e.state()['spelling'] == 0, 'SPELLING must be ignored outside English'
        if i in (1, 6): e.shot(f'{out}/rules_lang_spelling_{LANG_CODES[i]}.png')
        assert e.state()['optRow'] == 7                         # a tap lights its row
        e.press('DOWN', settle=3); assert e.state()['optRow'] == 8
    e.tap(130, opt_row_y(8), settle=10)                                     # past Finnish: back to English
    n = 0
    while e.state()['language'] != 0 and n < 400: e.run(5); n += 5
    assert e.state()['language'] == 0, 'the cycle should wrap to English'
    e.tap(40, opt_row_y(8), settle=10)                                      # the left half steps back: Finnish
    n = 0
    while e.state()['language'] != 10 and n < 400: e.run(5); n += 5
    assert e.state()['language'] == 10, f'left of ENGLISH should be SUOMI, got {e.state()["language"]}'
    e.tap(130, opt_row_y(8), settle=10); n = 0
    while e.state()['language'] != 0 and n < 400: e.run(5); n += 5
    e.tap(130, opt_row_y(7), settle=10); assert e.state()['spelling'] == 1, 'SPELLING works again in English'
    e.tap(40, opt_row_y(7), settle=10); assert e.state()['spelling'] == 0
    e.tap(86, OPT_BACK_Y); e.run(30)
    assert e.state()['state'] == ST_TITLE

@scenario('languages: the title tag cycles the language, LIBRARY COMMON works per language, English comes back whole')
def _():
    set_hand(False); to_title(); e.set_language(0)
    e.tap(40, 15, settle=10); assert e.state()['state'] == ST_LANGPICK, 'tapping the tag opens the language chooser'
    e.shot(f'{out}/rules_lang_picker.png'); px = e.pixels()
    edge = [(x, y) for y in range(192 + 20, 192 + 168) for x in list(range(5, 11)) + list(range(161, 169)) if sum(px[x, y]) > 250 and sum(px[x, y]) < 700 and False] or [(x, y) for y in range(192 + 24, 192 + 165) for x in list(range(5, 11)) + list(range(161, 169)) if sum(px[x, y]) > 250]
    assert not edge, f'the chooser reaches the frame: {edge[:3]}'
    e.tap(60, 22 + 13 * 1 + 6, settle=10); n = 0     # the second row: Espanol
    while e.state()['language'] != 1 and n < 400: e.run(5); n += 5
    assert e.state()['language'] == 1 and e.state()['state'] == ST_TITLE, 'tapping a row of the chooser should load it'
    e.tap(150, 15, settle=10); assert e.state()['state'] == ST_GUIDE, 'the GUIDE button beside the tag must still open the guide'
    e.press('B', settle=20)
    e.tap(40, 15, settle=10); assert e.state()['state'] == ST_LANGPICK
    e.press('DOWN', settle=3); e.press('A', settle=3); n = 0      # d-pad and A: Francais
    while e.state()['language'] != 2 and n < 400: e.run(5); n += 5
    assert e.state()['language'] == 2 and e.state()['state'] == ST_TITLE
    # a shelf in French, then English again: the same words and the same letter tables as before
    lang_shelf(2)
    g = e.state(); assert g['library'] == 0
    lang_title(0)
    start = calm()
    e.set_heat(0); e.set_burn(0, 99)
    p = spell_cells('bed'); pv, gain, g = spell(p)
    assert gain == pv == Emu.word_score('bed') and g['lastWord'] == 'bed', f'English after the languages: {pv} {gain}'

@scenario('languages: selecting the active language keeps the title board stable, and B cancels the chooser')
def _():
    set_hand(False); to_title(); e.set_language(0); e.run(10)
    before = e.state()
    e.tap(40, 15, settle=10)
    assert e.state()['state'] == ST_LANGPICK, 'the title language tag opens the chooser'
    e.press('A', settle=10)  # English selected again: no dictionary reload, no board reroll
    after = e.state()
    assert after['state'] == ST_TITLE and after['language'] == 0
    assert after['pass'] == before['pass'] and after['cell'] == before['cell'] and after['back'] == before['back'], (
        'selecting the current language must not regenerate the title board')
    e.tap(40, 15, settle=10)
    assert e.state()['state'] == ST_LANGPICK
    e.press('B', settle=10)
    assert e.state()['state'] == ST_TITLE and e.state()['language'] == 0, 'B cancels language switching'
    e.tap(40, 15, settle=10)
    assert e.state()['state'] == ST_LANGPICK, 'language tag did not reopen the chooser after B'
    e.press('UP', settle=10)
    assert e.state()['state'] == ST_LANGPICK, 'UP unexpectedly closed the chooser'
    e.press('A', settle=20)
    n = 0
    while (e.state()['state'] != ST_TITLE or e.state()['language'] != 10) and n < 400:
        e.run(5); n += 5       # loading a full Finnish dictionary can stall emulator frames
    g = e.state()
    assert g['state'] == ST_TITLE and g['language'] == 10, (
        f'UP from English should wrap to Finnish, state={g["state"]}, '
        f'language={g["language"]}, mask={g["langMask"]:#x}, loadMs={g["loadMs"]}')
    lang_title(0)

@scenario('languages: a shelf of each language, both hands, a nine-letter pass and long theme names stay inside the plaque and HUD')
def _():
    for left in (False, True):
        set_hand(left)
        for i in range(1, 11):                         # every language (RELIURE, BOKBAND, KSIAZKI are seven-letter theme names)
            lang_shelf(i); e.set_heat(0); e.set_burn(0, 99)
            g = e.state(); tag = 'left' if left else 'right'
            assert 0 < len(g['msg']) <= 39, f'{LANG_CODES[i]}: shelf intro {g["msg"]!r}'
            px = e.pixels()          # the shelf intro line on the top screen: nothing lit in the frame columns or past the plaque
            edge = [(x, y) for y in range(0, 192) for x in list(range(0, 8)) + list(range(249, 256)) if sum(px[x, y]) > 250]
            assert not edge, f'{LANG_CODES[i]} {tag}: intro line reaches the top frame: {edge[:3]}'
            e.shot(f'{out}/rules_lang_intro_{LANG_CODES[i]}_{tag}.png')
            e.set_pass(9, 0b101010101); e.set_score(999999); e.set_turn(150); e.run(20)
            e.shot(f'{out}/rules_lang_worst_{LANG_CODES[i]}_{tag}.png'); px = e.pixels()
            bad = lit_outside_panel(px); assert not bad, f'{LANG_CODES[i]} {tag}: panel text reaches the margin: {bad[:3]}'
            top = [(x, y) for y in range(0, 192) for x in list(range(0, 8)) + list(range(249, 256)) if sum(px[x, y]) > 250]
            assert not top, f'{LANG_CODES[i]} {tag}: top screen text reaches the border: {top[:3]}'
            cadence = e.fps()
            assert cadence == 120, f'{LANG_CODES[i]} {tag}: {cadence}/120 game frames'
    set_hand(False); lang_title(0)

@scenario('languages: the results card in every language (a perfect pass), screenshots, fps, then English again')
def _():
    set_hand(False)
    for i in range(1, 11):
        code = LANG_CODES[i]
        lang_shelf(i); e.set_lives(3); e.set_turn(0)
        path = spell_cells(LANG_WORDS[code], c=C, r0=2); e.chain(path); e.tap(*e.center(*path[-1]), settle=40)   # one word, so BEST WORD shows it
        assert e.state()['lastWord'] == LANG_WORDS[code]
        g = e.state()
        for k in range(1, g['passLen'] + 1):
            e.set_heat(0); e.set_turn(0); e.set_burn(0, 99)
            g = e.state()
            for c, r in e.burn_cells(g): e.set_cell(c, r, TILE, 'e')
            c, r = e.secret_cells(g)[k]; e.peel(c, r)
        g = e.state(); assert g['state'] == ST_PASSED, f'{code}: shelf not cleared: {g["state"]}'
        e.run(120); e.shot(f'{out}/rules_lang_results_{code}.png')
        assert e.fps() == 120, f'{code}: results fps'
        px = e.pixels()
        top = [(x, y) for y in range(192, 384) for x in list(range(0, 4)) + list(range(252, 256)) if sum(px[x, y]) > 360]
        assert not top, f'{code}: the results card reaches the screen edge: {top[:3]}'
    to_title(); lang_title(0)

@scenario('guided ghost cadence: every translated first shelf presents one frame per scan, both hands, with a nine-letter pass and six-digit score')
def _():
    from wp import symbol
    front_address = symbol(e.rom_elf, 'vramFront')
    def front():
        return int.from_bytes(bytes(e.mem.unsigned[front_address:front_address + 4]), 'little')

    tutor_done = e.state()['tutorDone']
    e.set_tutor(0)                         # exercise the first-shelf ghost even when this scenario runs alone
    try:
        for left in (False, True):
            set_hand(left)
            for i in range(1, 11):
                lang_shelf(i); e.set_heat(0); e.set_burn(0, 99)
                e.set_pass(9, 0b101010101); e.set_score(999999); e.set_turn(150); e.run(20)
                before = e.state(); tag = f'{LANG_CODES[i]} {"left" if left else "right"}'
                assert before['tutorStep'] == 0 and before['msgTimer'] == -1, f'{tag}: the guided prompt must be active'
                assert before['cue'] == 1 and before['hintLen'] >= 3, f'{tag}: the automatic ghost did not start'

                # DBG.frame is updated before drawing: a lost VBlank can be
                # followed by two flips inside one scan, hiding the stall in
                # a 120-update total. Also require a new front bank on every
                # scan, through the ghost's moving pointer and expanding rings.
                previous = front(); missed = []
                for frame in range(1, 121):
                    e.run(1); current = front()
                    if current == previous:
                        missed.append((frame, e.mem.register_arm9.pc & 0xFFFFFFFF))
                    previous = current
                updates = e.state()['frame'] - before['frame']
                if missed or updates != 120:
                    e.shot(f'{out}/rules_ghost_cadence_{LANG_CODES[i]}_{"left" if left else "right"}.png')
                assert updates == 120, f'{tag}: {updates}/120 game frames during the guided ghost'
                assert not missed, f'{tag}: no front-buffer swap on scan(s) {[(n, hex(pc)) for n, pc in missed]}'
    finally:
        set_hand(False); lang_title(0); e.set_tutor(tutor_done)

# ---- music: the sequencer through the debug mirror (nothing here is judged by ear) -------------
SFX_TAP, SFX_UNTAP, SFX_INVALID, SFX_PEEL, SFX_SCORCH, SFX_IGNITE, SFX_FIRESTEP, SFX_MENU = range(8)

# The songs: the same tables the ROM was built from (tools/music/songs_src.py through build_songs.py), so a scenario
# can state what the mirror must read for whichever song is playing.
sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), 'tools', 'music'))
import build_songs as _bs, songs_src as _ss
TUNES = _bs.build(_ss.SONGS)
OCT8 = [4186, 4435, 4699, 4978, 5274, 5588, 5920, 6272, 6645, 7040, 7459, 7902]
def note_hz(n):
    sh = 9 - n // 12
    return ((OCT8[n % 12] + (1 << (sh - 1))) >> sh) if sh > 0 else OCT8[n % 12] << -sh
def tune(m): return TUNES[m['song']]
def tdata(m): return TUNES[m['song']]['d']
def by_role(role): return [i for i, t in enumerate(TUNES) if t['d']['role'] == role]
def hook_midi(m, deg, chord, octave=None):
    d = tdata(m); dd = deg - 1; o, dd = divmod(dd, 7); semi = _bs.SCALES[d['mode']][dd]
    if d.get('harm') and chord == 5 and dd == 6: semi = 11
    return d['root'] + semi + 12 * (o + (d.get('lead_oct', 1) if octave is None else octave))
def duty_enum(pct): return 0 if pct <= 12 else 1 if pct <= 25 else 2 if pct <= 37 else 3
def gain(m): return tdata(m).get('gain', 100)
def hook_inst(m): return tdata(m)['inst'][0]
def first_hook_hz(m): return note_hz(tdata(m)['root'] + 12 * tdata(m).get('lead_oct', 1))    # degree 1: where every chime run starts

@scenario('music mirror: a new shelf fades out, plays one pickup bar of bass and pulse, then the hook enters on step 16 with its song\'s onset level')
def _():
    to_title(); e.run(60)
    assert e.state()['settings']['music'] == 1, 'MUSIC defaults to ON'
    e.tap(e.bx + 52, 147, settle=0)                       # CLASSIC
    fade = bass = False; m = e.music()
    for _ in range(400):
        e.run(1); m = e.music()
        if m['fade'] > 0:
            fade = True; assert m['step'] == 255, f'step {m["step"]} during the fade'
        if m['pickup'] == 1 and m['step'] < 16:
            assert not (m['vol'][0] or m['vol'][3] or m['vol'][6] or m['vol'][7] or m['vol'][4]), f'pickup bar: only bass and pulse may play, volumes {m["vol"]}'
            bass |= m['vol'][2] > 0
        if m['step'] == 16: break
    assert fade and bass, f'fade {fade} bass in the pickup bar {bass}'
    t = tune(m); d = t['d']; ins = hook_inst(m); F = d['frames']
    assert d['role'] == 'classic' and m['song'] == by_role('classic')[0], f'shelf 1 plays classic song {by_role("classic")[0]}, the mirror says {m["song"]}'
    assert m['tempo'] == F and m['mix'] == 0, f'tempo {m["tempo"]} (song says {F}) mix {m["mix"]}'
    want_hz = note_hz(hook_midi(m, t['hookA'][16], t['chordsA'][1]))
    assert m['hz'][0] == want_hz and m['vol'][0] == ins[3] * gain(m) // 100 and m['duty'][0] == duty_enum(ins[0]), \
        f'hook at step 16: {m["hz"][0]} Hz (want {want_hz}) vol {m["vol"][0]} duty {m["duty"][0]}'
    seen = []
    for _ in range(F + 1):
        e.run(1); seen.append(e.music())
    if ins[2]:
        assert seen[ins[2] - 1]['duty'][0] == duty_enum(ins[1]), f'the hook changes duty after {ins[2]} frames'
    need = -(-(ins[3] - ins[4]) // max(1, ins[5]))                 # frames to fall from the onset to the sustain level
    if need < F - 1: assert seen[need]['vol'][0] == ins[4] * gain(m) // 100, f'the hook settles at {ins[4] * gain(m) // 100}, read {seen[need]["vol"][0]}'
    assert seen[F - 1]['step'] == 17 and seen[F - 2]['step'] == 16, f'the next step arrives {F} frames later'

@scenario('music: the MUSIC option silences every channel, effects included, and ON brings the hook back (the menu song comes back, softly)')
def _():
    to_title(); e.run(5)
    e.tap(e.bx + 86, 170); e.run(10)
    assert e.state()['state'] == ST_OPTIONS
    e.tap(130, opt_row_y(5)); e.run(4)                      # MUSIC: any half steps a two-valued row
    assert e.state()['settings']['music'] == 0
    m = e.music(); assert not any(m['vol']), f'MUSIC OFF but a channel is at {m["vol"]}'
    e.tap(130, opt_row_y(0)); e.run(2)                      # a menu blip while off stays silent too
    assert not any(e.music()['vol']), 'effects ignore the MUSIC option'
    e.tap(130, opt_row_y(5)); e.run(4)
    assert e.state()['settings']['music'] == 1
    m = e.wait_step(0)
    assert m['mix'] == 1 and m['role'] == 0 and 0 < m['vol'][0] <= 40, f'menu song hook: vol {m["vol"][0]} role {m["role"]} mix {m["mix"]}'
    e.press('B', settle=20)

@scenario('music effects from play: taps climb, an untap steps back, a bad word, peels, scorch, ignite, firestep')
def _():
    ensure_play(); fresh_shelf(); e.set_heat(0); e.set_burn(0, 99); e.run(40)
    g = e.state(); ws = e.find_words(g, minlen=4, maxlen=5)
    assert ws, 'no word on the board'
    word, path = ws[0]
    c0 = e.music()['sfxCount']
    e.chain(path, release=False)
    m = e.music()
    assert m['sfxCount'] - c0 == len(path) and m['lastSfx'] == SFX_TAP, f'{len(path)} taps expected, got {m["sfxCount"] - c0} (last {m["lastSfx"]})'
    c1 = m['sfxCount']
    e.emu.input.touch_release(); e.run(3)
    e.press('B', settle=3)                                  # B steps the chain back one gem
    m = e.music(); assert m['sfxCount'] == c1 + 1 and m['lastSfx'] == SFX_UNTAP, f'untap: count {m["sfxCount"] - c1} last {m["lastSfx"]}'
    e.press('Y', settle=5)
    # a three-gem chain that is not a word: INVALID
    for r in (3, 4, 5): e.set_cell(C, r, TILE, 'x')
    e.run(20); c1 = e.music()['sfxCount']
    e.chain([(C, 3), (C, 4), (C, 5)]); e.press('A', settle=3)
    m = e.music(); assert m['lastSfx'] == SFX_INVALID, f'a non-word should fire INVALID, last {m["lastSfx"]}'
    e.press('Y', settle=5); e.run(30)
    # a peel that finds nothing: PEEL
    g = e.state()
    plain = [(c, r) for c in range(COLS) for r in range(ROWS) if not g['back'][c][r] and g['cell'][c][r][1] == TILE and (c, r) != (C, 3)]
    pc, pr = plain[0]; e.peel(pc, pr)
    assert e.music()['lastSfx'] == SFX_PEEL, f'a peel that finds nothing fires PEEL, last {e.music()["lastSfx"]}'
    e.run(30)
    # a peel under a flame scorches: SCORCH
    g = e.state()
    sc = [(c, r) for c in range(COLS) for r in range(2, ROWS) if not g['back'][c][r] and (c, r) != (pc, pr) and g['cell'][c][r][1] == TILE and c != C]
    qc, qr = sc[0]; e.set_cell(qc, qr - 1, BURN, 'a'); e.peel(qc, qr)
    assert e.music()['lastSfx'] == SFX_SCORCH, f'peeling under a flame fires SCORCH, last {e.music()["lastSfx"]}'
    e.run(60); ensure_play(); e.run(20)
    # a word with the meter full lights a flame: IGNITE
    e.set_burn(0, 99); g = e.state()
    for c, r in e.burn_cells(g): e.set_cell(c, r, TILE, 'e')
    e.set_heat(g['heatThreshold']); g = e.state(); ws = e.find_words(g, minlen=4, maxlen=5)
    e.chain(ws[0][1]); e.press('A', settle=2)
    assert e.music()['lastSfx'] == SFX_IGNITE, f'a flame lighting fires IGNITE, last {e.music()["lastSfx"]}'
    e.run(40)
    # the fire moving: FIRESTEP
    c1 = e.music()['sfxCount']; e.fire_step(); m = e.music()
    assert m['lastSfx'] == SFX_FIRESTEP and m['sfxCount'] == c1 + 1, f'a flame moving fires FIRESTEP once, last {m["lastSfx"]}'
    e.set_heat(0); e.run(30)

@scenario('music: menu taps blip (title buttons, options rows, pause rows)')
def _():
    to_title(); e.run(30); c0 = e.music()['sfxCount']
    e.tap(e.bx + 86, 170); e.run(4)
    assert e.music()['lastSfx'] == SFX_MENU and e.music()['sfxCount'] == c0 + 1, 'OPTIONS fires MENU'
    c0 = e.music()['sfxCount']; e.press('DOWN', settle=2)
    assert e.music()['sfxCount'] == c0 + 1, 'walking the options list fires MENU'
    e.press('B', settle=20)
    ensure_play(); e.press('START', settle=10); c0 = e.music()['sfxCount']
    e.press('DOWN', settle=2)
    assert e.music()['lastSfx'] == SFX_MENU and e.music()['sfxCount'] == c0 + 1, 'a pause row move fires MENU'
    e.press('START', settle=20)

@scenario('music composition: A A B A over four loops (section in the mirror), restarting with the shelf')
def _():
    to_title(); e.run(5)
    secs = []
    for _ in range(8):
        m = e.wait_step(0); secs.append(m['section'])
    cyc = [0, 0, 1, 0] * 3
    assert any(secs == cyc[k:k + 8] for k in range(4)), f'sections of eight loops {secs} are not a run of A A B A'
    ensure_play(); fresh_shelf(); e.run(5)
    m = e.wait_step(0); assert m['section'] == 0, 'a new shelf starts in section A'

@scenario('music under fire: alarm blips by the lowest flame, the tempo lifts two frames a step on row 5 and relaxes a bar after the fire is out')
def _():
    fresh_shelf(); e.set_heat(0); e.set_burn(0, 99); e.run(5)
    e.wait_step(15); e.wait_step(0)
    base = tdata(e.music())['frames']; fast = max(base - 2, 5)
    assert e.music()['tempo'] == base, f'a fire-free shelf plays at its song\'s {base} frames a step'
    blips = 0
    for _ in range(64 * 8):                                  # a loop with no fire: the alarm is silent
        e.run(1); blips += e.music()['vol'][4] > 0
    assert blips == 0, f'alarm sounded {blips} frames with no fire'
    e.set_cell(C, 5, BURN, 'a')
    e.wait_step(15); m = e.wait_step(0)
    assert m['tempo'] == fast, f'tempo {m["tempo"]} with a flame on row 5 (want {fast})'
    n = 0; vols = set(); duty = set()
    for _ in range(16 * fast):
        e.run(1); m = e.music()
        if m['vol'][4]: n += 1; vols.add(m['vol'][4]); duty.add(m['duty'][4])
    assert vols and vols <= {53}, f'row 5 alarm volume {vols}'     # min(60, 28 + 5 * 5)
    assert duty == {0}, f'the alarm is a 12.5% pulse: {duty}'
    assert 28 <= n <= 36, f'eight four-frame blips a bar: {n} frames lit'
    e.wait_step(20); e.set_cell(C, 5, TILE, 'e')
    seen = []
    for st in (32, 48):
        e.wait_step(st); seen.append(e.music()['tempo'])
    assert seen == [fast, base], f'the tempo should hold one bar after the fire is out, then relax: {seen}'

@scenario('music: a word brings in the bass riff and the groove (the drum level and the kick are visible in the mirror)')
def _():
    fresh_shelf(); e.set_heat(0); e.set_burn(0, 99); e.run(5)
    g = e.state(); ws = e.find_words(g, minlen=5, maxlen=7)
    assert ws, 'no five-letter word on the board'
    e.chain(ws[0][1]); e.press('A', settle=2)
    assert e.music()['drumLevel'] >= 2, f'a five-letter word lifts the groove: level {e.music()["drumLevel"]}'
    kick = False; bass = False
    for _ in range(64 * 8 // 2):
        e.run(1); m = e.music()
        kick |= m['vol'][6] == tdata(m).get('drum_vol', (54, 46, 30, 24))[0] * gain(m) // 100 and m['hz'][6] == tdata(m).get('drum_hz', (2400, 7000, 16000, 12000))[0]
        bass |= m['vol'][2] > 0
    assert kick and bass, f'kick {kick} bass {bass}'

@scenario('music words: the chime follows the length of the word (the tonic first, 64 for five or six letters, 72 for seven, 76 for eight and more)')
def _():
    fresh_shelf(); e.set_heat(0); e.set_burn(0, 99); e.run(5)
    g = e.state(); ws = e.find_words(g, minlen=5, maxlen=7)
    assert ws, 'no five-letter word on the board'
    word, path = ws[0]
    w0 = e.music()['wordCount']
    e.chain(path); e.press('A', hold=2, settle=0)
    m = e.music()
    assert m['wordCount'] == w0 + 1, 'musicWord was not called'
    want = 64 if len(word) <= 6 else 72
    assert m['hz'][5] == first_hook_hz(m) and m['vol'][5] in (want, want + 8) and m['duty'][5] == 3, f'{word}: chime {m["hz"][5]} Hz (want {first_hook_hz(m)}) vol {m["vol"][5]}'

@scenario('music: a failed shelf plays its stinger and settles into the quiet bed; the next shelf fades it out')
def _():
    fresh_shelf(); e.set_heat(0); e.set_burn(0, 99); e.run(150)
    force_fail()
    m = e.music(); assert m['mix'] == 4 and m['failPhase'] in (1, 2), f'mix {m["mix"]} phase {m["failPhase"]} after the fail'
    e.run(120); m = e.music(); st = m['step']
    assert m['failPhase'] == 2, 'the stinger gives way to the bed'
    e.run(80); m = e.music()
    assert m['vol'][3] == 22 and m['hz'][3] == note_hz(tdata(m)['root'] + 3) and not (m['vol'][0] or m['vol'][1] or m['vol'][4] or m['vol'][6] or m['vol'][7]), f'bed: {m["vol"]}'
    assert m['step'] == st, 'the step sequencer stays stopped under the bed'
    e.tap(e.bx + 100, 100, hold=2, settle=0); e.run(2)
    m = e.music(); assert m['failPhase'] == 0 and m['fade'] > 0 and m['mix'] == 0, f'next shelf: phase {m["failPhase"]} fade {m["fade"]} mix {m["mix"]}'

@scenario('music: a cleared shelf plays the fanfare, then the octave-up hook with no drums; tapping on fades into the next shelf')
def _():
    fresh_shelf(); e.set_heat(0); e.set_burn(0, 99); e.run(60)
    force_pass()
    m = e.music(); assert m['mix'] == 3 and m['fanfare'] in (1, 2, 3), f'mix {m["mix"]} fanfare {m["fanfare"]}'
    e.run(120); m = e.music()
    assert m['fanfare'] == 3 and m['drumLevel'] == 0, f'fanfare {m["fanfare"]} drum level {m["drumLevel"]}'
    top = 0
    for _ in range(300):
        e.run(1); m = e.music(); top = max(top, m['vol'][0])
        assert not (m['vol'][6] or m['vol'][7]) and m['vol'][2] == 0, 'the results loop has no drums and no bass'
    assert top == (hook_inst(m)[3] * 140 // 100) * gain(m) // 100 and m['vol'][3] == 60 * gain(m) // 100, f'octave-up hook vol {top}, pad {m["vol"][3]}'
    e.tap(e.bx + 100, 100, hold=2, settle=0); e.run(2)
    m = e.music(); assert m['fanfare'] == 0 and m['fade'] > 0, f'next shelf: fanfare {m["fanfare"]} fade {m["fade"]}'
    ensure_play()

@scenario('music mixes: pause drops the music to a quarter, peek to a fifth; the title is the attract mix and starting a shelf drops out of it')
def _():
    ensure_play(); fresh_shelf(); e.set_heat(0); e.set_burn(0, 99); e.run(200)
    top = 0
    for _ in range(160):
        e.run(1); top = max(top, e.music()['vol'][0])
    ins = hook_inst(e.music()); gn = gain(e.music())
    assert top == ins[3] * gn // 100, f'hook peak in play {top} (want {ins[3] * gn // 100})'
    e.hold('L', True); e.run(30)
    peak = 0
    for _ in range(160):
        e.run(1); peak = max(peak, e.music()['vol'][0])
    e.hold('L', False)
    assert 0 < peak <= ins[3] * gn // 100 // 5 + 1, f'peeking: hook peak {peak}'
    e.press('START', settle=30); m = e.music(); assert m['mix'] == 2
    pk = 0
    for _ in range(160):
        e.run(1); pk = max(pk, e.music()['vol'][0])
    assert 0 < pk <= ins[3] * gn // 100 // 4 + 1, f'paused: hook peak {pk}'
    e.press('START', settle=20); assert e.music()['mix'] == 0
    to_title(); e.run(30); m = e.music(); assert m['mix'] == 1 and m['role'] == 0, f'the title plays the menu song: mix {m["mix"]} role {m["role"]}'
    bass = hats = False
    for _ in range(300):
        e.run(1); m = e.music(); bass |= m['vol'][2] > 0; hats |= m['vol'][7] > 0
    assert bass and hats and m['drumLevel'] >= 1, f'attract: bass {bass} hats {hats} drums {m["drumLevel"]}'
    e.tap(e.bx + 52, 147); e.run(400); m = e.music()
    assert m['mix'] == 0 and m['drumLevel'] == 0, f'playing: mix {m["mix"]} drums {m["drumLevel"]}'

@scenario('music songs: title, options and ledger play the one menu song; the song is gentle (tempo, level) and the sequencer runs at 60 fps')
def _():
    to_title(); e.run(60)
    menu = by_role('menu')[0]; d = TUNES[menu]['d']
    for where, go in (('title', None), ('options', lambda: e.tap(e.bx + 86, 170)), ('ledger', lambda: (e.press('B', settle=20), e.press('X', settle=20)))):
        if go: go(); e.run(30)
        m = e.music()
        assert m['mix'] == 1 and m['song'] == menu and m['role'] == 0 and m['tempo'] == d['frames'] and m['gain'] == d.get('gain', 100), \
            f'{where}: song {m["song"]} (menu is {menu}) role {m["role"]} mix {m["mix"]} tempo {m["tempo"]} level {m["gain"]}'
        assert m['songs'] == len(TUNES), f'the mirror counts {m["songs"]} songs, the tables {len(TUNES)}'
        hv = 0
        for _ in range(d['frames'] * 64):
            e.run(1); hv = max(hv, e.music()['vol'][0])
        assert 0 < hv <= 40, f'{where}: the menu hook peaks at {hv}'
        assert e.fps() == 120, f'{where}: {e.fps()}/120 fps with the music running'
        m0 = e.wait_step(0); m1 = e.wait_step(1)
    e.press('B', settle=20)
    to_title(); e.run(30)

@scenario('music songs: Classic shelves 1..12 play their songs by (shelf - 1) % songs and the Lockdown shelves 6..12 the dark songs by tier')
def _():
    to_title(); e.start_classic(); e.run(60)
    classic, dark = by_role('classic'), by_role('dark')
    got = {}
    g = e.state()
    while True:
        e.run(40); m = e.music(); g = e.state()
        shelf = g['shelf']
        want = dark[min(g['lockTier'], 2)] if g['lockdown'] else classic[(shelf - 1) % len(classic)]
        assert m['song'] == want, f'shelf {shelf} (lockdown {g["lockdown"]} tier {g["lockTier"]}): song {m["song"]} want {want}'
        assert m['role'] == (3 if g['lockdown'] else 1), f'shelf {shelf}: role {m["role"]}'
        got[shelf] = m['song']
        if shelf == 12: break
        e.set_lives(3)
        clear_shelf()
    assert len(set(got[s] for s in range(1, 6))) == len(classic), f'shelves 1..5 play every Classic song once: {got}'
    assert got[6] == dark[0] and got[9] == dark[1] and got[12] == dark[2], f'Lockdown tiers walk the dark songs: {got}'
    assert e.fps() == 120, f'shelf 12: {e.fps()}/120 fps'
    # the mirror moves at 60 fps: a step is `tempo` frames long
    m = e.wait_step(3); f0 = e.state()['frame']; m = e.wait_step(4); f1 = e.state()['frame']
    assert f1 - f0 == m['tempo'], f'a step took {f1 - f0} frames at tempo {m["tempo"]}'

@scenario('music songs: the Daily Pass plays its own song')
def _():
    to_title(); e.run(10)
    d = date_with_mod(1)
    daily_title(d); tap_daily(); e.run(60)
    g = e.state(); m = e.music()
    assert g['state'] == ST_PLAY and g['mode'] == 1, f'daily: state {g["state"]} mode {g["mode"]}'
    assert m['song'] == by_role('daily')[0] and m['role'] == 2, f'Daily plays song {m["song"]} role {m["role"]}'
    assert e.fps() == 120, f'Daily: {e.fps()}/120 fps'
    pause_do('QUIT'); e.set_clock(0); e.run(30)

@scenario('music songs: Classic on FIRE FAST borrows a dark song; FIRE NORMAL plays the Classic rotation again')
def _():
    to_title(); e.run(10)
    e.tap(e.bx + 86, 170); e.run(10)
    assert e.state()['state'] == ST_OPTIONS
    for _ in range(3):
        if e.state()['settings']['fire'] == 2: break
        e.tap(130, opt_row_y(4)); e.run(4)
    assert e.state()['settings']['fire'] == 2, 'FIRE did not reach FAST'
    e.press('B', settle=20); e.start_classic(); e.run(60)
    m = e.music(); assert m['role'] == 3 and m['song'] in by_role('dark'), f'FIRE FAST plays a dark song: song {m["song"]} role {m["role"]}'
    to_title(); e.run(10)
    e.tap(e.bx + 86, 170); e.run(10)
    for _ in range(3):
        if e.state()['settings']['fire'] == 1: break
        e.tap(130, opt_row_y(4)); e.run(4)
    assert e.state()['settings']['fire'] == 1, 'FIRE did not return to NORMAL'
    e.press('B', settle=20); e.start_classic(); e.run(60)
    m = e.music(); assert m['role'] == 1 and m['song'] == by_role('classic')[0], f'FIRE NORMAL: song {m["song"]} role {m["role"]}'

# ---- the interface in every language: nothing lit on a frame edge or in the gutter beside the next element -----------------
def ui_lit(px, xs, ys, thr=200, lattice=False):
    """Lit pixels (brightness sum over thr) in the columns xs and rows ys; the top screen's accent dot lattice is skipped."""
    return [(x, y) for y in ys for x in xs if sum(px[x, y]) > thr and not (lattice and x % 8 == 4 and y % 8 == 4)]

def ui_top(px, what):
    """The top screen's plaque (frame at x 8..9 and 246..247): text stays clear of both sides."""
    bad = ui_lit(px, [10, 11, 245], range(12, 180), lattice=True)
    assert not bad, f'{what}: top screen text touches the plaque frame: {bad[:3]}'

def ui_check_title(tag):
    b = e.bx; px = e.pixels(); Y = 192
    # (the button texts and the language tag are measured against their boxes by the native test; the gem rain falls through the gutters)
    bad = ui_lit(px, [b + 18, b + 19, b + 152, b + 153], range(Y + 79, Y + 129))     # the tagline box: two pixels clear of its border
    assert not bad, f'{tag}: title: a tagline touches its box: {bad[:3]}'
    ui_top(px, f'{tag}: title')

def ui_check_options(tag):
    px = e.pixels(); Y = 192
    def ys(rows): return [Y + 32 + 13 * i + t for i in rows for t in range(3, 10)]     # the 7 px text lines of those rows
    chev = [i for i in range(9) if i != 7 or LANG_CODES[e.state()['language']] == 'en']   # SPELLING is a note without chevrons outside English
    bad = ui_lit(px, list(range(2, 10)) + list(range(163, 170)), range(Y + 30, Y + 150))   # the row boxes are x 12..160
    assert not bad, f'{tag}: options: text outside the rows: {bad[:3]}'
    bad = ui_lit(px, range(72, 76), ys(range(9)))                                    # a label ends before the left chevron (x 76)
    assert not bad, f'{tag}: options: a label reaches the chevron: {bad[:3]}'
    bad = ui_lit(px, list(range(81, 84)) + list(range(146, 149)), ys(chev))          # a value stays between the chevrons
    assert not bad, f'{tag}: options: a value reaches a chevron: {bad[:3]}'
    bad = ui_lit(px, range(155, 159), ys([7])) if len(chev) < 9 else []                                     # the note of SPELLING ends inside its row
    assert not bad, f'{tag}: options: a note leaves its row: {bad[:3]}'
    ui_top(px, f'{tag}: options')

def ui_check_ledger(tag):
    b = 0; px = e.pixels(); Y = 192                                                  # the ledger follows the hand like the board
    b = e.bx
    bad = ui_lit(px, list(range(b + 2, b + 10)) + list(range(b + 161, b + 169)), range(Y + 30, Y + 155))
    assert not bad, f'{tag}: ledger: text reaches the frame: {bad[:3]}'

def ui_check_panel(tag):
    px = e.pixels()
    bad = lit_outside_panel(px)
    assert not bad, f'{tag}: panel text reaches the margin: {bad[:3]}'
    ui_top(px, f'{tag}: play')

def ui_check_card(tag, x0, x1, y0, y1, thr=150):
    px = e.pixels()
    bad = ui_lit(px, list(range(x0 + 4, x0 + 9)) + list(range(x1 - 9, x1 - 4)), range(192 + y0, 192 + y1), thr=thr)
    assert not bad, f'{tag}: text on the card margin: {bad[:3]}'

@scenario('ui text: title, options, ledger, panel, pause, fail and results in every language and both hands, no lit pixel on a frame edge or in a gutter')
def _():
    for left in (False, True):
        set_hand(left); b = e.bx; hand = 'left' if left else 'right'
        for i in range(0, 11):
            code = LANG_CODES[i]; tag = f'{code} {hand}'
            lang_title(i); e.run(40)
            e.shot(f'{out}/ui_title_{code}_{hand}.png'); ui_check_title(tag)
            e.tap(b + 86, 170, settle=10); assert e.state()['state'] == ST_OPTIONS
            for row in range(9):
                if row: e.press('DOWN', settle=4)
                if row == 0 or row >= 7: e.shot(f'{out}/ui_options_{code}_{hand}_{row}.png')
                ui_check_options(f'{tag} row {row}')
            e.press('B', settle=20)
            e.tap(b + 86, 185, settle=10); assert e.state()['state'] == ST_STATS
            e.shot(f'{out}/ui_ledger_{code}_{hand}.png'); ui_check_ledger(tag)
            e.tap(b + 20, 20, settle=10)
            e.start_classic(); e.set_heat(0); e.set_burn(0, 99)
            e.set_pass(9, 0b101010101); e.set_score(999999); e.set_turn(150); e.run(20)
            g = e.state(); path = spell_cells('bed' if i == 0 else 'tes', c=C, r0=0); e.chain(path, release=False); e.run(10)
            e.shot(f'{out}/ui_panel_{code}_{hand}.png'); ui_check_panel(tag)
            e.hold('L', True); e.run(10); e.shot(f'{out}/ui_peek_{code}_{hand}.png'); ui_check_panel(tag + ' peek'); e.hold('L', False)
            untouch(); e.press('Y', settle=5); e.set_turn(0)
            e.press('START', settle=15); e.shot(f'{out}/ui_pause_{code}_{hand}.png')
            px = e.pixels()
            bad = ui_lit(px, [b + 30, b + 31, b + 140, b + 141], [192 + 88 + 16 * k + t for k in range(4) for t in range(4, 11)])
            assert not bad, f'{tag} pause: a label touches the card margin: {bad[:3]}'
            bad = ui_lit(px, list(range(b + 30, b + 33)) + list(range(b + 140, b + 143)), range(192 + 72, 192 + 84))
            assert not bad, f'{tag} pause: PAUSED touches the card margin: {bad[:3]}'
            e.press('START', settle=20)
            fresh_shelf(); e.set_heat(0); e.set_burn(0, 99);
            try: force_fail()
            except AssertionError as ex: raise AssertionError(f'{tag}: {ex}')
            e.shot(f'{out}/ui_fail_{code}_{hand}.png')
            ui_check_card(f'{tag} fail', b + 11, b + 161, 30, 168)
            e.run(60); e.tap(b + 100, 100); e.run(150)
            if e.state()['state'] != ST_PLAY: e.start_classic()
            e.set_lives(3); e.set_heat(0); e.set_burn(0, 99); e.set_turn(0)
            force_pass(); e.run(80); e.shot(f'{out}/ui_results_{code}_{hand}.png')
            ui_check_card(f'{tag} results', b + 11, b + 161, 30, 168)
            assert e.fps() == 120, f'{tag}: fps {e.fps()}'
            to_title()
    set_hand(False); lang_title(0)


@scenario('guide in every language: the eight pages and their animations (captions, tables, headers) stay inside their bounds, both hands, and the title screen text stays inside too')
def _():
    for left in (False, True):
        tag = 'left' if left else 'right'
        for i in range(1, 11):
            code = LANG_CODES[i]
            set_hand(left); lang_title(i); e.set_tutor(1); e.run(20)
            guide_open_from_title()
            for page in range(GUIDE_PAGES):
                g = e.state(); assert g['guidePage'] == page, f'{code} {tag}: expected page {page}, on {g["guidePage"]}'
                e.run(50)
                e.shot(f'{out}/ui_guide_{code}_{tag}_{page + 1}.png')
                guide_back_check(f'{code} {tag} page {page + 1}', left)
                guide_margins(f'{code} {tag}', page, ticks=32, step=2)
                if page < GUIDE_PAGES - 1: e.tap(*GUIDE_NEXT, settle=10)
            e.tap(*guide_back(left), settle=15); g = e.state(); assert g['state'] == ST_TITLE, f'{code} {tag}: BACK did not return to the title: {g["state"]}'
    set_hand(False); lang_title(0)


@scenario('input state: a stylus stroke does not survive a pause (the RESUME tap starts no chain), and SELECT with the stylus down spends no hint')
def _():
    ensure_play(); fresh_shelf(); e.set_lives(3); e.set_tutor(1)
    x = e.bx + 86
    e.press('Y', settle=5)
    e.emu.input.touch_set_pos(*e.center(C, 3)); e.run(6)
    assert e.state()['chainLen'] == 1, 'the stroke did not start a chain'
    e.hold('START', True); e.run(2); e.hold('START', False); e.run(5)     # START while the stylus is still down on a gem
    assert e.state()['state'] == ST_PAUSE, 'START did not pause'
    e.emu.input.touch_release(); e.run(5)
    e.tap(x, pause_row_y(0), settle=12)
    g = e.state()
    assert g['state'] == ST_PLAY and g['chainLen'] == 0, f'the RESUME tap left a chain of {g["chainLen"]} gem(s): {g["chain"]}'
    # SELECT while the stylus is down: no hint spent, and the stylus's chain is not wiped by a restart under it
    e.press('Y', settle=5); e.set_features(hints=2)
    word, path = e.find_words(e.state())[0]
    e.chain(path[:2], release=False)
    e.hold('SELECT', True); e.run(2); e.hold('SELECT', False); e.run(4)
    g = e.state(); assert g['hints'] == 2, f'SELECT with the stylus down spent a hint: {g["hints"]}'
    e.emu.input.touch_release(); e.run(10)
    e.press('Y', settle=5)
    e.press('SELECT', settle=6); g = e.state()
    assert g['hints'] == 1 and g['hintReq'] == 1, f'SELECT with the stylus up still works: hints {g["hints"]} req {g["hintReq"]}'
    # B held for 20 frames and Y clear the chain while the stylus is down: the stylus does not start a new chain under itself
    e.press('Y', settle=5)
    e.chain(path[:2], release=False); assert e.state()['chainLen'] == 2
    e.hold('Y', True); e.run(2); e.hold('Y', False); e.run(8)
    g = e.state(); assert g['chainLen'] == 0, f'Y with the stylus down: the chain restarted under it ({g["chainLen"]})'
    e.emu.input.touch_release(); e.run(8)

@scenario('shelf-start iris: pausing during the nine frames of the iris leaves no window on the top screen')
def _():
    ensure_play(); e.set_tutor(1)
    def left_edge():
        px = e.pixels()
        return sum(1 for y in range(0, 192) for x in range(0, 14) if sum(px[x, y]) > 30)
    def pause_resume(early):
        to_title(); e.run(200)
        e.emu.input.touch_set_pos(e.bx + 52, 147)
        e.run(2 if early else 60)
        e.emu.input.touch_release()
        e.hold('START', True); e.run(2); e.hold('START', False); e.run(30)
        assert e.state()['state'] == ST_PAUSE, 'START did not pause'
        e.hold('START', True); e.run(2); e.hold('START', False); e.run(200)
        assert e.state()['state'] == ST_PLAY
        return left_edge()
    control = pause_resume(False)
    e.shot(f'{out}/rules_iris_control.png')
    early = pause_resume(True)
    e.shot(f'{out}/rules_iris_pause.png')
    assert control > 20, f'the control top screen has no left-edge content ({control})'
    assert early >= control * 0.8, f'the top screen is clipped after a pause during the iris: {early} lit edge pixels against {control}'

@scenario('responsiveness: a tap on the results card before it takes input is queued and applied; the iris opens and leaves no window behind; the top screen shows a chain word within the touch latency')
def _():
    from PIL import Image
    ensure_play(); fresh_shelf(); e.set_tutor(1); e.set_lives(3)
    g = e.state(); n = g['passLen']
    for i in range(1, n):
        e.set_heat(0); e.set_turn(0); e.set_burn(0, 99)
        g = e.state()
        for c, r in e.burn_cells(g): e.set_cell(c, r, TILE, 'e')
        c, r = e.secret_cells(g)[i]; e.peel(c, r)
    e.set_heat(0); e.set_turn(0); e.set_burn(0, 99)
    g = e.state()
    for c, r in e.burn_cells(g): e.set_cell(c, r, TILE, 'e')
    shelf = g['shelf']; c, r = e.secret_cells(g)[n]
    e.hold('L', True); e.emu.input.touch_set_pos(*e.center(c, r)); e.run(4); e.emu.input.touch_release(); e.run(3); e.hold('L', False)
    e.run(4)
    g = e.state(); assert g['state'] == ST_PASSED, f'last peel: state {g["state"]}'
    e.run(6)                                   # the card is up (frame ~15) but still inside its tap gate: this tap must be kept
    e.emu.input.touch_set_pos(e.bx + 100, 100); e.run(3); e.emu.input.touch_release()
    for _ in range(60):
        e.run(1)
        if e.state()['state'] == ST_PLAY: break
    g = e.state(); assert g['state'] == ST_PLAY and g['shelf'] == shelf + 1, f'queued tap lost: state {g["state"]} shelf {g["shelf"]}'
    e.run(40)                                  # the iris of the new shelf is over: the strip is lit and the corner of the frame is on screen
    px = e.pixels()
    assert e.strip_brightness() > 150, f'strip brightness {e.strip_brightness()} after the iris'
    assert sum(px[e.bx + 1, 192 + 96]) > 120 and sum(px[e.bx + 173, 192 + 96]) > 120, 'the frame edge is hidden: an iris window was left on'
    assert sum(px[1, 96]) > 60 or sum(px[254, 96]) > 60 or sum(px[128, 8]) > 60, 'the top screen is hidden: an iris window was left on'
    # the first chain gem puts its letters on the top screen within three frames of the touch showing
    g = e.state(); word, path = e.find_words(g)[0]
    e.run(5); before = e.shot(f'{out}/lat_top_before.png')
    e.emu.input.touch_set_pos(*e.center(*path[0])); e.emu.input.touch_set_pos(*e.center(*path[0]))
    seen = None
    import numpy as np
    a0 = np.array(Image.open(before).convert('RGB'))[96:140, 40:200]
    for k in range(1, 9):
        e.run(1); e.shot(f'{out}/lat_top_{k}.png')
        if (np.array(Image.open(f'{out}/lat_top_{k}.png').convert('RGB'))[96:140, 40:200] != a0).any(): seen = k; break
    e.emu.input.touch_release(); e.run(5)
    assert seen is not None and seen <= 4, f'top screen chain word latency {seen} frames'
    fps = e.fps(); assert fps == 120, f'fps {fps}'

# ---- combo, hint, shuffle and the pass-letter streak, in both hands and the longest languages (second balance pass) -------
UI_ROWS = None
def ui_text(code, row_id, *args):
    """The string `row_id` of tools/lang/ui_strings.tsv in language `code`, with its %d slots filled (the colour codes of the guide
    are stripped): what the ROM must show."""
    global UI_ROWS
    if UI_ROWS is None:
        UI_ROWS = {}
        for line in open(os.path.join(REPO, 'tools', 'lang', 'ui_strings.tsv'), encoding='utf-8'):
            if line.startswith('#') or not line.strip(): continue
            p = line.rstrip('\n').split('\t'); UI_ROWS[p[0]] = p[4:]
    s = UI_ROWS[row_id][LANG_CODES.index(code)]
    for a in args: s = s.replace('%d', str(a), 1)
    return s

def lit_rect(px, x0, y0, x1, y1, thr=250):
    return sum(1 for y in range(y0, y1) for x in range(x0, x1) if sum(px[x, y]) > thr)

def lit_extent(px, x0, y0, x1, y1, thr=250):
    """(leftmost, rightmost) x of the lit pixels in the rectangle, or None."""
    xs = [x for y in range(y0, y1) for x in range(x0, x1) if sum(px[x, y]) > thr]
    return (min(xs), max(xs)) if xs else None

# ---- text that must stay whole: popups and the PEEL tag in the edge columns, the results WORDS row, the Dutch calendar tile, the options date -----
_ABI = {}
def abi_offsets():
    """Read the actual tested ROM's structure layout from its matching ELF."""
    if _ABI: return _ABI
    from elf_abi import member_offsets
    game = member_offsets(e.rom_elf, 'G', ('wordsThisShelf', 'uniqueWords'))
    settings = member_offsets(e.rom_elf, 'S', ('bestDaily', 'bestDailyDate'))
    _ABI.update(o1=game['wordsThisShelf'], o2=game['uniqueWords'],
                o3=settings['bestDaily'], o4=settings['bestDailyDate'])
    return _ABI
def sym(name):
    from wp import symbol
    return symbol(e.rom_elf, name)

def new_lit(px, base, xs, ys, thr=200):
    return [(x, y) for y in ys for x in xs if sum(px[x, y]) > thr and sum(base[x, y]) <= thr]

STRIP_EDGES = lambda bx: list(range(bx, bx + 3)) + list(range(bx + 170, bx + 173))   # outside [bx+3, bx+169]

@scenario('popups: +N and PASS LINK over a gem in the first and last column stay inside the board strip (2x and 1x), both hands')
def _():
    for left in (False, True):
        set_hand(left); b = e.bx
        for col in (0, 6):
            tag = f'{"left" if left else "right"} col {col}'
            calm(); e.run(20)
            e.set_back(col, 2, 1); e.peel(col, 2); g = e.state()
            assert g['cell'][col][2][1] == SECRET, f'{tag}: peel: {g["cell"][col][:4]}'
            gem = e.letter(g['cell'][col][2])
            if e.words is None: e.words = load_words()
            word = next(w for w in sorted(e.words) if w.startswith(gem) and len(w) == len(gem) + 2 and 'q' not in w[len(gem):])
            e.set_cell(col, 3, TILE, word[len(gem)]); e.set_cell(col, 4, TILE, word[len(gem) + 1]); e.run(5)
            e.emu.input.touch_release(); e.run(30)
            base = e.pixels()
            e.chain([(col, 2), (col, 3), (col, 4)]); e.press('A', hold=3, settle=0)
            for k in range(14):
                e.run(3); px = e.pixels()
                xs = [p[0] for p in new_lit(px, base, range(b + 3, b + 170), range(192 + 1, 192 + 90), thr=500)]
                if k in (1, 8):          # k 1 is the 2x phase (PASS LINK 107 px), k 8 the 1x phase (53 px): the whole label, not a cut one
                    e.shot(f'{out}/rules_popup_{tag.replace(" ", "_")}_{k}.png')
                    need = 100 if k == 1 else 36
                    assert xs and max(xs) - min(xs) + 1 >= need, f'{tag} frame {k}: the popup is cut: {min(xs) if xs else None}..{max(xs) if xs else None}, wanted {need} px'
            g = e.state(); assert g['lastWord'] == word, f'{tag}: {word} did not score: {g["lastWord"]!r}'
    set_hand(False)

@scenario('PEEL tag: armed over a gem of the first and last column, in the wordiest languages, stays whole inside the board strip, both hands')
def _():
    for left in (False, True):
        for i in (3, 8, 2, 1):                       # de, pl (7 letters), fr (6 letters), es
            code = LANG_CODES[i]; set_hand(left); b = e.bx
            lang_shelf(i); e.set_heat(0); e.set_burn(0, 99)
            tag = f'{code} {"left" if left else "right"}'
            for col in (0, 6):
                e.emu.input.touch_release(); e.run(10)
                base = e.pixels()
                x, y = e.center(col, 4)
                e.hold('L', True); e.emu.input.touch_set_pos(x, y); e.run(8)
                assert e.state()['armed'], f'{tag} col {col}: the peel did not arm'
                px = e.pixels(); e.shot(f'{out}/rules_peeltag_{code}_{"L" if left else "R"}_{col}.png')
                ys = range(192 + y - 11 - 11 - 11, 192 + y - 11 - 2)          # the rows of the tag above the armed gem
                bad = new_lit(px, base, STRIP_EDGES(b), ys, thr=700)     # the tag's text and backing are white and black
                assert not bad, f'{tag} col {col}: the PEEL tag leaves the board strip: {bad[:3]}'
                w = len(ui_text(code, 'PEELTAG')) * 6 - 1
                xs = [p[0] for p in new_lit(px, base, range(b + 3, b + 170), range(192 + y - 11 - 11 - 1, 192 + y - 11 - 2), thr=500)]
                assert xs and max(xs) - min(xs) + 1 >= w - 5, f'{tag} col {col}: the PEEL tag is cut: {min(xs) if xs else None}..{max(xs) if xs else None}, wanted {w} px'
                e.emu.input.touch_release(); e.hold('L', False); e.run(6)
    set_hand(False); lang_title(0)

@scenario('results card: the WORDS label and the N (M UNIQUE) value keep a gap with two-digit counts (es, de, pt), both hands')
def _():
    o = abi_offsets(); G = sym('G')
    for left in (False, True):
        for i in (1, 3, 5):
            code = LANG_CODES[i]; set_hand(left); b = e.bx
            lang_shelf(i); e.set_lives(3); e.set_turn(0)
            e.mem.write_long(G + o['o1'], 12); e.mem.write_long(G + o['o2'], 11)
            g = e.state()
            for k in range(1, g['passLen'] + 1):
                e.set_heat(0); e.set_turn(0); e.set_burn(0, 99)
                g = e.state()
                for c, r in e.burn_cells(g): e.set_cell(c, r, TILE, 'e')
                c, r = e.secret_cells(g)[k]; e.peel(c, r)
            g = e.state(); assert g['state'] == ST_PASSED, f'{code}: shelf not cleared: {g["state"]}'
            e.run(120); e.shot(f'{out}/rules_words_row_{code}_{"L" if left else "R"}.png'); px = e.pixels()
            wl = len(ui_text(code, 'R_WORDS')) * 6 - 1
            rows = range(192 + 22 + 63, 192 + 22 + 70)
            assert lit_rect(px, b + 21, 192 + 22 + 63, b + 21 + wl, 192 + 22 + 70) > 20, f'{code}: the WORDS label is not where the test looks'
            gap = [(x, y) for y in rows for x in range(b + 21 + wl, b + 21 + wl + 4) if sum(px[x, y]) > 200]
            assert not gap, f'{code} {"left" if left else "right"}: the WORDS value touches its label: {gap[:3]}'
            e.press('A', settle=5)
    set_hand(False); lang_title(0)

@scenario('Dutch guide MODES page: the settled STANDAARD on the calendar tile is complete and inside the tile')
def _():
    set_hand(False); lang_title(10 if False else LANG_CODES.index('nl')); e.set_tutor(1); e.run(20)
    guide_open_from_title()
    for _ in range(6): e.press('RIGHT', settle=8)
    assert e.state()['guidePage'] == 6, f'page {e.state()["guidePage"]}'
    best = 0
    for k in range(40):
        e.run(6); px = e.pixels()
        ext = lit_extent(px, 53, 114, 107, 124, thr=250)
        if ext: best = max(best, ext[1] - ext[0] + 1)
        if k == 20: e.shot(f'{out}/rules_modes_nl.png')
    assert best >= 52, f'STANDAARD on the calendar tile is only {best} px wide (53 expected)'
    e.press('B', settle=20); lang_title(0)

@scenario('options: best Daily uses the localized date order, not YYYYMMDD, inside the plaque')
def _():
    o = abi_offsets(); S = sym('S')
    for i in (8, 3, 10, 0):
        code = LANG_CODES[i]; set_hand(False); lang_title(i)
        e.mem.write_long(S + o['o3'], 23456); e.mem.write_long(S + o['o4'], 20271101)
        e.tap(e.bx + 86, 170, settle=30); assert e.state()['state'] == ST_OPTIONS
        px = e.pixels(); e.shot(f'{out}/rules_options_bestdaily_{code}.png')
        # The ROM's UI formatter supports %3$02d, unlike Python's old
        # one-by-one string replacement. Check the real rendered width for
        # both native English MM-DD and localized DD-MM date orders.
        fmt = ui_text(code, 'O_BESTDAILY')
        import re
        sequential = [0]
        def number(m):
            pos = int(m.group(1)) - 1 if m.group(1) else sequential[0]
            if not m.group(1): sequential[0] += 1
            value = (23456, 11, 1)[pos]
            return f'{value:02d}' if m.group(2) else str(value)
        want = re.sub(r'%(?:([1-9])\$)?(02)?d', number, fmt)
        date = '11-01' if code == 'en' else '01-11'
        assert date in want, f'{code}: expected localized {date} in {want}'
        w = len(want) * 6 - 1
        ext = lit_extent(px, 12, 159, 244, 168, thr=200)
        assert ext and abs((ext[1] - ext[0] + 1) - w) <= 2, f'{code}: the best Daily line is {ext} wide, wanted {w} px ({want})'
        assert ext[0] >= 12 and ext[1] <= 244, f'{code}: the best Daily line {ext} reaches the plaque frame'
        e.press('B', settle=20)
    lang_title(0)

def top_msg_edge(tag, ys=range(160, 178)):
    """The top screen's message line stays 14 px clear of the plaque frame (x 8..9 and 246..247)."""
    px = e.pixels()
    bad = ui_lit(px, list(range(10, 14)) + list(range(242, 246)), ys)
    assert not bad, f'{tag}: the message line reaches the plaque: {bad[:3]}'

@scenario('Daily modifier banner: a one line explanation follows the name, fits the top screen in the wordiest languages, then the find-the-pass line')
def _():
    for left in (False, True):
        for i in (0, 3, 8, 10):                      # en, de, pl, fi
            code = LANG_CODES[i]; set_hand(left); lang_title(i)
            for mod in range(4):
                day = date_with_mod(mod); daily_title(day); e.set_daily(0, 0, 0)
                tap_daily(wait=1)
                key = 'MS_DM_' + MODS[mod]
                want = ui_text(code, key, 7)[:31] if mod == 3 else ui_text(code, key)[:31]
                seen = False; tag = f'{code} {MODS[mod]} {"left" if left else "right"}'
                for k in range(80):
                    e.run(6); g = e.state()
                    if g['msg'] == want:
                        seen = True; top_msg_edge(tag)
                        if k and not os.path.exists(f'{out}/rules_dm_{code}_{MODS[mod]}.png'): e.shot(f'{out}/rules_dm_{code}_{MODS[mod]}.png')
                assert seen, f'{tag}: the explanation {want!r} never showed (last msg {g["msg"]!r})'
                g = e.state(); assert g['mode'] == 1 and g['practice'] == 0, f'{tag}: not a scored Daily'
                pause_do('QUIT'); e.set_clock(0); e.run(30)
    set_hand(False); lang_title(0)

@scenario('lost shelf: the top screen names the failure and shows the whole pass, inside the plaque, in the wordiest languages')
def _():
    for i in (0, 3, 8, 10):
        code = LANG_CODES[i]; set_hand(False)
        if i: lang_shelf(i)
        else: lang_title(0); e.start_classic()
        e.set_lives(3); e.set_heat(0); e.set_burn(0, 99)
        g = force_fail(); e.run(80)
        px = e.pixels(); e.shot(f'{out}/rules_failtop_{code}.png')
        top_msg_edge(f'{code} fail')
        want = ui_text(code, ['F_LOST', 'F_DESTROYED', 'F_OUTWORDS'][2])
        ext = lit_extent(px, 12, 160, 244, 178, thr=200)
        assert ext and ext[1] - ext[0] + 1 >= len(want) * 6 - 2, f'{code}: the failure name {want!r} is not on the top screen: {ext}'
        red = sum(1 for y in range(60, 86) for x in range(12, 222) if px[x, y][0] > 200 and px[x, y][1] < 140)
        assert red > 60 * g['passLen'] // 2, f'{code}: the pass is not shown on the top screen ({red} red px)'
        assert e.fps() == 120, f'{code}: fail fps'
    to_title(); lang_title(0)

def enlarged(path):
    """Writes <path>_touch2x.png (the touch screen at 2x) and <path>_top2x.png next to a shot, for reading it."""
    from PIL import Image
    im = Image.open(path)
    im.crop((0, 192, 256, 384)).resize((512, 384), Image.NEAREST).save(path.replace('.png', '_touch2x.png'))
    im.crop((0, 0, 256, 192)).resize((512, 384), Image.NEAREST).save(path.replace('.png', '_top2x.png'))

def feature_checks(left, idx):
    """The combo marker, its callout, the hint (ghost drag and text), the shuffle (message and callout) and the streak (pips, marker,
    callout) in one hand and one language: every one is on screen, inside its space, and collides with nothing."""
    code = LANG_CODES[idx]; hand = 'left' if left else 'right'; tag = f'{code}_{hand}'
    word = 'bed' if idx == 0 else LANG_WORDS[code]
    lang_title(idx); e.start_classic(); calm(); e.set_tutor(1)
    X0 = panel_x()
    # 1. the combo marker at x6 (the longest it gets): in the panel's row 84, inside x X0..X0+75, nothing in the margins
    e.set_features(shuffles=1, hints=2, combo=0); e.run(3)
    quiet = lit_rect(e.pixels(), X0, 192 + 84, X0 + 76, 192 + 92)
    e.set_features(shuffles=1, hints=2, combo=6); e.run(3); shot = e.shot(f'{out}/rules_feat_{tag}_combo6.png'); enlarged(shot)
    px = e.pixels()
    marked = lit_rect(px, X0, 192 + 84, X0 + 76, 192 + 92); ext = lit_extent(px, X0, 192 + 84, X0 + 76, 192 + 92)
    assert quiet < 5 and marked > 25, f'{tag}: the combo marker is not in its row (lit {quiet} -> {marked})'
    assert ext[1] <= X0 + 74, f'{tag}: the combo marker {ui_text(code, "P_COMBO", 6)!r} reaches x {ext[1]} (panel ends at {X0 + 75})'
    assert not lit_outside_panel(px, 192 + 84, 192 + 92), f'{tag}: the combo marker spills into the margin'
    # 2. the combo callout: the third word in a row says COMBO X3!, centred on the board, wholly inside its frame
    e.set_features(shuffles=1, hints=2, combo=2); e.set_heat(0); e.set_turn(0)
    spell_cells(word, c=C, r0=1)
    path = [(C, 1 + i) for i in range(len(word))]
    e.chain(path); e.press('A', settle=3); g = e.state()
    want = ui_text(code, 'CO_COMBO', 3)
    assert g['combo'] == 3 and g['callout'] == want, f'{tag}: combo {g["combo"]} callout {g["callout"]!r}, wanted {want!r}'
    e.run(4); shot = e.shot(f'{out}/rules_feat_{tag}_combo_callout.png'); enlarged(shot); px = e.pixels()
    tw = len(want) * 12 - 2                                       # the 2x width the callout settles at (it never exceeds 166 px)
    assert tw <= 166 or len(want) * 6 - 1 <= 166, f'{tag}: callout {want!r} is {tw} px at 2x'
    sc = 3 if len(want) * 18 - 3 <= 160 else (2 if tw <= 166 else 1)
    cw = len(want) * 6 * sc - sc
    x_lo = e.bx + 86 - cw // 2 - 4; x_hi = e.bx + 86 - cw // 2 + cw + 4
    assert x_lo >= e.bx + 2 and x_hi <= e.bx + 170, f'{tag}: the callout plate {x_lo}..{x_hi} leaves the board strip {e.bx}..{e.bx + 172}'
    assert lit_rect(px, max(e.bx + 4, x_lo), 192 + 84 - 10, min(e.bx + 168, x_hi), 192 + 84 + 10, thr=200) > 40, f'{tag}: the combo callout is not drawn'
    # 3. the hint: the ghost drag over the board and HINT: n LEFT on the top screen, centred and inside the 256 px
    e.press('Y', settle=5); e.set_heat(0); e.set_turn(0); e.set_features(shuffles=1, hints=2, combo=0)
    e.press('SELECT', settle=4); g = e.state()
    want = ui_text(code, 'MS_HINT', 1)
    assert g['hints'] == 1 and g['hintReq'] == 1 and g['cue'] == 1 and g['hintLen'] >= 3 and g['msg'] == want[:31], f'{tag}: hint state {g["hints"]} {g["hintReq"]} {g["cue"]} {g["hintLen"]} msg {g["msg"]!r} wanted {want!r}'
    e.run(36); shot = e.shot(f'{out}/rules_feat_{tag}_hint.png'); enlarged(shot); px = e.pixels()
    ext = lit_extent(px, 0, 160, 256, 176)
    assert ext and 6 <= ext[0] and ext[1] <= 249, f'{tag}: the hint text {want!r} runs {ext} on the top screen'
    withg = e.pixels(); e.tap(e.bx + 100, 100); e.run(4)           # a touch ends the ghost
    # the ghost drag moves a pointer and a ring over the board: the board with it differs from the same board after it ended
    import numpy as np
    from PIL import Image
    after = np.array(Image.open(shot).convert('RGB'))[192:384, e.bx:e.bx + 173].astype(int)
    now = np.array(e.emu.screenshot().convert('RGB'))[192:384, e.bx:e.bx + 173].astype(int)
    diff = int((abs(after - now).sum(axis=2) > 90).sum())
    assert diff > 60, f'{tag}: the ghost drag draws nothing over the board ({diff} px differ)'
    e.press('Y', settle=5)
    # 4. the shuffle: a dead board is re-dealt, the message names the heat and the callout pops
    e.set_features(shuffles=1, hints=2, combo=0); e.set_heat(0)
    for c in range(COLS):
        for r in range(ROWS): e.set_cell(c, r, TILE, 'x')
    g = e.state(); plain = [(c, r) for c in range(COLS) for r in range(ROWS) if not g['back'][c][r]]
    e.peel(*plain[len(plain) // 2]); e.run(3); g = e.state()
    want = ui_text(code, 'MS_SHUFFLE', 3); wantc = ui_text(code, 'CO_SHUFFLE')
    assert g['shuffles'] == 0 and g['msg'] == want[:31] and g['callout'] == wantc, f'{tag}: shuffle msg {g["msg"]!r} callout {g["callout"]!r}, wanted {want!r} {wantc!r}'
    shot = e.shot(f'{out}/rules_feat_{tag}_shuffle.png'); enlarged(shot); px = e.pixels()
    ext = lit_extent(px, 0, 160, 256, 176)
    assert ext and 4 <= ext[0] and ext[1] <= 251, f'{tag}: the shuffle message {want!r} runs {ext} on the top screen'
    cw = len(wantc) * 12 - 2
    assert e.bx + 86 - cw // 2 - 4 >= e.bx + 2 and e.bx + 86 + cw // 2 + 4 <= e.bx + 170, f'{tag}: the shuffle callout is wider than the board strip'
    e.run(60)
    # 5. the streak: two pass letters in a row pay a step, show two pips, STREAK X2 under the chain row and the callout; a hole ends it
    g = fresh_shelf(); e.set_heat(0); e.set_burn(0, 99); e.set_turn(0); e.set_score(999999); e.run(40)
    px = e.pixels()
    assert lit_rect(px, X0, 192 + 37, X0 + 76, 192 + 42) == 0, f'{tag}: the pip row is not empty without a streak'
    secrets = e.secret_cells(e.state()); shelf = g['shelf']
    e.peel(*secrets[1]); e.set_heat(0); g = e.state(); s0 = g['score']
    assert g['hitStreak'] == 1 and g['lastStreakBonus'] == 0, f'{tag}: first letter streak {g["hitStreak"]} bonus {g["lastStreakBonus"]}'
    e.hold('L', True); e.tap(*e.center(*secrets[2]), hold=5, settle=1); e.hold('L', False); e.run(2); g = e.state()      # a quick peel: the callout is still big on the board
    wantc = ui_text(code, 'CO_STREAK', 2); bonus = boardStreak(shelf, 2)
    assert g['calloutLife'] > 8, f'{tag}: the streak callout is already fading ({g["calloutLife"]})'
    assert g['hitStreak'] == 2 and g['lastStreakBonus'] == bonus and g['callout'] == wantc, f'{tag}: streak {g["hitStreak"]} bonus {g["lastStreakBonus"]} callout {g["callout"]!r}, wanted {bonus} {wantc!r}'
    assert g['msg'] == ui_text(code, 'MS_STREAK', bonus, 2)[:31], f'{tag}: streak message {g["msg"]!r}'
    shot = e.shot(f'{out}/rules_feat_{tag}_streak2.png'); enlarged(shot); px = e.pixels()
    sc = 3 if len(wantc) * 18 - 3 <= 160 else (2 if len(wantc) * 12 - 2 <= 166 else 1); cw = len(wantc) * 6 * sc - sc
    x_lo = e.bx + 86 - cw // 2 - 4; x_hi = e.bx + 86 - cw // 2 + cw + 4
    assert x_lo >= e.bx + 2 and x_hi <= e.bx + 170, f'{tag}: the streak callout plate {x_lo}..{x_hi} leaves the board strip'
    assert lit_rect(px, max(e.bx + 4, x_lo), 192 + 84 - 10, min(e.bx + 168, x_hi), 192 + 84 + 10, thr=200) > 40, f'{tag}: the streak callout is not drawn'
    pip = lambda i: lit_rect(px, X0 + i * 8, 192 + 38, X0 + i * 8 + 6, 192 + 41, thr=300)
    assert pip(0) >= 15 and pip(1) >= 15 and pip(2) == 0 and pip(3) == 0, f'{tag}: pips lit {[pip(i) for i in range(4)]}, wanted two of four'
    assert lit_rect(px, X0, 192 + 37, X0 + 76, 192 + 38) == 0 and lit_rect(px, X0, 192 + 41, X0 + 76, 192 + 42) == 0, f'{tag}: the pips touch the score or the pass slots'
    marked = lit_rect(px, X0, 192 + 84, X0 + 76, 192 + 92); ext = lit_extent(px, X0, 192 + 84, X0 + 76, 192 + 92)
    assert marked > 25 and ext[1] <= X0 + 74, f'{tag}: the streak marker {ui_text(code, "P_STREAK", 2)!r}: lit {marked} extent {ext}'
    assert not lit_outside_panel(px, 192 + 37, 192 + 92), f'{tag}: the streak display spills into the margin'
    e.set_streak(4); e.run(14); shot = e.shot(f'{out}/rules_feat_{tag}_streak4.png'); enlarged(shot); px = e.pixels()
    assert all(pip(i) >= 15 for i in range(4)), f'{tag}: four pips {[pip(i) for i in range(4)]}'
    assert lit_extent(px, X0, 192 + 84, X0 + 76, 192 + 92)[1] <= X0 + 74, f'{tag}: STREAK X4 is too wide'
    # a six-digit score is drawn at 2x (the tallest it gets, rows 22..36 with its shadow): the pips below it still touch nothing
    e.set_score(654321); e.run(60); shot = e.shot(f'{out}/rules_feat_{tag}_streak4_score6.png'); px = e.pixels()
    assert lit_rect(px, X0, 192 + 22, X0 + 76, 192 + 36) > 40, f'{tag}: the six-digit score is not drawn at 2x'
    assert lit_rect(px, X0, 192 + 37, X0 + 76, 192 + 38) == 0 and lit_rect(px, X0, 192 + 41, X0 + 76, 192 + 42) == 0, f'{tag}: a 2x score and the pips touch'
    assert all(pip(i) >= 15 for i in range(4)), f'{tag}: pips under a six-digit score {[pip(i) for i in range(4)]}'
    plain = next((c, r) for c in range(COLS) for r in range(ROWS) if e.state()['cell'][c][r][1] == TILE and not e.state()['back'][c][r])
    e.peel(*plain); e.run(3); g = e.state(); px = e.pixels()
    assert g['hitStreak'] == 0 and g['lastStreakBonus'] == 0, f'{tag}: a hole should end the streak ({g["hitStreak"]})'
    assert lit_rect(px, X0, 192 + 37, X0 + 76, 192 + 42) == 0, f'{tag}: the pips stayed after the streak ended'

def boardStreak(shelf, n): return 100 * shelf * max(0, min(n - 1, 3))

for _idx in (0, 10, 8):                      # English, Finnish and Polish: the longest strings
    for _left in (False, True):
        @scenario(f'combo, hint, shuffle and streak in the {"left" if _left else "right"}-hand layout, {LANG_CODES[_idx]}: marker, callouts, ghost drag and messages inside their space')
        def _(left=_left, idx=_idx):
            set_hand(left); feature_checks(left, idx)
lang_title(0); set_hand(False)

if ran == 0:
    print(f'RULES FAILED: no scenario ran (WP_ONLY={os.environ.get("WP_ONLY", "")!r} matches none)')
    sys.exit(1)
print(f'{ran} scenario(s) run')
print('RULES OK' if not fails else f'RULES FAILED: {fails}')
sys.exit(fails)
