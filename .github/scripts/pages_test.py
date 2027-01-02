import unittest
from pathlib import Path
from tempfile import TemporaryDirectory

from pages import check_site, check_revision


class PagesTest(unittest.TestCase):
    def test_full_commit_only(self):
        revision = 'a' * 40
        check_revision(revision, '', 'false')
        check_revision(revision, 'b' * 64, 'true')
        for value in ['main', 'HEAD~1', 'a' * 39, revision + '\n', revision.upper()]:
            with self.subTest(value=value), self.assertRaises(ValueError):
                check_revision(value, '', 'false')
        for digest in ['', 'a' * 63, 'A' * 64, 'b' * 64 + '\n', '0.1.0-test.76']:
            with self.subTest(digest=digest), self.assertRaises(ValueError):
                check_revision(revision, digest, 'true')
        with self.assertRaises(ValueError):
            check_revision(revision, 'invalid', 'false')

    def test_desktop(self):
        with TemporaryDirectory() as directory:
            root = Path(directory) / 'site'
            root.mkdir()
            classic = root / 'classic'
            classic.mkdir()
            for name in ('LICENSE.txt NOTICE.txt THIRD-PARTY-NOTICES.txt canvas.js fonts.js input.js '
                         'instantiate.mjs scheduling.js audio-worklet.js export-worker.js exportMidi.js midi.js '
                         'recovery.js settings.js song.js').split():
                (root / name).write_text(name)
            for name in 'styles.css projects.js worklet.js renderer.js'.split():
                (classic / name).write_text(name)
            for wasm in (root / 'grid.wasm', classic / 'engine.wasm'):
                wasm.write_bytes(b'\0asm\1\0\0\0')
            (root / 'index.html').write_text(
                '<canvas id="screen"></canvas><a href="#links">More</a>'
                '<footer id="links"><a href="#screen">Back</a></footer>'
                '<a href="./classic/">Earlier</a><script src="./main.js"></script>'
                '<a href="./NOTICE.txt"><a href="./LICENSE.txt"><a href="./THIRD-PARTY-NOTICES.txt">')
            (root / 'main.js').write_text(
                "import {x} from './audio.js'; fetch('./grid.wasm'); import './canvas.js'; "
                "import './fonts.js'; import './input.js'; import './instantiate.mjs'; import './scheduling.js'; "
                "import './export.js'; import './exportMidi.js'; import './midi.js'; import './recovery.js'; "
                "import './settings.js'; import './song.js'")
            (root / 'export.js').write_text("new Worker(new URL('./export-worker.js', import.meta.url))")
            (root / 'audio.js').write_text("new URL('./audio-worklet.js', import.meta.url)")
            (classic / 'index.html').write_text(
                '<a href="../">Return</a><input type="file" accept=".ribweb">'
                '<script src="./ui.js"></script><link href="./styles.css">')
            (classic / 'ui.js').write_text("import './engine.js'; import './projects.js'")
            (classic / 'engine.js').write_text(
                "fetch('./engine.wasm'); addModule('./worklet.js'); new Worker('./renderer.js')")
            for route in (root, classic):
                with (route / 'index.html').open('a') as page:
                    page.write('<link rel="manifest" href="./manifest.webmanifest">'
                               '<link rel="apple-touch-icon" href="./ribbit-192.png">')
                (route / 'manifest.webmanifest').write_text(
                    '{"name":"RibBit","short_name":"RibBit","background_color":"#101317",'
                    '"theme_color":"#101317","start_url":"./","scope":"./","display":"standalone","icons":['
                    '{"src":"./ribbit-192.png","sizes":"192x192","type":"image/png"},'
                    '{"src":"./ribbit-512.png","sizes":"512x512","type":"image/png"}]}')
                for size in (192, 512):
                    (route / f'ribbit-{size}.png').write_bytes(b'\x89PNG\r\n\x1a\n')
            digest = check_site(root, 'desktop-site')
            check_site(root, 'desktop-site', expected=digest)
            for name in ('audio-worklet.js', 'export-worker.js', 'classic/projects.js'):
                file = root / name
                file.write_text('changed')
                with self.assertRaises(ValueError):
                    check_site(root, 'desktop-site', expected=digest)
                file.write_text(file.name)
            for route in (root, classic):
                manifest = route / 'manifest.webmanifest'
                original = manifest.read_text()
                for old, new in [
                    ('./ribbit-512.png', '../ribbit-512.png'),
                    ('./ribbit-192.png', 'https://example.org/icon.png'),
                    ('"scope":"./"', '"scope":"/"'),
                    ('"start_url":"./"', '"start_url":"../"'),
                    ('"icons":', '"id":"https://example.org/","icons":'),
                    ('512x512', '192x192'), ('standalone', 'browser'), ('{', '['),
                ]:
                    manifest.write_text(original.replace(old, new))
                    with self.subTest(route=route, new=new), self.assertRaises(ValueError):
                        check_site(root, 'desktop-site')
                manifest.write_text(original)
                for file in (manifest, route / 'ribbit-192.png', route / 'ribbit-512.png'):
                    data = file.read_bytes()
                    file.write_bytes(data + b' ')
                    with self.assertRaises(ValueError):
                        check_site(root, 'desktop-site', expected=digest)
                    file.write_bytes(data)
            for name, old, new in [
                ('index.html', '#links', '#missing'),
                ('index.html', '#links', './missing.html#links'),
                ('index.html', '#links', '../index.html#links'),
                ('index.html', '#links', 'https://example.org/#links'),
                ('index.html', '<canvas', '<img src="#screen"><canvas'),
                ('classic/index.html', '<input', '<a href="#screen">Back</a><input'),
                ('classic/index.html', './styles.css', '#links'),
                ('classic/index.html', './ui.js', './missing.js#links'),
                ('classic/projects.js', 'projects.js', "fetch('#links')"),
                ('index.html', './manifest.webmanifest', './ribbit-192.png'),
                ('classic/index.html', './manifest.webmanifest', './ribbit-192.png'),
                ('index.html', './classic/', './main.js'),
                ('classic/index.html', '.ribweb', '.rib'),
                ('classic/index.html', '../', './ui.js'),
                ('audio.js', './audio-worklet.js', '../audio-worklet.js'),
                ('audio.js', './audio-worklet.js', './main.js'),
                ('classic/projects.js', 'projects.js', "import('https://example.org/script.js')"),
                ('classic/styles.css', 'styles.css', "body {background:url(/font)}"),
                ('ribbit-512.png', 'PNG', 'bad'), ('classic/ribbit-192.png', 'PNG', 'bad'),
                ('grid.wasm', 'asm', 'bad'), ('classic/engine.wasm', 'asm', 'bad'),
                ('NOTICE.txt', 'NOTICE.txt', ''), ('classic/worklet.js', 'worklet.js', ''),
            ]:
                file = root / name
                original = file.read_bytes()
                file.write_bytes(original.replace(old.encode(), new.encode()))
                with self.subTest(name=name), self.assertRaises(ValueError):
                    check_site(root, 'desktop-site')
                file.write_bytes(original)
            for name in ('fixture.js', 'classic/font.ttf', 'main.js.map', '.env'):
                extra = root / name
                extra.touch()
                with self.assertRaises(ValueError):
                    check_site(root, 'desktop-site')
                extra.unlink()
            for name in ('audio-worklet.js', 'export.js', 'song.js', 'classic/engine.wasm',
                         'manifest.webmanifest', 'classic/manifest.webmanifest', 'ribbit-192.png',
                         'classic/ribbit-512.png', 'THIRD-PARTY-NOTICES.txt', 'classic'):
                file = root / name
                moved = file.rename(root.parent / 'moved')
                try:
                    with self.assertRaises(ValueError):
                        check_site(root, 'desktop-site')
                    file.symlink_to(moved)
                    with self.assertRaises(ValueError):
                        check_site(root, 'desktop-site')
                    file.unlink()
                finally:
                    moved.rename(file)

    def test_static_grid_package(self):
        with TemporaryDirectory() as directory:
            root = Path(directory)
            for name in ('index.html styles.css ui.js projects.js engine.js engine.wasm worklet.js renderer.js').split():
                (root / name).write_text(name)
            (root / 'engine.wasm').write_bytes(b'\0asm\1\0\0\0')
            grid = root / 'grid'
            grid.mkdir()
            for name in ('index.html main.js canvas.js fonts.js input.js instantiate.mjs meter.js scheduling.js '
                         'grid.wasm LICENSE.txt NOTICE.txt THIRD-PARTY-NOTICES.txt').split():
                (grid / name).write_text(name)
            (grid / 'grid.wasm').write_bytes(b'\0asm\1\0\0\0')
            with self.assertRaises(ValueError):
                check_site(root)
            with self.assertRaises(ValueError):
                check_site(root, 'grid-site')
            (root / 'index.html').write_text('<a href="./grid/">Note Grid preview</a>')
            script = grid / 'main.js'
            script.write_text("fetch('./grid.wasm')")
            digest = check_site(root, 'grid-site')
            script.write_text("fetch('/font.ttc')")
            with self.assertRaises(ValueError):
                check_site(root, 'grid-site')
            script.write_text("fetch('./grid.wasm')")
            wasm = grid / 'grid.wasm'
            wasm.write_bytes(b'\0asm\1\0\0\0changed')
            self.assertNotEqual(check_site(root, 'grid-site'), digest)
            extra = grid / 'server.py'
            extra.touch()
            with self.assertRaises(ValueError):
                check_site(root, 'grid-site')
            extra.unlink()
            wasm.unlink()
            with self.assertRaises(ValueError):
                check_site(root, 'grid-site')
            wasm.symlink_to('canvas.js')
            with self.assertRaises(ValueError):
                check_site(root, 'grid-site')

    def test_production_files_only(self):
        with TemporaryDirectory() as directory:
            root = Path(directory)
            for name in ['engine.js', 'engine.wasm', 'projects.js', 'renderer.js', 'styles.css', 'ui.js', 'worklet.js']:
                (root / name).write_text(name)
            (root / 'engine.wasm').write_bytes(b'\0asm\1\0\0\0')
            index = root / 'index.html'
            index.write_text('<script src="./ui.js"></script>')
            digest = check_site(root)
            index.write_text('<script src="/ui.js"></script>')
            with self.assertRaises(ValueError):
                check_site(root)
            index.write_text('changed')
            self.assertNotEqual(digest, check_site(root))
            extra = root / '.env'
            extra.touch()
            with self.assertRaises(ValueError):
                check_site(root)
            extra.unlink()
            index.unlink()
            with self.assertRaises(ValueError):
                check_site(root)
            index.symlink_to('ui.js')
            with self.assertRaises(ValueError):
                check_site(root)


if __name__ == '__main__':
    unittest.main()
