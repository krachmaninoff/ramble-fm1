"""Play the FM-1 view, switch to Studio and return to the same project."""
import os
from pathlib import Path
import sys

from playwright.sync_api import sync_playwright


with sync_playwright() as pw:
    browser = pw.chromium.launch(channel='msedge' if os.name == 'nt' else None)
    page = browser.new_page(viewport={'width': 1420, 'height': 900}, has_touch=True)
    page.set_default_timeout(6000)
    errors = []
    page.on('pageerror', lambda e: errors.append(str(e)))
    url = sys.argv[1] if len(sys.argv)>1 else Path('build/player/index.html').resolve().as_uri()
    page.context.set_offline(url.startswith('file:'))
    page.goto(url)
    wait = page.wait_for_function

    def tap(name, condition):
        page.tap(f'[data-panel="{name}"]')
        wait(condition)

    wait('state.length===135 && !context && hardware && state[132] && !state[10] && !state[47]')
    # No EDIT or audio click first. F, E, M, R, G, V and L are also panel
    # shortcuts outside Voice. None may steal a letter as the worker catches up.
    line="fm-1, every signal!"
    page.keyboard.type(line)
    wait(f'state[1] && state[10]==={len(line)} && state[37]==={len(line)} && !context')
    page.keyboard.press('ArrowLeft');page.keyboard.press('Backspace')
    wait(f'state[10]==={len(line)-1} && state[37]==={len(line)-2}')
    page.keyboard.press('l');page.keyboard.press('Enter');wait('state[126] && peak>.005 && !state[0]')
    page.reload();wait('state.length===135 && !context && state[132] && !state[10]')
    page.click('#audioOn');wait('context?.state==="running"')
    page.keyboard.type('can you hear me?')
    wait('state[10]===16 && context.state==="running"')
    page.keyboard.press('Enter');wait('state[126] && !state[0]')
    page.reload();wait('state.length===135 && !context && state[132] && !state[10]')
    tap('SEL','state[10]===15 && !state[132] && !context')
    page.tap('[data-panel="OCT+"]');wait('state[128]===1')
    page.tap('[data-panel="OCT−"]');wait('state[128]===2 && !state[2]')
    page.tap('[data-panel="OCT+"]');wait('!state[128]')
    for width in (830, 1024, 1100, 1280, 1420):
        page.set_viewport_size({'width':width, 'height':900})
        assert page.evaluate('''() => {
          const box=s=>document.querySelector(s).getBoundingClientRect()
          return document.body.scrollWidth<=innerWidth && box('canvas').width>=240 &&
            box('#map').width>200 && box('#map').left>box('.fm').right &&
            [...document.querySelectorAll('#instrument button')].every(b=>b.scrollWidth<=b.clientWidth+1)
        }'''),width
    page.click('#audioOn');wait('context?.state==="running" && !state[0]')
    tap('SEL','state[126] && peak>.005 && !state[0]')
    wait('!state[126]')
    tap('EDIT','state[1] && !state[5]')
    assert page.inner_text('#modeName').lower()=='text'
    page.keyboard.type(' fe')
    wait('state[10]===18 && offer?.words.length>0')
    page.tap('#keybed button:nth-child(5)');wait('state[10]===19')
    page.click('#words button:first-child');wait('state[10]>19')
    tap('LFO','state[5]')
    assert 'Character' in page.text_content('#mapRows')
    tap('LFO','!state[5]')
    page.locator('#encoders .encoder').nth(3).press('ArrowUp');wait('state[23]===1')
    tap('EDIT','!state[1]')
    page.click('#zoom');assert page.is_visible('#large canvas')
    page.keyboard.press('Escape');wait('!large.open && !state[1]')
    tap('PLAY','state[0] && peak>.005')
    page.wait_for_timeout(240);page.mouse.move(2,2);page.screenshot(path='build/FM1-player.png')
    tap('PLAY','!state[0]')
    page.tap('#fast #tracks button:nth-child(2)');wait('state[3]===1')
    mask=page.evaluate('state[47]');page.tap('#keybed button:first-child');wait(f'state[47]==={mask^1}')
    assert 'Toggle steps' in page.text_content('#mapRows')
    page.locator('#encoders .encoder').nth(2).press('ArrowUp');wait('state[3]===2')
    for i in range(1,4):
        page.locator('#encoders .encoder').nth(1).press('ArrowUp');wait(f'state[27]==={i}')
    key=page.locator('#keybed button').nth(12)
    key.hover();page.mouse.down();wait('state[7] && peak>.001')
    page.mouse.move(0,0);page.mouse.up();wait('!notes.size')
    page.click('#switchView');wait('!hardware && state[3]===2 && state[27]===3')
    page.click('#home');wait('state[127] && state[23]===1')
    page.click('#switchView');wait('hardware && state[23]===1')
    tap('ENV','state[1] && !state[10]')
    page.keyboard.type('go now?');wait('state[10]===7')
    tap('REC','state[129] && state[3]===3 && state[45]>0') # A already has a synth
    tap('OCT+','state[134]===2 && state[28] && peak>.001')
    page.locator('#encoders .encoder').nth(1).press('ArrowUp');wait('state[134]===3')
    tap('OCT+','state[129] && state[134]===1')
    tap('SEQ','state[11] && state[47] && state[0] && peak>.005')
    tap('PLAY','!state[0]')
    tap('HOME','state[127] && state[10]===7')
    tap('OCT−','state[131]===9 && state[0]')
    tap('PLAY','!state[0]')
    for w in (800,768,375,320):
        page.set_viewport_size({'width':w,'height':810})
        assert page.is_visible('#instrument canvas') and page.is_visible('#map')
        assert page.evaluate('document.body.scrollWidth<=innerWidth')
        if w>=760:assert page.locator('#map').bounding_box()['x']>page.locator('.fm').bounding_box()['width']
    page.click('#switchView');wait('!hardware')
    assert page.is_visible('.surface canvas')
    page.click('#switchView');wait('hardware && state[10]===7')
    assert page.evaluate('document.body.scrollWidth<=innerWidth')
    assert not errors,errors
    browser.close()
    print('FM-1 panel: controls, typing, live map, playback, note release, zoom, Studio and responsive layout passed')
