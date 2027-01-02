"""Check the Home Screen launch targets in a built Pages site."""

import json
import sys
from html.parser import HTMLParser
from pathlib import Path
from urllib.parse import urljoin


class Shell(HTMLParser):
    def __init__(self):
        super().__init__()
        self.links = {}
        self.meta = {}

    def handle_starttag(self, tag, attrs):
        values = dict(attrs)
        if tag == 'link':
            self.links[values.get('rel')] = values.get('href')
        if tag == 'meta':
            self.meta[values.get('name')] = values.get('content')


site = Path(sys.argv[1])
for route in ('', 'classic/'):
    page = '/RibBit/' + route
    shell = Shell()
    shell.feed((site / route / 'index.html').read_text())
    if not shell.links.get('manifest'):
        sys.exit(f'{page} has no manifest')
    url = urljoin(page, shell.links['manifest'])
    manifest = json.loads((site / url.removeprefix('/RibBit/')).read_text())
    assert urljoin(url, manifest['start_url']) == page
    assert urljoin(url, manifest['scope']) == page
    assert manifest['display'] == 'standalone'
    assert manifest['name'] and manifest['short_name']
    assert manifest['theme_color'] and manifest['background_color']
    assert shell.meta['apple-mobile-web-app-capable'] == shell.meta['mobile-web-app-capable'] == 'yes'
    assert shell.meta['apple-mobile-web-app-status-bar-style']
    assert 'viewport-fit=cover' in shell.meta['viewport']
    icons = {icon['sizes']: urljoin(url, icon['src']) for icon in manifest['icons'] if icon['type'] == 'image/png'}
    for size in ('192x192', '512x512'):
        assert (site / icons[size].removeprefix('/RibBit/')).is_file()
    assert urljoin(page, shell.links['apple-touch-icon']) in icons.values()
    print(f'{page} launches standalone')
