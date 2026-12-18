"""Opt-in Chromium UI smoke: start local server for the built web bundle."""
import sys
import tempfile
from pathlib import Path
from playwright.sync_api import sync_playwright, expect
url = sys.argv[1]
with sync_playwright() as w:
    browser = w.chromium.launch(executable_path=sys.argv[2] if len(sys.argv)>2 else None,
        headless=True,args=['--no-sandbox','--use-gl=angle','--use-angle=swiftshader','--enable-unsafe-swiftshader'])
    page = browser.new_page(viewport={'width':1450,'height':910},accept_downloads=True)
    errors = []
    page.on('pageerror',lambda e: errors.append(str(e)))
    page.goto(url)
    expect(page.locator('#status')).to_contain_text('Шаблон / мутант')
    expect(page.locator('canvas')).to_be_visible()
    camera = page.locator('#tree button').filter(has_text='Chest').first
    camera.click()
    page.get_by_role('button',name='+ Сфера').click()
    expect(page.locator('#tree')).to_contain_text('Сфера')
    page.get_by_role('button',name='Отменить',exact=True).click()
    expect(page.locator('#tree')).not_to_contain_text('Сфера')
    page.get_by_role('button',name='Повторить',exact=True).click()
    expect(page.locator('#tree')).to_contain_text('Сфера')
    page.get_by_role('button',name='02 · Анимация').click()
    page.get_by_role('button',name='+ Клип',exact=True).click()
    page.get_by_label('Имя клипа').fill('StudioSmoke')
    page.get_by_role('button',name='Готово').click()
    page.get_by_role('button',name='◆ Ключ').click()
    expect(page.locator('#keyInfo')).to_contain_text('3 дорож.')
    page.locator('#seek').evaluate("(x) => { x.value=0.8; x.dispatchEvent(new Event('input')) }")
    page.get_by_label('rotation X',exact=True).fill('20')
    page.get_by_label('rotation X',exact=True).press('Tab')
    page.get_by_role('button',name='◆ Ключ').click()
    expect(page.locator('#keyInfo')).to_contain_text('2 ключ.')
    page.get_by_role('button',name='03 · Блюпринты').click()
    page.get_by_label('trigger',exact=True).check()
    page.get_by_label('speed',exact=True).fill('2')
    page.locator('#graphTick').click()
    expect(page.locator('#graphResult')).to_contain_text('alert')
    page.locator('#graphTick').click()
    page.locator('#graphTick').click()
    expect(page.locator('#graphResult')).to_contain_text('run')
    with page.expect_download() as job:
        page.locator('#graphSave').click()
    assert job.value.suggested_filename.endswith('.json')
    page.screenshot(path='/tmp/studio-blueprint-check.png')
    with page.expect_download(timeout=30000) as job:
        page.locator('#export').click()
    with tempfile.TemporaryDirectory() as d:
        path=Path(d)/'studio.glb'
        job.value.save_as(path)
        assert path.read_bytes()[:4]==b'glTF'
        page.locator('#file').set_input_files(path)
        expect(page.locator('#assetName')).to_have_text('studio.glb',timeout=20000)
        page.get_by_role('button',name='02 · Анимация').click()
        expect(page.locator('#clips option').filter(has_text='StudioSmoke')).to_have_count(1)
    page.locator('#template').click()
    page.get_by_label('Тип',exact=True).select_option('vehicle')
    page.get_by_role('button',name='Готово').click()
    expect(page.locator('#assetName')).to_have_text('Шаблон / vehicle')
    expect(page.locator('#clips option').filter(has_text='DoorOpen')).to_have_count(1)
    page.get_by_role('button',name='01 · Модель').click()
    page.screenshot(path='/tmp/studio-model-check.png')
    assert not errors, errors
    print('PASS: WebGL templates, add/undo/redo, two animation keys, preview transitions, JSON and GLB download, GLB reimport with edited clip, vehicle')
    browser.close()
