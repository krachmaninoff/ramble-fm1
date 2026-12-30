"""Play the standalone Session Log rehearsal from disk, with networking off."""
import os
from pathlib import Path
from time import monotonic

from playwright.sync_api import sync_playwright


with sync_playwright() as pw:
    browser = pw.chromium.launch(channel='msedge' if os.name == 'nt' else None)
    page = browser.new_page(viewport={'width': 1080, 'height': 760}, has_touch=True)
    errors = []
    page.on('pageerror', lambda e: errors.append(str(e)))
    page.on('request', lambda r: errors.append('external request') if r.url.startswith(('http:', 'https:')) else None)
    page.on('console', lambda m: errors.append(m.text) if m.type == 'error' else None)
    page.context.set_offline(True)
    page.set_default_timeout(7000)
    page.goto(Path('build/session/index.html').resolve().as_uri())

    def wait(expr, seconds=9):
        # wait_for_function uses eval inside the document, blocked by its CSP.
        until = monotonic() + seconds
        while not page.evaluate(f'() => Boolean({expr})'):
            if monotonic() >= until or errors:
                raise AssertionError((expr, errors, page.inner_text('#link'), page.inner_text('#hint')))
            page.wait_for_timeout(24)

    def click(selector, expr=None):
        page.click(selector)
        if expr:
            wait(expr)

    def view(index):
        # On phones only the selected instrument is on screen.
        click(f'#tabs button:nth-child({index+1})')
        assert page.locator('#rig canvas:visible').count() == 1

    def latest(count, verb, creator, performer, row):
        wait(f'''state.views.every(v=>v.count==={count} && v.entry.verb==={verb} &&
             v.entry.creator==={creator} && v.entry.performer==={performer} && v.entry.row==={row})''')

    wait('state?.views.length===2 && !context && state.views.every(v=>!v.locked && !v.playing && !v.count)')
    assert page.is_disabled('#play') and page.is_disabled('#host .share')
    wait('document.fonts.check("500 16px Plex")')
    click('#host .approve', 'state.views[0].approved && !state.views[0].locked')
    click('#client .approve', 'state.views.every(v=>v.locked && !v.sharing && !v.count)')
    assert page.is_disabled('#play') and page.evaluate('!state.ready && !context')
    click('#client .ready', 'state.ready===1 && state.views[1].ready')
    click('#client .ready', '!state.ready && !state.views[1].ready')
    assert page.is_disabled('#play')
    canvas = page.locator('#host canvas')
    blank = canvas.evaluate('c=>c.toDataURL()')
    click('#host .share')
    latest(1, 1, 0, -1, -1)
    assert canvas.evaluate('c=>c.width===240 && c.height===240')
    assert canvas.evaluate('c=>c.toDataURL()') != blank
    assert page.locator('#host .share').evaluate('b=>b.getBoundingClientRect().bottom<=innerHeight')
    assert page.is_disabled('#host .copy')
    click('#client .copy', 'state.views[1].focus===2 && state.views[1].row===1 && !state.views[1].sharing')
    assert page.evaluate('state.views[1].text===state.views[0].text && !context')
    click('#client .assign', 'state.views[1].row===2')
    click('#client .share', 'state.views[1].sharing && state.views.every(v=>v.count===1)')
    click('#client .ready', 'state.ready===1')
    click('#play', 'state.started && !state.views[0].playing && context.state==="running"')
    latest(2, 2, 0, 0, 0)
    wait('state.views[0].speaking && !state.views[1].speaking && peak>.005')
    latest(3, 2, 0, 1, 1)
    wait('!state.views[0].speaking && state.views[1].speaking && peak>.005')
    click('#play', 'state.paused && peak===0')
    click('#host .older', 'state.views[0].entry.performer===0')
    click('#host .newer', 'state.views[0].entry.performer===1')
    click('#client .edit', 'state.views[1].editing')
    page.fill('#client input', 'hel again')
    page.locator('#client input').evaluate('el=>el.setSelectionRange(3,3)')
    wait('state.views[1].caret===3 && document.querySelector("#client .words button")?.textContent==="HELLO"')
    page.tap('#client .words button:first-child')
    wait('state.views[1].text==="HELLO AGAIN" && state.views[1].caret===6 && !state.views[1].sharing')
    assert page.locator('#client input').evaluate('el=>el.selectionStart===6 && el.selectionEnd===6')
    assert page.evaluate('state.views.every(v=>v.count===3)')
    page.fill('#client input', 'new reply!')
    wait('state.views[1].text==="NEW REPLY!" && !state.views[1].sharing')
    click('#client .edit', '!state.views[1].editing')
    assert page.evaluate('state.views[0].text!==state.views[1].text && state.views.every(v=>v.count===3)')
    click('#client .share')
    latest(4, 1, 1, -1, -1)
    click('#play', '!state.paused')
    latest(5, 2, 0, 0, 0)
    latest(6, 2, 1, 1, 1)
    assert page.evaluate('state.views.every(v=>v.entry.text==="NEW REPLY!")')
    click('#break', 'state.views.every(v=>v.breakIn===2)')
    page.fill('#bpm', '144')
    click('#tempo', 'state.bpm===100 && state.nextBpm===144 && state.tempoAt===state.views[0].turn+3')
    wait('state.bpm===144 && !state.tempoAt && state.views.every(v=>v.breakIn===0 && !v.speaking && v.count===7)')
    wait('state.views.every(v=>v.breakIn===-1 && v.count===8)')
    click('#drop', 'state.views.every(v=>v.lost && !v.locked && !v.sharing && v.playing)')
    wait('state.views.every(v=>v.speaking) && peak>.005')
    click('#leave', '!state.started && !peak && state.views.every(v=>!v.count && !v.playing && !v.approved)')
    assert page.evaluate('state.views[1].text==="NEW REPLY!" && state.views[1].row===2')
    page.set_viewport_size({'width': 320, 'height': 640})
    view(1)
    click('#client .edit', 'state.views[1].editing')
    page.fill('#client input', '')
    wait('document.querySelectorAll("#client .words button").length===9')
    assert page.evaluate('''document.body.scrollWidth<=innerWidth &&
        document.querySelector('#client canvas').getBoundingClientRect().width>=240 &&
        [...document.querySelectorAll('#client .words button')].every(b=>b.scrollWidth<=b.clientWidth+1)''')
    page.keyboard.press('Alt+9')
    wait('state.views[1].caret>0 && state.views[1].caret===state.views[1].text.length')
    page.fill('#client input', 'new reply!')
    click('#client .edit', '!state.views[1].editing && state.views[1].text==="NEW REPLY!"')
    page.set_viewport_size({'width': 360, 'height': 780})
    view(1)
    click('#client .approve')
    view(0)
    click('#host .approve', 'state.views.every(v=>v.locked && !v.sharing && !v.count)')
    view(1)
    click('#client .share', 'state.views.every(v=>v.count===1)')
    click('#client .share', '!state.views[1].sharing')
    click('#client .ready', 'state.ready===1')
    click('#play', 'state.views[1].speaking && peak>.005')
    assert page.evaluate('state.views.every(v=>v.count===1 && v.entry.verb===1)')
    assert page.evaluate('document.body.scrollWidth<=innerWidth')

    # Admission and joining are separate. A larger audience must not inherit
    # a previous permission or see entries from before its admission.
    click('#client .share', 'state.views[1].sharing')
    click('#add', 'state.views.length===3 && state.pending===2')
    view(0)
    click('#host .approve', '!state.pending && state.clients===1')
    view(2)
    click('#client2 .approve', 'state.clients===2 && state.views[2].live && !state.views[1].sharing')
    assert page.evaluate('!state.views[2].count && !state.views[2].armed && !state.views[2].playing')
    assert page.evaluate('document.body.scrollWidth<=innerWidth')
    click('#client2 .share', 'state.views.every(v=>v.entry?.verb===1 && v.entry.creator===2)')
    click('#client2 .ready', 'state.views[2].armed && state.views[0].joinAt>0 && !state.views[2].playing')
    wait('state.views.every(v=>v.synced && v.turn===state.views[0].turn)')
    wait('state.views[2].speaking && !state.views[0].speaking && !state.views[1].speaking && '
         'state.views.every(v=>v.entry?.performer===2 && v.entry.creator===2 && v.entry.row===1)', 13)
    # From an odd turn a two-bar advance normally returns to row 02. An
    # actual DROP must relaunch row 01 on all three sample clocks instead.
    wait('state.views.every(v=>v.turn%2===1 && v.bar===1 && v.step<9)')
    click('#cueDrop', 'state.views.every(v=>v.dropAt===v.turn+3)')
    wait('state.views.every(v=>v.turn+1===v.dropAt && v.bar===0 && v.playing)')
    page.set_viewport_size({'width': 1120, 'height': 790})
    assert page.locator('#rig canvas:visible').count() == 3
    click('#host .roster', 'state.roster && state.seats[1].status===5')
    click('#host .peers button:nth-child(2)', 'state.seat===1')
    click('#host .remove', 'state.kick===2')
    click('#host .cancel', '!state.kick && state.clients===2 && state.views[2].synced')
    click('#host .remove', 'state.kick===2')
    click('#host .confirm', 'state.clients===1 && state.views[2].lost && state.views[2].reason===1')
    assert page.evaluate('state.views[2].playing && !state.views[2].monitor && state.views.slice(0,2).every(v=>v.synced)')
    click('#host .back', '!state.roster')
    click('#client2 .monitor', 'state.views[2].monitor')
    wait('state.views[1].speaking && state.views[2].playing && peak>.005')
    # A third client reuses a physical seat without inheriting its identity.
    click('#add', 'state.views.length===4 && state.pending>0')
    label = page.evaluate('state.pending')
    assert label != 2 and page.is_disabled('#add')
    page.set_viewport_size({'width': 360, 'height': 780})
    view(0)
    click('#host .approve', '!state.pending')
    view(3)
    click('#client3 .approve', 'state.views[3].live && state.clients===2')
    assert page.evaluate('document.body.scrollWidth<=innerWidth')
    assert page.inner_text('#client3 h2 span:first-child').lower() == f'client {label:02}'
    assert page.evaluate('!state.views[3].playing && !state.views[3].count')
    click('#client3 .share', f'state.views[0].entry?.creator==={label} && state.views[3].sharing')
    assert page.evaluate('state.views[2].lost && !state.views[2].sharing')
    # Trade without ever copying a phrase or changing its arrangement.
    page.set_viewport_size({'width':1120,'height':920})
    page.reload()
    wait('state?.views.length===2 && state.pending')
    click('#host .approve', 'state.views[0].approved')
    click('#client .approve','state.views.every(v=>v.locked)')
    click('#host .share','state.views[1].count===1')
    click('#client .ready','state.ready===1')
    click('#play','state.views.every(v=>v.synced)')
    click('#client .answer','state.views[1].answer')
    click('#client .tone','state.views[1].tone===2')
    click('#client .shape','state.views[1].shape===1')
    click('#client .fill','state.views.every(v=>v.fillAt===3)')
    page.screenshot(path='build/player-handoff.png')
    wait('state.views[1].answerLive===2 && state.views[1].speaking && !state.views[1].answer')
    latest(3,2,0,1,1)
    assert page.evaluate('state.views[1].row===1 && !state.views[1].sharing')
    # Cycle after the timed answer so a slow browser cannot miss its turn.
    for profile, name in [(3, 'Hush'), (4, 'Gravel'), (5, 'Glass'), (6, 'Pulse'),
                          (7, 'Choir'), (8, 'Rowan'), (9, 'Mara'), (10, 'Ellis'), (0, 'Deadpan'), (1, 'Warm'), (2, 'Clear')]:
        click('#client .tone', f'state.views[1].tone==={profile}')
        assert page.text_content('#client .tone') == name
        assert page.evaluate('state.views[0].tone===1 && !state.views[1].sharing')
    assert not errors, errors
    browser.close()
    print('Offline rehearsal: opt-in, credited reuse, edit, break, tempo, link loss, reconnect, late join, drop, roster and removal passed')
