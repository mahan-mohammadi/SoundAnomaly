"""Offline replay viewer checks; no device or server required."""
from pathlib import Path
import shutil, tempfile
from playwright.sync_api import sync_playwright
root=Path(__file__).resolve().parents[1]
with sync_playwright() as pw:
    browser=pw.chromium.launch(executable_path=shutil.which('chromium') or None,headless=True,args=['--no-sandbox'])
    page=browser.new_page(viewport={'width':1080,'height':1000});errors=[];page.on('pageerror',lambda e:errors.append(str(e)))
    page.set_content((root/'web/replay_viewer.html').read_text(encoding='utf-8'))
    assert page.locator('#frames').inner_text()=='374' and page.locator('#valid').inner_text()=='341' and page.locator('#clipped').inner_text()=='33'
    assert page.locator('#alarms').inner_text()=='188' and page.locator('#patterns .pattern').count()==6
    assert page.locator('#demo-data').text_content().strip()==(root/'examples/synthetic_replay.csv').read_text().strip()
    page.locator('#file').set_input_files(str(root/'examples/synthetic_replay.csv'));page.wait_for_function("document.querySelector('#source').textContent==='synthetic_replay.csv'")
    with tempfile.TemporaryDirectory() as d:
        bad=Path(d)/'invalid.csv';bad.write_text('broken,csv\n1,2\n');page.locator('#file').set_input_files(str(bad));page.wait_for_function("document.querySelector('#status').className==='error'");assert page.locator('#frames').inner_text()=='374'
    page.locator('#demo').click();page.set_viewport_size({'width':390,'height':844});assert page.evaluate('document.documentElement.scrollWidth<=innerWidth')
    assert not errors,errors;browser.close()
print('V29 offline replay viewer demo, CSV loading, invalid input, mobile layout and no script errors passed')
