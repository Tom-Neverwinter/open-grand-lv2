"""Check the panels of the PSR-36 and PSR-16 on the built page: every control works, and the band plays and stops.

    pip install playwright
    python test/psr.py demo/open-grand.html
"""
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from playwright.sync_api import sync_playwright

# Everything the page sends to the engine is kept in `sent`, and `sounding` has the notes left on.
SPY = """()=>{window.sent=[];window.sounding=new Set();const post=node.port.postMessage;node.port.postMessage=m=>{if(m.midi){sent.push(m.midi);
  const [a,k,v]=m.midi,t=a&240,id=(a&15)*128+k;if(t===144&&v)sounding.add(id);else if(t===128||t===144)sounding.delete(id)}post.call(node.port,m)}}"""


def check(value):
    model = 16 if value == 2 else 36
    with sync_playwright() as p:
        browser = p.chromium.launch(channel="msedge", args=["--autoplay-policy=no-user-gesture-required", "--mute-audio"])
        page = browser.new_page(viewport={"width": 1400, "height": 1000})
        errors = []
        page.on("pageerror", lambda e: errors.append(str(e)))
        page.goto(Path(sys.argv[1]).resolve().as_uri())
        run, wait = page.evaluate, page.wait_for_timeout
        run(f"async()=>{{choose({value});await start()}}")
        run(SPY)
        tap = lambda label: page.locator(f'#stage button[aria-label="{label}"]').click()
        clear = lambda: run("sent.length=0")
        ons = lambda channel: run(f"sent.filter(m=>m[0]==={0x90 | channel}&&m[2]).map(m=>m[1])")
        down = lambda *keys: run(f"{list(keys)}.forEach(k=>note(k,90,'t'))")
        up = lambda *keys: run(f"{list(keys)}.forEach(k=>note(k,0,'t'))")
        silent = lambda: run("sounding.size-[...sounding].filter(id=>id>=15*128).length") == 0

        # every slider and button changes something
        count = run("""()=>{let n=0;for(const e of document.querySelectorAll('#stage .deck input')){if(e.ariaLabel==='Power')continue;const was=e.value;sent.length=0;const v0=values[0];
          e.value=+e.value===+e.max?e.min:e.max;e.oninput();if(!sent.length&&values[0]===v0)throw Error(e.ariaLabel+' does nothing');e.value=was;e.oninput();n++}return n}""")
        assert count == (18 if model == 36 else 13), count
        assert run("document.querySelectorAll('#stage button').length") == (50 if model == 36 else 45), run("document.querySelectorAll('#stage button').length")
        for i in range(16):
            for bank in (1, 0):
                run(f"()=>{{const e=document.querySelector('[aria-label=\"Upper or lower voices\"]');e.value={bank};e.oninput();sent.length=0}}")
                page.locator("#stage .green[aria-label*=' / ']").nth(i).click()
                assert run("sent.at(-1)") == [0xB0, 52, 2 * i + (1 if bank else 2)], (i, bank)

        # the band: every rhythm, with a chord, then silence
        run("panel.set('mode',1)")
        for i in range(16):
            run(f"panel.set('rhythm',{i});panel.set('tempo',120);sent.length=0")
            tap("START" if model == 36 else "START")
            down(41, 40)  # F with a white key to its left: F7
            wait(700)
            assert ons(15) and ons(13) and ons(14), (i, "drums, bass and chord")
            assert {k % 12 for k in ons(14)} <= {5, 9, 0, 3}, (i, ons(14))
            assert not ons(0), "the left hand is not melody"
            up(41, 40)
            tap("STOP")
            assert silent(), (i, run("[...sounding]"))
        # single finger, fingered, manual bass and keyboard split, without a rhythm
        for mode, keys, bass, chord in [(1, [45, 44], {9}, {9, 0, 4}), (1, [45, 44, 43], {9}, {9, 0, 4, 7}), (2, [36, 39, 43], {0}, {0, 3, 7}), (3, [40], {4}, set()), (4, [40, 43], set(), {4, 7})][: 5 if model == 36 else 4]:
            run(f"panel.set('mode',{mode});sent.length=0")
            for key in keys:
                down(key)
            now = lambda channel: {k % 128 % 12 for k in run("[...sounding]") if k // 128 == channel}
            assert (now(13), now(14)) == (bass, chord), (mode, keys, now(13), now(14))
            up(*keys)
            assert silent(), mode
        # synchro start, tempo, fill, intro and ending
        run("panel.set('mode',1);panel.set('rhythm',1);panel.set('tempo',120)")
        tap("SYNCHRO START")
        clear(); wait(300)
        assert not ons(15), "waits for a key"
        down(36); wait(1100)
        assert len([k for k in ons(15) if k == 83]) in range(8, 11), ("eighths at 240", ons(15))
        tap("FILL IN"); clear(); wait(500)
        assert 77 in ons(15) and 83 not in ons(15), "fill"
        up(36)
        if model == 36:
            tap("INTRO/ENDING"); wait(2500)
            assert run("document.querySelector('[aria-label=START]').ariaPressed") == "false" and silent(), "the ending ends"
        tap("STOP")
        clear(); tap("INTRO/ENDING" if model == 36 else "INTRO"); wait(300); assert ons(15); tap("STOP")
        # chords recorded and played back
        run("panel.set('tempo',120)")
        tap("Record chords")
        for key in (36, 41):
            down(key); wait(900); up(key)
        tap("STOP"); clear()
        tap("Play the recorded chords"); tap("START"); wait(1900)
        assert {0, 5} <= {k % 12 for k in ons(13)}, ("replayed", ons(13))
        tap("STOP"); assert silent()
        # the demonstration plays its tune, and gives the settings back
        before = run("({...panel.state})"); clear()
        tap("Demonstration"); wait(12000 if model == 36 else 1500)  # the band joins after the fanfare
        assert ons(0) and (model == 16 or ons(13) and ons(15))
        tap("Demonstration")
        assert silent() and run("({...panel.state})") == before and run("document.querySelectorAll('.key.on').length") == 0
        assert run("Object.values(PSR_SONGS).filter(s=>s.tune).every(s=>Math.abs(s.tune.split(' ').reduce((n,w)=>n+ +w.split('*')[1],0)-s.chords.split(' ').length*s.unit)<.1)"), "tune and chords are as long"
        # the plate of songs: each one plays, and all is quiet and as before when it is stopped
        page.locator("#stage .songs").click()
        assert page.locator("#songs [data-id]").count() == 7
        for i in range(7):
            song = page.locator("#songs [data-id]").nth(i)
            clear(); song.click(); wait(1300)
            assert len(ons(0)) > 1 and song.get_attribute("aria-pressed") == "true", (song.text_content(), ons(0))
            song.click()
            assert silent() and run("({...panel.state})") == before, song.text_content()
        page.locator("#songs [data-id]").nth(0).click(); page.locator("#songs .close").click()
        assert run("document.querySelector('#songs').open") is False and run("panel.state.voice") != before["voice"], "the plate closes and the song goes on"
        tap("STOP")
        # sliders follow the mouse, and a click flips a switch
        def drag(title, dy):
            box = page.locator(f'#stage .slot[title="{title}"] .cap').bounding_box(); x, y = box["x"] + box["width"] / 2, box["y"] + box["height"] / 2
            page.mouse.move(x, y); page.mouse.down(); page.mouse.move(x, y + dy / 2); page.mouse.move(x, y + dy); page.mouse.up()
        drag("Brilliance", -200); assert run("panel.state.brilliance") == 5
        drag("Brilliance", 200); assert run("panel.state.brilliance") == 1
        page.locator('#stage .slot[title="Digital Synthesizer"] .cap').click(); assert run("panel.state.synthesizer") == 1
        page.locator('#stage .slot[title="Digital Synthesizer"] .cap').click(); assert run("panel.state.synthesizer") == 0
        # nothing printed runs into its neighbour's button or off the panel
        lost = run("""()=>{const deck=document.querySelector('#stage .deck').getBoundingClientRect();return [...document.querySelectorAll('#stage .deck .lab')].filter(e=>{const r=e.getBoundingClientRect();return r.right>deck.right+1||r.bottom>deck.bottom+1||[...document.querySelectorAll('#stage .slot,#stage .psr-button')].some(b=>{const q=b.getBoundingClientRect();return Math.min(r.right,q.right)-Math.max(r.left,q.left)>3&&Math.min(r.bottom,q.bottom)-Math.max(r.top,q.top)>3})}).map(e=>e.textContent)}""")
        assert not lost, lost
        assert run("Object.values(PSR_RHYTHMS).every(([,,per,beats,,,lines])=>Object.values(lines).every(l=>l.length===per*beats))"), "each bar is full"
        if model == 36:
            run("panel.set('mode',0);panel.set('rhythm',1);panel.set('tempo',60)")
            tap("KEYBOARD PERCUSSION"); clear(); down(71, 94); up(71, 94)
            assert ons(15) == [71, 94] and not ons(0), "keys are drums"
            tap("KEYBOARD PERCUSSION")
            tap("PROGRAM"); tap("CLEAR"); wait(400); down(94); up(94); clear(); wait(4300)
            assert ons(15).count(94) == 1 and 83 not in ons(15), ("own pattern, two bars at 120", ons(15))
            tap("STOP"); clear(); tap("PLAY"); wait(4200)
            assert set(ons(15)) == {94}, ons(15)
            tap("STOP")
            run("panel.set('mode',1);panel.set('duet',1)"); down(36); up(36); clear(); down(76)
            assert ons(0) == [72, 76] or sorted(ons(0)) == [72, 76], ("duet", ons(0))
            up(76); assert silent()
            run("panel.set('duet',0)")
        # power
        tap("START"); down(72)
        run("()=>{const e=document.querySelector('[aria-label=Power]');e.value=0;e.oninput()}")
        assert silent(), "off is silent"
        up(72); clear(); down(74); wait(200); assert not ons(0) and not ons(15); up(74)
        run("()=>{const e=document.querySelector('[aria-label=Power]');e.value=1;e.oninput()}")
        down(74); assert ons(0) == [74]; up(74)
        # another instrument stops the band
        tap("START"); wait(200); run("choose(0)"); clear(); wait(400)
        assert not run("sent.length") and run("panel===null")
        assert not errors, errors
        browser.close()
    return f"PSR-{model} ok"


def to_the_end(_):
    """Greensleeves, at the fastest tempo, from the first note to the last."""
    with sync_playwright() as p:
        browser = p.chromium.launch(channel="msedge", args=["--autoplay-policy=no-user-gesture-required", "--mute-audio"])
        page = browser.new_page()
        page.goto(Path(sys.argv[1]).resolve().as_uri())
        page.evaluate("async()=>{choose(1);await start()}")
        page.evaluate(SPY)
        page.locator("#stage .songs").click()
        page.locator("#songs [data-id=sleeves]").click()
        page.evaluate("panel.set('tempo',120)")
        page.wait_for_function("document.querySelector('#songs [data-id=sleeves]').ariaPressed==='false'", timeout=40000)
        played, wanted = page.evaluate("[sent.filter(m=>m[0]===144&&m[2]).map(m=>m[1]),PSR_SONGS.sleeves.tune.split(' ').map(w=>parseInt(w))]")
        assert played == wanted and page.evaluate("[...sounding].filter(id=>id<15*128).length") == 0, (len(played), len(wanted))
        browser.close()
    return "a whole song ok"


with ThreadPoolExecutor(3) as pool:
    jobs = [pool.submit(check, 1), pool.submit(check, 2), pool.submit(to_the_end, 0)]
    print(*(job.result() for job in jobs), sep="\n")
