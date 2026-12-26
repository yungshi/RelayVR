from pathlib import Path
from playwright.sync_api import sync_playwright
with sync_playwright() as run:
 b=run.chromium.launch(channel='chrome',args=['--enable-unsafe-swiftshader'])
 p=b.new_page(viewport={'width':960,'height':560});p.on('pageerror',lambda e:print(str(e)[:150]))
 p.goto(Path('Gloves.html').resolve().as_uri()+'#test')
 p.wait_for_function('!!window.draw',timeout=35000)
 for i,(stage,w) in enumerate([(0,1)]):
  p.evaluate(f'draw({stage},{w})');p.locator('canvas').screenshot(path='Pose%d.png'%i)
 b.close()
